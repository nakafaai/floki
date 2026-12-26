// Run from any directory with Bun. See README.md for the optional native checks.
import assert from "node:assert/strict";
import { copyFileSync, mkdirSync, mkdtempSync, readFileSync, rmSync, writeFileSync } from "node:fs";
import { homedir } from "node:os";
import { join } from "node:path";

const root = import.meta.dir;
const output = join(root, "generated");
const toolchain = Bun.env.FLOKI_VK_TOOLCHAIN ?? join(homedir(), ".local/tools/floki-vk/TOOLCHAIN.json");
const tools = JSON.parse(readFileSync(toolchain, "utf8"));
const flags = new Set(Bun.argv.slice(2));
for (const flag of flags) assert(["--test", "--dll", "--full", "--bridge"].includes(flag), "Unknown option " + flag);
const bridge = flags.has("--bridge");
const test = flags.has("--test") || flags.has("--full") || bridge;

function run(...cmd: string[]) {
    const result = Bun.spawnSync(cmd, { cwd: root, stdout: "inherit", stderr: "inherit", windowsHide: true });
    if (result.exitCode !== 0) throw new Error(cmd[0] + " failed with exit " + result.exitCode);
}

function runHarness(exe: string, dll: string) {
    const result = Bun.spawnSync([exe, ...(flags.has("--full") ? ["--full"] : [])], {
        cwd: root, env: { ...Bun.env, FLOKI_VK_DLL: dll }, windowsHide: true,
        stdout: "pipe", stderr: "pipe",
    });
    const log = result.stdout.toString() + result.stderr.toString();
    console.log(log.trimEnd());
    assert.equal(result.exitCode, 0, "Hardware self-test failed");
    assert(!/Validation Error:|SYNC-HAZARD-|\bVUID-/.test(log), "Vulkan validation failed");
    assert(log.includes("PASS Vulkan hardware ray-query NPR"));
}

const recordNames = ["FramePacket", "InstanceRecord", "SceneParams", "Surface", "GpuLightRecord"];

function checkSpirv(path: string, records: Layout[]) {
    const src = readFileSync(path);
    const words = new Uint32Array(src.buffer, src.byteOffset, src.length / 4);
    assert.equal(words[0], 0x07230203);
    assert.equal(words[1], 0x00010600, "SPIR-V 1.6 required");
    let rayQuery = false, init = 0, proceed = 0;
    const names = new Map<string, number>();
    const strides = new Map<number, number>();
    const arrays = new Map<number, number>();
    const offsets = new Map<number, number[]>();
    for (let i = 5; i < words.length;) {
        const op = words[i] & 65535, len = words[i] >>> 16;
        assert(len && i + len <= words.length, "Invalid SPIR-V instruction");
        // OpName, OpTypeRuntimeArray, OpDecorate ArrayStride and OpMemberDecorate Offset.
        if (op === 5) {
            const name = src.toString("utf8", (i + 2) * 4, (i + len) * 4).split("\0")[0];
            names.set(name.replace(/_std430$/, ""), words[i + 1]);
        }
        if (op === 29) arrays.set(words[i + 2], words[i + 1]);
        if (op === 71 && words[i + 2] === 6) strides.set(words[i + 1], words[i + 3]);
        if (op === 72 && words[i + 3] === 35) {
            const id = words[i + 1], members = offsets.get(id) ?? [];
            members[words[i + 2]] = words[i + 4];
            offsets.set(id, members);
        }
        if (op === 17 && words[i + 1] === 4472) rayQuery = true;
        if (op === 4473) init++;
        if (op === 4477) proceed++;
        i += len;
    }
    assert(rayQuery && init && proceed, "Missing KHR ray query instructions");
    for (const rec of records) {
        const id = names.get(rec.name)!;
        assert.deepEqual(offsets.get(id), rec.fields.map(f => f.binding.offset), rec.name);
        assert.equal(strides.get(arrays.get(id)!), rec.sizes[0].value, rec.name);
    }
    console.log("SPIR-V 1.6 validated, OpRayQueryInitializeKHR=" + init + ", OpRayQueryProceedKHR=" + proceed);
}

