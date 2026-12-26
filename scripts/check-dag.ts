import { strict as assert } from "node:assert";
import { readFileSync, readdirSync } from "node:fs";
import { join } from "node:path";

// Workspace dependency grants, in topological order. Edges point from user to provider.
const order: Record<string, string[]> = {
  core: [],
  math: ["core"],
  graph: ["core", "math"],
  physics: ["core", "math", "graph"],
  rig: ["core", "math", "graph"],
  cinema: ["core", "math", "graph", "physics", "rig"],
  audio: ["core", "graph"],
  gpu: ["core"],
  render: ["core", "math", "graph", "physics", "rig", "cinema", "gpu"],
  interop: ["core", "math", "graph"],
  verify: ["core", "math", "graph", "cinema", "audio", "render", "interop"],
  cli: ["core", "math", "graph", "physics", "rig", "cinema", "audio", "gpu", "render", "interop", "verify"],
};
const root = join(import.meta.dir, "..");
const names = Object.keys(order);
const read = (file: string) => readFileSync(join(root, file), "utf8").replace(/\/\/[^\n]*/g, "");

function edge(from: string, to: string) {
  assert(Object.hasOwn(order, from) && Object.hasOwn(order, to), "unknown package");
  assert(order[from].includes(to), `forbidden edge ${from} -> ${to}`);
  assert(names.indexOf(to) < names.indexOf(from), "back edge");
}

function manifest(name: string, source: string) {
  assert.equal(source.match(/\bname:\s*"([^"]+)"/)?.[1], "floki_" + name);
  if (name !== "cli") {
    assert.match(source, /\bcaps:\s*\[\s*\]/, name + " must have no host caps");
  }
  const internal = [...source.matchAll(/\bDep\s*\{[^}]*?\bname:\s*"floki_([^"]+)"/gs)]
    .map(match => match[1]);
  for (const to of internal) edge(name, to);
  assert.deepEqual(internal.sort(), [...order[name]].sort(), name + " manifest drift");
}

const folders = readdirSync(join(root, "pkg"), { withFileTypes: true })
  .filter(entry => entry.isDirectory()).map(entry => entry.name);
assert.deepEqual(folders.sort(), [...names].sort());
const members = read("workspace.blood").match(/members:\s*\[([^\]]*)\]/)?.[1] ?? "";
assert.deepEqual([...members.matchAll(/"([^"]+)"/g)].map(m => m[1]), names.map(n => "pkg/" + n));
for (const name of names) {
  manifest(name, read("pkg/" + name + "/package.blood"));
  for (const to of order[name]) edge(name, to);
}

type Dep = { from: string; to: string };
function checkMap(graph: { deps: Dep[]; cycles: unknown[]; skipped: number }) {
  assert.equal(graph.skipped, 0, "partial dependency map");
  assert.deepEqual(graph.cycles, [], "cycle in Blood map");
  const present = new Set<string>();
  for (const dep of graph.deps) {
    const from = dep.from.replaceAll("\\", "/").split("/");
    const to = dep.to.replaceAll("\\", "/").split("/");
    if (from[0] !== "pkg") continue;
    assert(Object.hasOwn(order, from[1]));
    present.add(from[1]);
    if (to[0] !== "pkg") {
      assert(to[0] === ".blood" || to[0] === "std", "unknown external dependency " + dep.to);
      continue;
    }
    present.add(to[1]);
    if (from[1] !== to[1]) edge(from[1], to[1]);
  }
  assert.deepEqual([...present].sort(), [...names].sort(), "incomplete workspace map");
}

const result = Bun.spawnSync(["blood", "map", "--deps", "--json"], { cwd: root });
assert.equal(result.exitCode, 0, result.stderr.toString());
const graph = JSON.parse(result.stdout.toString());
checkMap(graph);
for (const [from, to] of [["core", "gpu"], ["rig", "physics"], ["audio", "cli"], ["render", "verify"]]) {
  const deps = [...graph.deps, { from: "pkg/" + from, to: "pkg/" + to }];
  assert.throws(() => checkMap({ ...graph, deps }), /forbidden edge/);
}
const core = read("pkg/core/package.blood");
assert.throws(() => manifest("core", core.replace("deps: [", 'deps: [Dep { name: "floki_gpu" }')), /forbidden edge/);
assert.throws(() => checkMap({ ...graph, cycles: [["pkg/cli", "pkg/graph"]] }), /cycle/);
assert.throws(() => checkMap({ ...graph, skipped: 1 }), /partial/);
assert.throws(() => manifest("audio", read("pkg/audio/package.blood").replace("caps: []", "caps: [.Fs]")), /host caps/);
console.log("DAG OK · 12 packages · generated map and manifests agree · 8 negative controls rejected");
