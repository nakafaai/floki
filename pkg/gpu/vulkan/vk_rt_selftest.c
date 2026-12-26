// Link against the actual DLL import library. No Vulkan headers or shader compiler
// are used here. Every measurement below comes from a completed device submission.
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <bcrypt.h>
#include <inttypes.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "floki_vk_rt.h"

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #expr); exit(1); } } while (0)
#define OK(expr) do { int32_t rc_ = (expr); if (rc_ != FLOKI_VK_OK) { \
    fprintf(stderr, "FAIL line %d: %s returned %d\n", __LINE__, #expr, rc_); exit(1); } } while (0)

enum { W = 257, H = 173, BYTES = W * H * 4 };
static uint8_t reference[BYTES], sample[BYTES], blocked[BYTES];
static uint64_t gpu;
static void cleanup(void) { floki_vk_destroy(gpu); }

static FramePacket packet(uint32_t w, uint32_t h) {
    return (FramePacket){1, w, h, 301, 1443398741, 2, 0x913a751bu, 0x1af37b20u};
}

static SceneParams scene_for(uint32_t width, uint32_t height) {
    // Camera at the origin looking down -Z, near 5 cm, far 100 m.
    const float a = -100.0f / 99.95f;
    return (SceneParams){.m00 = 1.6f * (float)height / (float)width, .m11 = 1.6f,
        .m22 = a, .m23 = 0.05f * a, .m32 = -1,
        .ink_r = 0.013f, .ink_g = 0.010f, .ink_b = 0.025f, .ink_a = 0.98f,
        .warm_r = 1, .warm_g = 0.84f, .warm_b = 0.61f, .lamp_power = 1.65f,
        .cool_r = 0.23f, .cool_g = 0.30f, .cool_b = 0.46f, .focus_m = 4,
        .lamp_x = 2, .lamp_y = 1, .lamp_z = -1.2f, .lamp_radius = 12,
        .line_width = 1.1f, .paper_contrast = 0.44f, .cel_bands = 6, .gouache = 0.76f, .shadow = 1};
}

static Surface paint(float x, float y, float z) {
    return (Surface){.size_x = x, .size_y = y, .size_z = z, .qw = 1,
        .r = 0.76f, .g = 0.58f, .b = 0.31f, .wear = 0.42f, .grime = 0.24f, .ink = 1, .alpha = 1};
}

static InstanceRecord object(uint32_t id, float x, float y, float z) {
    return (InstanceRecord){.object_id = id, .material_id = 2, .tx = x, .ty = y, .tz = z, .scale = 1};
}

static void hash_frame(const char *label, uint8_t *rgba, size_t bytes, uint8_t digest[32]) {
    CHECK(bytes <= UINT32_MAX);
    BCRYPT_ALG_HANDLE alg;
    CHECK(BCryptOpenAlgorithmProvider(&alg, BCRYPT_SHA256_ALGORITHM, NULL, 0) == 0);
    CHECK(BCryptHash(alg, NULL, 0, rgba, (ULONG)bytes, digest, 32) == 0);
    CHECK(BCryptCloseAlgorithmProvider(alg, 0) == 0);
    printf("%s SHA-256=", label);
    for (unsigned i = 0; i < 32; ++i) printf("%02x", digest[i]);
    putchar('\n');
}

static void report_device(void) {
    FlokiVkInfo info;
    OK(floki_vk_info(gpu, &info));
    uint8_t name[256] = {0};
    CHECK(floki_vk_adapter_name(gpu, name, 1) == FLOKI_VK_BUFFER_SMALL);
    CHECK(floki_vk_adapter_name(gpu, name, sizeof(name)) == (int32_t)strlen(info.device));
    CHECK(strcmp((const char *)name, info.device) == 0);
    CHECK(info.loader_api >= (1u << 22 | 4u << 12) && info.device_api >= (1u << 22 | 4u << 12));
    CHECK(info.limit_bytes > 0 && info.allocated_bytes > 0 && info.current_bytes >= info.allocated_bytes);
    CHECK(info.current_bytes + info.reserve_bytes <= info.limit_bytes);
    CHECK(floki_vk_vram_usage_bytes(gpu) > 0 && floki_vk_vram_budget_bytes(gpu) > 0);
    CHECK(floki_vk_dedicated_bytes(gpu) >= info.allocated_bytes);
    printf("GPU=%s loader=%u.%u.%u device=%u.%u.%u VK_KHR_ray_query + BLAS/TLAS\n",
        info.device, info.loader_api >> 22, (info.loader_api >> 12) & 1023, info.loader_api & 4095,
        info.device_api >> 22, (info.device_api >> 12) & 1023, info.device_api & 4095);
    printf("VRAM budget=%" PRIu64 " usage=%" PRIu64 " reserve=%" PRIu64 " owned=%" PRIu64 " bytes\n",
        info.limit_bytes, info.current_bytes, info.reserve_bytes, info.allocated_bytes);
}

static double luminance(const uint8_t *rgba) {
    // Mean 9x9 patch around the receiver. The blocker has no primary rays here.
    double total = 0;
    for (int y = H / 2 - 4; y <= H / 2 + 4; ++y) {
        for (int x = W / 2 - 4; x <= W / 2 + 4; ++x) {
            const uint8_t *p = rgba + 4 * (y * W + x);
            total += 0.2126 * p[0] + 0.7152 * p[1] + 0.0722 * p[2];
        }
    }
    return total / 81.0;
}

static size_t changed_pixels(const uint8_t *a, const uint8_t *b) {
    size_t changed = 0;
    for (size_t i = 0; i < BYTES; i += 4) {
        CHECK(a[i + 3] == 255 && b[i + 3] == 255);
        if (memcmp(a + i, b + i, 3)) ++changed;
    }
    return changed;
}

static FlokiVkCenter draw(const SceneParams *scene, const InstanceRecord *obj, const Surface *s,
                          size_t count, uint8_t *rgba) {
    FramePacket f = packet(W, H);
    OK(floki_vk_submit_scene(gpu, &f, obj, count, scene, s, count));
    OK(floki_vk_readback_rgba(gpu, rgba, BYTES));
    FlokiVkCenter center;
    OK(floki_vk_center(gpu, &center));
    return center;
}

static void test_errors(void) {
    FramePacket f = packet(W, H);
    SceneParams sc = scene_for(W, H);
    InstanceRecord obj = object(1, 0, 0, -4);
    Surface s = paint(1, 1, 1);
    FlokiVkCenter center;
    CHECK(!floki_vk_create(0, H) && !floki_vk_create(UINT32_MAX, UINT32_MAX));
    CHECK(floki_vk_finish(0) == FLOKI_VK_INVALID);
    CHECK(floki_vk_center(gpu, &center) == FLOKI_VK_NO_FRAME);
    CHECK(floki_vk_readback_rgba(gpu, sample, BYTES) == FLOKI_VK_NO_FRAME);
    CHECK(floki_vk_submit(gpu, &f, NULL, 1) == FLOKI_VK_INVALID);
    CHECK(floki_vk_submit(gpu, &f, &obj, SIZE_MAX) == FLOKI_VK_INVALID);
    CHECK(floki_vk_submit_scene(gpu, &f, &obj, 1, &sc, &s, 0) == FLOKI_VK_INVALID);
    CHECK(floki_vk_submit_lit(gpu, &f, &obj, 1, &sc, &s, 1, NULL, 1) == FLOKI_VK_INVALID);
    f.version = 2;
    CHECK(floki_vk_submit(gpu, &f, &obj, 1) == FLOKI_VK_INVALID);
    f.version = 1;
    f.width = W + 1;
    CHECK(floki_vk_submit(gpu, &f, &obj, 1) == FLOKI_VK_INVALID);
    f.width = W;
    sc.m11 = 0;
    CHECK(floki_vk_submit_scene(gpu, &f, &obj, 1, &sc, &s, 1) == FLOKI_VK_INVALID);
    sc.m11 = 1.6f;
    s.size_y = NAN;
    CHECK(floki_vk_submit_scene(gpu, &f, &obj, 1, &sc, &s, 1) == FLOKI_VK_INVALID);
    obj.mesh_id = 11;
    CHECK(floki_vk_submit(gpu, &f, &obj, 1) == FLOKI_VK_INVALID);
    OK(floki_vk_submit(gpu, &f, NULL, 0));
    OK(floki_vk_center(gpu, &center));
    CHECK(center.object_id == 0 && center.depth_m > 1e6f);
    CHECK(floki_vk_readback_rgba(gpu, sample, BYTES - 1) == FLOKI_VK_BUFFER_SMALL);
    obj = object(72, 0, 1.3f, 0);
    OK(floki_vk_submit(gpu, &f, &obj, 1));
    OK(floki_vk_finish(gpu));
    OK(floki_vk_center(gpu, &center));
    CHECK(center.object_id == 72 && fabsf(center.depth_m - 3.5f) < 0.001f);
}

static void test_light_radius(void) {
    // At normal incidence the direct term is just attenuation. Align the test
    // fractions with cel steps and undo the output square root before comparing.
    FramePacket f = packet(W, H);
    SceneParams sc = scene_for(W, H);
    sc.cool_r = sc.cool_g = sc.cool_b = 0;
    sc.paper_contrast = sc.gouache = 0;
    sc.cel_bands = 31;
    InstanceRecord obj = object(42, 0, 0, -4.1f);
    Surface s = paint(6, 4, 0.2f);
    GpuLightRecord light = {.radius = 1, .r = 1, .g = 1, .b = 1, .intensity = 1, .casts_shadow = 1};
    const float distance[] = {0.01f, 0.5f, 1, 2, 2, 2};
    const float exponent[] = {2, 2, 2, 2, 1, 0};
    const double expected[] = {1, 0.8, 0.5, 0.2, 1.0 / 3.0, 1.0 / (1.0 + pow(2.0, 0.1))};
    double power[6];
    for (unsigned i = 0; i < 6; ++i) {
        light.z = -4.0f + distance[i];
        light.falloff = exponent[i];
        OK(floki_vk_submit_lit(gpu, &f, &obj, 1, &sc, &s, 1, &light, 1));
        OK(floki_vk_readback_rgba(gpu, sample, BYTES));
        double red = sample[4 * (W * (H / 2) + W / 2)];
        power[i] = red * red;
    }
    CHECK(power[0] > 0);
    printf("light power 0.5r=%.3f 1r=%.3f 2r=%.3f\n",
           power[1] / power[0], power[2] / power[0], power[3] / power[0]);
    for (unsigned i = 1; i < 6; ++i) CHECK(fabs(power[i] / power[0] - expected[i]) < 0.02);
}

static void test_shadow(void) {
    SceneParams sc = scene_for(W, H);
    InstanceRecord obj[] = {object(42, 0, 0, -4.1f), object(77, 1, 0.5f, -2.6f)};
    Surface s[] = {paint(6, 4, 0.2f), paint(0.6f, 1.3f, 0.12f)};
    uint8_t hash1[32], hash2[32];
    FlokiVkCenter a = draw(&sc, obj, s, 1, reference);
    CHECK(a.object_id == 42 && fabsf(a.depth_m - 4.0f) < 0.001f);
    CHECK(!a.blocked_samples && !a.ao_hits && luminance(reference) > 80);
    hash_frame("clear A", reference, BYTES, hash1);
    uint64_t stale = gpu;
    floki_vk_destroy(stale);
    gpu = floki_vk_create(W, H);
    CHECK(gpu && gpu != stale && floki_vk_finish(stale) == FLOKI_VK_INVALID);
    FlokiVkCenter b = draw(&sc, obj, s, 1, sample);
    hash_frame("clear B", sample, BYTES, hash2);
    CHECK(b.object_id == a.object_id && memcmp(hash1, hash2, sizeof(hash1)) == 0);
    CHECK(!memcmp(reference, sample, BYTES) && changed_pixels(reference, sample) == 0);
    printf("bit-exact independent devices, opaque pixels=%u/%u\n", W * H, W * H);

    FlokiVkCenter wall = draw(&sc, obj, s, 2, blocked);
    CHECK(wall.object_id == a.object_id && wall.depth_m == a.depth_m);
    CHECK(wall.blocked_samples == 6 && !wall.ao_hits);
    CHECK(luminance(blocked) < 0.60 * luminance(reference));
    obj[1].tx = 1.3f;
    FlokiVkCenter partial = draw(&sc, obj, s, 2, sample);
    CHECK(partial.blocked_samples > 0 && partial.blocked_samples < 6);
    CHECK(luminance(sample) > luminance(blocked) && luminance(sample) < luminance(reference));
    printf("receiver=%u depth=%.3fm blocked=%u,%u,%u/6 luma=%.3f,%.3f,%.3f (clear, penumbra, wall)\n",
        wall.object_id, (double)wall.depth_m, a.blocked_samples, partial.blocked_samples, wall.blocked_samples,
        luminance(reference), luminance(sample), luminance(blocked));

    obj[1].tx = 1;
    obj[1].flags = 2;
    FlokiVkCenter off = draw(&sc, obj, s, 2, sample);
    CHECK(!off.blocked_samples && luminance(sample) == luminance(reference));
    CHECK(changed_pixels(sample, blocked) > 100);
    obj[1] = object(77, 2.5f, 1.25f, -0.5f);
    FlokiVkCenter beyond = draw(&sc, obj, s, 2, sample);
    CHECK(!beyond.blocked_samples && luminance(sample) == luminance(reference));
    obj[1] = object(77, 0, 0, -2.6f);
    FlokiVkCenter front = draw(&sc, obj, s, 2, sample);
    CHECK(front.object_id == 77 && fabsf(front.depth_m - 2.54f) < 0.001f);
    printf("mask and beyond-light controls restored luma, nearer hit=%u at %.3fm\n",
        front.object_id, (double)front.depth_m);
}

static void test_ao_and_motion(void) {
    SceneParams sc = scene_for(W, H);
    InstanceRecord obj[] = {object(42, 0, 0, -4.1f), object(61, 0.22f, 0, -3.64f),
                            object(62, -0.22f, 0, -3.64f), object(63, 0, 0.22f, -3.64f),
                            object(64, 0, -0.22f, -3.64f)};
    Surface s[] = {paint(6, 4, 0.2f), paint(0.04f, 1, 0.72f), paint(0.04f, 1, 0.72f),
                   paint(1, 0.04f, 0.72f), paint(1, 0.04f, 0.72f)};
    sc.lamp_power = 0;
    FlokiVkCenter clear = draw(&sc, obj, s, 1, reference);
    FlokiVkCenter enclosed = draw(&sc, obj, s, 5, sample);
    CHECK(clear.ao_hits == 0 && enclosed.ao_hits >= 3 && enclosed.ao_hits <= 4);
    CHECK(enclosed.object_id == 42 && enclosed.depth_m == clear.depth_m);
    CHECK(luminance(sample) < luminance(reference));
    printf("ambient only: AO=%u/4 -> %u/4 luma=%.3f -> %.3f\n", clear.ao_hits, enclosed.ao_hits,
        luminance(reference), luminance(sample));

    sc = scene_for(W, H);
    draw(&sc, obj, s, 1, reference);
    s[0].velocity_x = 18;
    draw(&sc, obj, s, 1, sample);
    size_t smear = changed_pixels(reference, sample);
    CHECK(smear > 500);
    s[0].velocity_x = 0;
    sc.pan_x = 18;
    draw(&sc, obj, s, 1, blocked);
    CHECK(changed_pixels(reference, blocked) >= smear);
    sc.pan_x = 0;
    sc.ink_a = 0;
    draw(&sc, obj, s, 1, sample);
    size_t ink = changed_pixels(reference, sample);
    CHECK(ink > 100);
    sc.ink_a = 0.98f;
    sc.gouache = 0;
    draw(&sc, obj, s, 1, sample);
    size_t gouache = changed_pixels(reference, sample);
    CHECK(gouache > 500);
    sc.gouache = 0.76f;
    sc.paper_contrast = 0;
    draw(&sc, obj, s, 1, sample);
    size_t paper = changed_pixels(reference, sample);
    CHECK(paper > 500);
    printf("changed pixels: smear=%zu ink=%zu gouache=%zu grain=%zu\n", smear, ink, gouache, paper);
}

static void test_ink_groups(void) {
    // The shared edge falls between the centre pixel and its right neighbour.
    // Both meshes are emissive so lighting cannot change the measured contour.
    SceneParams sc = scene_for(W, H);
    InstanceRecord obj[] = {object(45, -0.59f, 0, -3.1f), object(92, 0.61f, 0, -3.1f)};
    Surface s[] = {paint(1.2f, 1.5f, 0.2f), paint(1.2f, 1.5f, 0.2f)};
    obj[0].material_id = obj[1].material_id = 6;
    obj[0].flags = 1;
    obj[1].flags = 2;
    const uint32_t group = 0xabc123u << 8;
    const size_t seam = 4 * (W * (H / 2) + W / 2);
    draw(&sc, obj, s, 2, reference);
    obj[0].flags |= group;
    obj[1].flags |= group;
    draw(&sc, obj, s, 2, sample);
    size_t joined = changed_pixels(reference, sample);
    CHECK(joined > 60 && sample[seam] > reference[seam] + 30);
    for (size_t i = 0; i < BYTES; i += 4) {
        int x = (int)(i / 4 % W);
        if (abs(x - W / 2) > 2) CHECK(!memcmp(reference + i, sample + i, 4));
    }
    // Distinct groups, even if only the high bit differs, keep the full seam.
    obj[1].flags ^= 0x80000000u;
    draw(&sc, obj, s, 2, blocked);
    CHECK(!memcmp(reference, blocked, BYTES));

    // A normal discontinuity and a 3.33% depth gap retain 18% pressure.
    s[1].normal_x = 2;
    obj[1].tz = -3.20f;
    draw(&sc, obj, s, 2, reference);
    SceneParams light_ink = sc;
    light_ink.ink_a *= 0.18f;
    draw(&light_ink, obj, s, 2, blocked);
    obj[1].flags ^= 0x80000000u;
    draw(&sc, obj, s, 2, sample);
    CHECK(sample[seam] > reference[seam] + 30);
    for (size_t i = seam; i < seam + 8; ++i) CHECK(abs((int)sample[i] - (int)blocked[i]) <= 1);
    // At 3.67% from the front and 3.54% from the back both sides must occlude.
    obj[1].tz = -3.21f;
    draw(&sc, obj, s, 2, sample);
    obj[1].flags = 2;
    draw(&sc, obj, s, 2, blocked);
    CHECK(!memcmp(sample, blocked, BYTES));
    printf("ink groups: %zu seam pixels softened, 18%% crease, outer and depth edges preserved\n", joined);
}

static void test_trail_occlusion(void) {
    SceneParams sc = scene_for(W, H);
    InstanceRecord obj[] = {object(42, 0, 0, -4.1f), object(77, 0, 0, -3),
                            object(81, -0.42f, 0, -2)};
    Surface s[] = {paint(6, 4, 0.2f), paint(0.86f, 0.9f, 0.2f), paint(0.1f, 0.6f, 0.1f)};
    // At depth 2.9 the moving box covers centre +/- 20.5 px. Sample ten
    // pixels outside each edge and then occlude the trailing point at 1.95 m.
    const size_t left = 4 * (W * (H / 2) + W / 2 - 30);
    const size_t right = left + 60 * 4;
    draw(&sc, obj, s, 2, reference);
    s[1].velocity_x = 28;
    draw(&sc, obj, s, 2, sample);
    CHECK(sample[left] < reference[left] && !memcmp(reference + right, sample + right, 4));
    draw(&sc, obj, s, 2, blocked);
    CHECK(!memcmp(sample, blocked, BYTES));
    s[1].velocity_x = -28;
    draw(&sc, obj, s, 2, sample);
    CHECK(sample[right] < reference[right] && !memcmp(reference + left, sample + left, 4));
    s[1].velocity_x = 0;
    draw(&sc, obj, s, 3, reference);
    s[1].velocity_x = 28;
    draw(&sc, obj, s, 3, sample);
    CHECK(!memcmp(reference + left, sample + left, 4));
    puts("directional ink trails repeat exactly and stay behind the foreground");
}

static void test_lights_and_meshes(void) {
    FramePacket f = packet(W, H);
    SceneParams sc = scene_for(W, H);
    sc.eye_valid = 1;
    InstanceRecord obj = object(1234, 0, 0, -3);
    Surface s = paint(1.2f, 1.8f, 0.9f);
    s.qy = 0.258819f;
    s.qw = 0.965926f;
    GpuLightRecord lights[8] = {
        {2, 1, -1.2f, 12, 1, 0.84f, 0.61f, 1.65f, 1, 0.06f, 2, 0},
        {-1.5f, -1, -0.2f, 8, 0.33f, 0.5f, 0.94f, 1.2f, 1, 0.04f, 2, 0.05f}};
    CHECK(floki_vk_submit_lit(gpu, &f, &obj, 1, &sc, &s, 1, lights, 9) == FLOKI_VK_INVALID);
    for (uint32_t i = 0; i <= 10; ++i) {
        obj.mesh_id = i;
        obj.material_id = i % 7;
        FlokiVkCenter hit = draw(&sc, &obj, &s, 1, sample);
        CHECK(hit.object_id == obj.object_id && hit.depth_m > 2 && hit.depth_m < 3);
    }
    for (unsigned i = 2; i < 8; ++i) lights[i] = lights[1];
    draw(&sc, &obj, &s, 1, reference);
    OK(floki_vk_submit_lit(gpu, &f, &obj, 1, &sc, &s, 1, lights, 1));
    OK(floki_vk_readback_rgba(gpu, sample, BYTES));
    CHECK(!memcmp(reference, sample, BYTES));
    OK(floki_vk_submit_lit(gpu, &f, &obj, 1, &sc, &s, 1, lights, 2));
    OK(floki_vk_readback_rgba(gpu, sample, BYTES));
    CHECK(luminance(sample) > luminance(reference));
    OK(floki_vk_submit_lit(gpu, &f, &obj, 1, &sc, &s, 1, lights, 8));
    OK(floki_vk_readback_rgba(gpu, blocked, BYTES));
    CHECK(luminance(blocked) > luminance(sample));
    s.alpha = 0;
    CHECK(draw(&sc, &obj, &s, 1, sample).object_id == 0);
    s.alpha = 0.5f;
    draw(&sc, &obj, &s, 1, blocked);
    CHECK(changed_pixels(blocked, sample) > 100 && changed_pixels(blocked, reference) > 100);
    printf("all 11 mesh IDs hit, alpha and 1/2/8-light submissions passed\n");
}

static void test_glass(void) {
    // Measure a smooth lens over a black target. In this patch deterministic
    // tint has one exact colour, whereas stochastic coverage gives pinholes.
    SceneParams sc = scene_for(W, H);
    sc.paper_contrast = sc.gouache = 0;
    InstanceRecord obj[] = {object(87, 0, 0, -4.1f), object(72, 0, 0, -2.5f),
                            object(90, 0, 0, -3)};
    Surface s[] = {paint(6, 4, 0.2f), paint(1.8f, 1.4f, 0.08f), paint(1.5f, 1.2f, 0.08f)};
    s[0].r = s[0].g = s[0].b = s[0].wear = 0;
    obj[1].mesh_id = obj[2].mesh_id = 2;
    obj[1].material_id = obj[2].material_id = 0;
    obj[1].flags = obj[2].flags = 4u | 2u;
    s[1].r = 0.25f;
    s[1].g = 0.5f;
    s[1].b = 1;
    s[1].alpha = 0.18f;
    s[2].alpha = 0.75f;
    FlokiVkCenter base = draw(&sc, obj, s, 1, reference);
    FlokiVkCenter lens = draw(&sc, obj, s, 2, sample);
    CHECK(lens.object_id == 87 && lens.depth_m == base.depth_m);
    CHECK(lens.ao_hits == base.ao_hits && lens.blocked_samples == base.blocked_samples);
    const float tint[] = {s[1].r, s[1].g, s[1].b};
    uint8_t expected[] = {0, 0, 0, 255};
    for (unsigned k = 0; k < 3; ++k) {
        float linear = roundf(255.0f * tint[k] * s[1].alpha);
        expected[k] = (uint8_t)roundf(sqrtf(linear * 255.0f));
    }
    unsigned matched = 0;
    for (int dy = -12; dy <= 12; ++dy) {
        for (int dx = -20; dx <= 20; ++dx) {
            size_t i = 4u * (size_t)((H / 2 + dy) * W + W / 2 + dx);
            if (!memcmp(sample + i, expected, 4)) ++matched;
        }
    }
    size_t center = 4 * (W * (H / 2) + W / 2);
    printf("glass: %u/1025 exact tint pixels, RGB=%u,%u,%u underlying hit=%u depth=%.3fm\n",
           matched, sample[center], sample[center + 1], sample[center + 2], lens.object_id, (double)lens.depth_m);
    CHECK(matched == 1025);
    draw(&sc, obj, s, 3, blocked);
    CHECK(!memcmp(sample, blocked, BYTES));
    InstanceRecord reversed[] = {obj[2], obj[1], obj[0]};
    Surface reversed_s[] = {s[2], s[1], s[0]};
    draw(&sc, reversed, reversed_s, 3, blocked);
    CHECK(!memcmp(sample, blocked, BYTES));

    obj[1].tz = -5;
    draw(&sc, obj, s, 2, blocked);
    CHECK(!memcmp(reference, blocked, BYTES));
    obj[1].tz = -2.5f;
    s[1].alpha = 0;
    draw(&sc, obj, s, 2, blocked);
    CHECK(!memcmp(reference, blocked, BYTES));
    s[1].alpha = 1;
    CHECK(draw(&sc, obj, s, 2, blocked).object_id == 87);
    CHECK(draw(&sc, obj + 1, s + 1, 1, reference).object_id == 0);
    CHECK(!memcmp(reference + center, blocked + center, 4) && reference[center + 2] == 255);
    s[1].alpha = 0.18f;
    obj[1].flags = 2;
    draw(&sc, obj, s, 2, blocked);
    CHECK(changed_pixels(sample, blocked) > 500);
}

static void test_clock_and_focus(void) {
    FramePacket f = packet(W, H);
    SceneParams sc = scene_for(W, H);
    InstanceRecord obj = object(16, 0, 0, -3);
    obj.mesh_id = 8;
    obj.material_id = 6;
    Surface s = paint(1.2f, 1.2f, 1.2f);
    f.ns_low = UINT32_MAX;
    f.ns_high = 7;
    OK(floki_vk_submit_scene(gpu, &f, &obj, 1, &sc, &s, 1));
    OK(floki_vk_readback_rgba(gpu, reference, BYTES));
    f.ns_low = 0;
    f.ns_high += 1;
    OK(floki_vk_submit_scene(gpu, &f, &obj, 1, &sc, &s, 1));
    OK(floki_vk_readback_rgba(gpu, sample, BYTES));
    CHECK(changed_pixels(reference, sample) < 10);
    f.ns_low = 250000000;
    OK(floki_vk_submit_scene(gpu, &f, &obj, 1, &sc, &s, 1));
    OK(floki_vk_readback_rgba(gpu, blocked, BYTES));
    CHECK(changed_pixels(sample, blocked) > 500);
    sc.focus_m = 0.4f;
    sc.aperture = 8;
    OK(floki_vk_submit_scene(gpu, &f, &obj, 1, &sc, &s, 1));
    OK(floki_vk_readback_rgba(gpu, sample, BYTES));
    CHECK(changed_pixels(blocked, sample) > 500);
    puts("particle clock, nanosecond wrap and depth of field passed");
}

static void test_capacity(void) {
    const uint32_t count = 32768;
    InstanceRecord *obj = calloc(count, sizeof(*obj));
    Surface *s = calloc(count, sizeof(*s));
    CHECK(obj && s);
    FramePacket f = packet(W, H);
    SceneParams sc = scene_for(W, H);
    for (uint32_t i = 0; i < count; ++i) {
        obj[i] = object(i + 1, 10.0f + (float)(i % 256), (float)(i / 256), -3);
        s[i] = paint(0.7f, 0.7f, 0.7f);
    }
    obj[count - 1].tx = 0;
    obj[count - 1].ty = 0;
    s[count - 1].velocity_x = 20;
    CHECK(floki_vk_submit(gpu, &f, obj, count + 1) == FLOKI_VK_INVALID);
    FlokiVkCenter hit = draw(&sc, obj, s, count, reference);
    CHECK(hit.object_id == count && fabsf(hit.depth_m - 2.65f) < 0.001f);
    FlokiVkInfo before, after;
    OK(floki_vk_info(gpu, &before));
    for (unsigned repeat = 0; repeat < 3; ++repeat) {
        CHECK(draw(&sc, obj, s, 1, sample).object_id == 0);
        CHECK(draw(&sc, obj, s, count, sample).object_id == count);
        CHECK(!memcmp(reference, sample, BYTES));
    }
    OK(floki_vk_info(gpu, &after));
    CHECK(before.allocated_bytes == after.allocated_bytes);
    printf("TLAS 32768 -> 1 -> 32768 repeated 3 times, stable local allocations=%" PRIu64 " bytes\n",
           after.allocated_bytes);
    free(s);
    free(obj);
}

#ifdef FLOKI_VK_TEST_BRIDGE
// Link the host used by SiliconDriver. Compare its dynamic Vulkan routing with
// a distinct direct DLL handle for each of the three submission signatures.
extern uint64_t floki_gpu_create(uint32_t backend, uint32_t width, uint32_t height);
extern typeof(floki_vk_submit) floki_gpu_submit;
extern typeof(floki_vk_submit_scene) floki_gpu_submit_scene;
extern typeof(floki_vk_submit_lit) floki_gpu_submit_lit;
extern typeof(floki_vk_finish) floki_gpu_finish;
extern typeof(floki_vk_destroy) floki_gpu_destroy;
extern typeof(floki_vk_adapter_name) floki_gpu_adapter_name;
extern typeof(floki_vk_vram_usage_bytes) floki_gpu_vram_usage_bytes;
extern typeof(floki_vk_vram_budget_bytes) floki_gpu_vram_budget_bytes;
extern typeof(floki_vk_dedicated_bytes) floki_gpu_dedicated_bytes;
extern typeof(floki_vk_readback_rgba) floki_gpu_readback_rgba;

static void check_bridge_pixels(uint64_t routed) {
    OK(floki_gpu_finish(routed));
    OK(floki_gpu_readback_rgba(routed, sample, BYTES));
    OK(floki_vk_readback_rgba(gpu, reference, BYTES));
    CHECK(!memcmp(reference, sample, BYTES));
}

static void test_bridge(void) {
    uint64_t routed = floki_gpu_create(2, W, H);
    CHECK(routed);
    uint8_t name[256] = {0}, direct_name[256] = {0};
    int32_t n = floki_gpu_adapter_name(routed, name, sizeof(name));
    CHECK(n > 0 && n == floki_vk_adapter_name(gpu, direct_name, sizeof(direct_name)));
    CHECK(!memcmp(name, direct_name, (size_t)n));
    CHECK(floki_gpu_dedicated_bytes(routed) == floki_vk_dedicated_bytes(gpu));
    CHECK(floki_gpu_vram_budget_bytes(routed) > 0 && floki_gpu_vram_usage_bytes(routed) > 0);
    FramePacket f = packet(W, H);
    SceneParams sc = scene_for(W, H);
    InstanceRecord obj[] = {object(42, 0, 0, -4.1f), object(77, 1, 0.5f, -2.6f)};
    Surface s[] = {paint(6, 4, 0.2f), paint(0.6f, 1.3f, 0.12f)};
    GpuLightRecord light = {-1.5f, -1, -0.2f, 8, 0.33f, 0.5f, 0.94f, 1.2f, 1, 0.04f, 2, 0.05f};
    OK(floki_gpu_submit(routed, &f, obj, 2));
    OK(floki_vk_submit(gpu, &f, obj, 2));
    check_bridge_pixels(routed);
    OK(floki_gpu_submit_scene(routed, &f, obj, 2, &sc, s, 2));
    OK(floki_vk_submit_scene(gpu, &f, obj, 2, &sc, s, 2));
    check_bridge_pixels(routed);
    OK(floki_gpu_submit_lit(routed, &f, obj, 2, &sc, s, 2, &light, 1));
    OK(floki_vk_submit_lit(gpu, &f, obj, 2, &sc, s, 2, &light, 1));
    check_bridge_pixels(routed);
    floki_gpu_destroy(routed);
    puts("floki_gpu backend=2 matched direct DLL bytes for submit, submit_scene and submit_lit");
}
#endif

static void test_extent(uint32_t w, uint32_t h) {
    gpu = floki_vk_create(w, h);
    CHECK(gpu);
    FramePacket f = packet(w, h);
    SceneParams sc = scene_for(w, h);
    InstanceRecord obj[] = {object(42, 0, 0, -4.1f), object(77, 1, 0.5f, -2.6f)};
    Surface s[] = {paint(6, 4, 0.2f), paint(0.6f, 1.3f, 0.12f)};
    size_t bytes = (size_t)w * h * 4;
    uint8_t *rgba = malloc(bytes);
    CHECK(rgba);
    OK(floki_vk_submit_scene(gpu, &f, obj, 2, &sc, s, 2));
    OK(floki_vk_readback_rgba(gpu, rgba, bytes));
    FlokiVkCenter center;
    OK(floki_vk_center(gpu, &center));
    CHECK(center.object_id == 42 && center.blocked_samples == 6);
    for (size_t i = 0; i < bytes; i += 4) CHECK(rgba[i + 3] == 255);
    uint8_t hash[32];
    printf("%ux%u ", w, h);
    hash_frame("wall", rgba, bytes, hash);
    free(rgba);
    floki_vk_destroy(gpu);
    gpu = 0;
}

int main(int argc, char **argv) {
    CHECK(argc == 1 || (argc == 2 && !strcmp(argv[1], "--full")));
    CHECK(atexit(cleanup) == 0);
    gpu = floki_vk_create(W, H);
    CHECK(gpu);
    report_device();
    test_errors();
    test_light_radius();
    test_shadow();
    test_ao_and_motion();
    test_ink_groups();
    test_trail_occlusion();
    test_lights_and_meshes();
    test_glass();
    test_clock_and_focus();
    test_capacity();
#ifdef FLOKI_VK_TEST_BRIDGE
    test_bridge();
#endif
    floki_vk_destroy(gpu);
    gpu = 0;
    if (argc == 2) {
        test_extent(3870, 2700);
        test_extent(1080, 1920);
    }
    puts("PASS Vulkan hardware ray-query NPR");
    return 0;
}