function checkDxil(path: string, records: Layout[]) {
    const text = readFileSync(path, "utf8");
    assert(text.includes("dx.op.rayQuery_TraceRayInline"));
    const blocks = text.split("; Resource bind info for ");
    for (const rec of records) {
        const block = blocks.find(b => b.includes("struct struct." + rec.name + "_"))!;
        const fields = [...block.matchAll(/\b(uint|float) (\w+)_\d+;\s*; Offset:\s*(\d+)/g)];
        assert.deepEqual(fields.map(m => [m[1], m[2], Number(m[3])]),
            rec.fields.map(f => [f.type.scalarType === "uint32" ? "uint" : "float", f.name, f.binding.offset]),
            rec.name);
        const size = block.match(/\$Element;\s*; Offset:\s*0 Size:\s*(\d+)/);
        assert.equal(Number(size?.[1]), rec.sizes[0].value, rec.name);
    }
}

type RecordField = { name: string, type: { scalarType: string }, binding: { offset: number, size: number } };
type Layout = { name: string, fields: RecordField[], sizes: { value: number, alignment: number }[] };
type Param = { name: string, type: { resultType?: Layout, elementType?: Layout }, binding: { index: number } };

function checkAbi(path: string, target: string) {
    const reflection = JSON.parse(readFileSync(path, "utf8"));
    assert.deepEqual(reflection.entryPoints[0].threadGroupSize, [8, 8, 1]);
    const params: Param[] = reflection.parameters;
    const dispatch = params.find(p => p.name === "dispatch")!.type.elementType!;
    assert.equal(dispatch.sizes[0].value, 80);
    const names = ["world", "frames", "objects", "scenes", "surfaces", "lights", "layers", "pixels"];
    const records: Layout[] = [];
    const c = ['#include "floki_vk_abi.h"', "#include <stddef.h>"];
    for (const [i, name] of names.entries()) {
        const p = params.find(p => p.name === name)!;
        assert.equal(p.binding.index, target === "hlsl" && i >= 6 ? i - 6 : i, name);
        if (i === 0 || i > recordNames.length) continue;
        const rec = p.type.resultType!;
        records.push(rec);
        assert.equal(rec.name, recordNames[i - 1]);
        const blood = readFileSync(join(root, i <= 2 ? "../../core/ffi.blood" : "../gpu.blood"), "utf8");
        const body = blood.split("pub struct " + rec.name + " {")[1]?.split("}")[0];
        assert(body, "Missing Blood record " + rec.name);
        const fields = [...body.matchAll(/pub\s+(\w+):\s+(\w+)/g)];
        assert.equal(rec.fields.length, fields.length);
        assert.equal(rec.sizes[0].value, fields.length * 4);
        assert.equal(rec.sizes[0].alignment, 4);
        c.push("static_assert(sizeof(" + rec.name + "[2]) == " + fields.length * 8 + ");");
        for (const [j, [, field, scalar]] of fields.entries()) {
            const f = rec.fields[j];
            assert.equal(f.name, field, rec.name);
            assert.equal(f.type.scalarType, scalar === "u32" ? "uint32" : "float32");
            assert.equal(f.binding.offset, j * 4);
            assert.equal(f.binding.size, 4);
            assert(scalar === "u32" || scalar === "f32");
            const ctype = scalar === "u32" ? "uint32_t" : "float";
            c.push("static_assert(offsetof(" + rec.name + ", " + field + ") == " + j * 4 + ");");
            c.push("static_assert(_Generic(((" + rec.name + "*)0)->" + field + ", " + ctype + ": 1, default: 0));");
        }
    }
    console.log(target + " reflection matches Blood ABI 1, " + recordNames.join(", "));
    return { c: c.join("\n") + "\n", records };
}

mkdirSync(output, { recursive: true });
const staging = mkdtempSync(join(output, "build-"));
const path = (name: string) => join(staging, name);
const clang = [tools.clang, "-std=c23", "-Wall", "-Wextra", "-Wpedantic", "-Wshadow",
    "-Wconversion", "-Werror", "-O2", "-I", root, "-I", tools.vulkanInclude];
try {
    const slang = [tools.slangc, "floki_npr.slang", "-entry", "main", "-stage", "compute",
        "-validate-with-downstream-compiler", "-warnings-as-errors", "all"];
    const spv = path("floki_npr.spv"), hlsl = path("floki_npr.hlsl"), dxil = path("floki_npr.dxil");
    run(...slang, "-target", "spirv", "-profile", "spirv_1_6", "-capability", "spvRayQueryKHR",
        "-emit-spirv-directly", "-reflection-json", path("spirv.json"), "-o", spv);
    const abi = checkAbi(path("spirv.json"), "spirv");
    checkSpirv(spv, abi.records);
    run(...slang, "-target", "hlsl", "-profile", "sm_6_6", "-line-directive-mode", "none",
        "-reflection-json", path("hlsl.json"), "-o", hlsl);
    assert.equal(checkAbi(path("hlsl.json"), "hlsl").c, abi.c);
    // Keep braces inline and group consecutive scalar declarations by four,
    // like the host layout. DXC consumes this exact whitespace-normalized file.
    const shader = readFileSync(hlsl, "utf8").replaceAll("\r\n", "\n")
        .replace(/\n[ \t]*\{[ \t]*(?=\n)/g, " {")
        .replace(/}\n[ \t]*else\b/g, "} else")
        .replace(/\n{2,}/g, "\n")
        .replace(/(?:^    (?:uint|float) \w+;\n){2,4}/gm, group => group.replaceAll("\n    ", " "));
    assert(shader.trimEnd().split("\n").length <= 750, "Generated HLSL exceeds 750 lines");
    writeFileSync(hlsl, shader);
    run(tools.dxc, "-T", "cs_6_6", "-E", "main", "-WX", "-Fo", dxil, "-Fc", path("dxil.txt"), hlsl);
    run(tools.dxv, dxil);
    checkDxil(path("dxil.txt"), abi.records);
    console.log("DXC cs_6_6 + DXIL validation passed, SPIR-V and DXIL offsets and strides verified");
    writeFileSync(path("abi.c"), abi.c);
    run(...clang, "-fsyntax-only", path("abi.c"));
    for (const name of ["floki_npr.spv", "floki_npr.hlsl"]) copyFileSync(path(name), join(output, name));

    if (test || flags.has("--dll")) {
        const dll = path("floki_vk_rt.dll"), lib = path("floki_vk_rt.lib");
        run(...clang, "-shared", "-DFLOKI_VK_BUILD_DLL", "floki_vk_rt.c", "-o", dll, "-lkernel32",
            "-Xlinker", "/implib:" + lib);
        if (test) {
            const exe = path("vk_rt_selftest.exe");
            const extra: string[] = [];
            if (bridge) {
                const host = path("floki_gpu.obj");
                run(tools.clang, "-std=c23", "-O2", "-DWIN32_LEAN_AND_MEAN", "-DNOMINMAX", "-DCOBJMACROS",
                    "-c", "../win/floki_d3d12.c", "-o", host);
                extra.push("-DFLOKI_VK_TEST_BRIDGE", host, "-ld3d12", "-ldxgi", "-ldxguid", "-ld3dcompiler", "-lole32");
            }
            run(...clang, "-DFLOKI_VK_USE_DLL", "vk_rt_selftest.c", ...extra, lib, "-lbcrypt", "-o", exe);
            runHarness(exe, dll);
        }
        if (flags.has("--dll")) copyFileSync(dll, join(output, "floki_vk_rt.dll"));
    }
} finally {
    rmSync(staging, { recursive: true, force: true });
}
