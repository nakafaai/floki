// Unit triangle meshes, camera inversion and ABI 1 instance transforms.
// Shading, visibility, primary intersections and all pixel operations stay on the GPU.
#ifndef FLOKI_VK_GEOMETRY_H
#define FLOKI_VK_GEOMETRY_H

#include <math.h>
#include "vk_device.h"

enum { BOX, CYLINDER, SPHERE, CAPSULE, SHAPE_COUNT };
static const uint8_t mesh_shape[] = {BOX, CYLINDER, SPHERE, CAPSULE, CAPSULE, SPHERE,
                                     BOX, BOX, SPHERE, BOX, CAPSULE};
enum { SIDES = 48, RINGS = 24, MAX_VERTICES = 6 * SIDES * (RINGS + 1), MAX_LIGHTS = 8 };
typedef struct { float x, y, z; } Vertex;
typedef struct {
    float inverse[16];
    uint32_t phase, light_count, reserved[2];
} Dispatch;
static_assert(sizeof(Dispatch) == 80 && offsetof(Dispatch, phase) == 64);

static uint32_t box_vertices(Vertex *dst) {
    static const uint8_t face[6][4] = {
        {0, 1, 3, 2}, {4, 6, 7, 5}, {0, 4, 5, 1},
        {2, 3, 7, 6}, {0, 2, 6, 4}, {1, 5, 7, 3}
    };
    static const uint8_t index[] = {0, 1, 2, 0, 2, 3};
    uint32_t n = 0;
    for (unsigned f = 0; f < COUNT(face); ++f) {
        for (unsigned i = 0; i < COUNT(index); ++i) {
            uint8_t corner = face[f][index[i]];
            dst[n++] = (Vertex){(corner & 1) ? 0.5f : -0.5f, (corner & 2) ? 0.5f : -0.5f,
                                 (corner & 4) ? 0.5f : -0.5f};
        }
    }
    return n;
}

static Vertex ring_point(unsigned shape, unsigned ring, unsigned side, unsigned last) {
    if (ring == 0) return (Vertex){0, -0.5f, 0};
    if (ring == last) return (Vertex){0, 0.5f, 0};
    const double pi = 3.141592653589793;
    double angle = 2.0 * pi * (side % SIDES) / (double)SIDES;
    double radius = 0.5, y = ring == 1 ? -0.5 : 0.5;
    if (shape != CYLINDER) {
        // Two equators enclose the straight section of the capsule.
        bool upper = shape == CAPSULE && ring > RINGS / 2;
        double latitude = pi * ((double)(ring - (unsigned)upper) / (double)RINGS - 0.5);
        radius = 0.5 * cos(latitude);
        y = shape == CAPSULE ? (upper ? 0.25 : -0.25) + 0.25 * sin(latitude) : 0.5 * sin(latitude);
    }
    return (Vertex){(float)(radius * cos(angle)), (float)y, (float)(radius * sin(angle))};
}

static uint32_t mesh_vertices(unsigned shape, Vertex *dst) {
    if (shape == BOX) return box_vertices(dst);
    unsigned last = shape == CYLINDER ? 3u : RINGS + (unsigned)(shape == CAPSULE);
    uint32_t n = 0;
    for (unsigned r = 0; r < last; ++r) {
        for (unsigned i = 0; i < SIDES; ++i) {
            Vertex a = ring_point(shape, r, i, last), b = ring_point(shape, r, i + 1, last);
            Vertex c = ring_point(shape, r + 1, i, last), e = ring_point(shape, r + 1, i + 1, last);
            if (r > 0) {
                dst[n++] = a;
                dst[n++] = b;
                dst[n++] = c;
            }
            if (r + 1 < last) {
                dst[n++] = c;
                dst[n++] = b;
                dst[n++] = e;
            }
        }
    }
    return n;
}

static bool finite_words(const void *src, size_t count, size_t skip) {
    for (size_t i = 0; i < count; ++i) {
        if (i == skip) continue;
        float value;
        memcpy(&value, (const uint8_t *)src + i * sizeof(float), sizeof(value));
        if (!isfinite(value) || fabsf(value) > 1e7f) return false;
    }
    return true;
}

static bool invert_camera(SceneParams *s, Dispatch *push) {
    if (!finite_words(s, sizeof(*s) / 4, offsetof(SceneParams, cel_bands) / 4) ||
        s->cel_bands < 2 || s->cel_bands > 65536 || s->focus_m <= 0 ||
        s->line_width <= 0 || s->ink_a < 0 || s->ink_a > 1 ||
        s->gouache < 0 || s->gouache > 1 || s->paper_contrast < 0 || s->aperture < 0 ||
        s->shadow < 0 || s->shadow > 1 || (s->eye_valid != 0 && s->eye_valid != 1)) return false;

    float matrix[16];
    memcpy(matrix, s, sizeof(matrix));
    double a[4][8] = {0};
    for (unsigned i = 0; i < 4; ++i) {
        for (unsigned j = 0; j < 4; ++j) a[i][j] = matrix[i * 4 + j];
        a[i][4 + i] = 1;
    }
    for (unsigned i = 0; i < 4; ++i) {
        unsigned pivot = i;
        for (unsigned j = i + 1; j < 4; ++j)
            if (fabs(a[j][i]) > fabs(a[pivot][i])) pivot = j;
        if (fabs(a[pivot][i]) < 1e-12) return false;
        for (unsigned k = 0; k < 8; ++k) {
            double tmp = a[i][k];
            a[i][k] = a[pivot][k];
            a[pivot][k] = tmp;
        }
        double scale = a[i][i];
        for (unsigned k = 0; k < 8; ++k) a[i][k] /= scale;
        for (unsigned j = 0; j < 4; ++j) {
            if (i == j) continue;
            double m = a[j][i];
            for (unsigned k = 0; k < 8; ++k) a[j][k] -= m * a[i][k];
        }
    }
    for (unsigned i = 0; i < 4; ++i)
        for (unsigned j = 0; j < 4; ++j) push->inverse[i * 4 + j] = (float)a[i][4 + j];
    if (!finite_words(push->inverse, 16, SIZE_MAX)) return false;
    // The homogeneous near plane must not cross infinity inside the viewport.
    if (a[3][7] <= fabs(a[3][4]) + fabs(a[3][5])) return false;
    if (s->eye_valid == 0 && fabs(a[3][6]) > 1e-12) {
        s->eye_x = (float)(a[0][6] / a[3][6]);
        s->eye_y = (float)(a[1][6] / a[3][6]);
        s->eye_z = (float)(a[2][6] / a[3][6]);
        s->eye_valid = 1;
    }
    return isfinite(s->eye_x) && isfinite(s->eye_y) && isfinite(s->eye_z);
}

static bool valid_light(const GpuLightRecord *light) {
    return finite_words(light, sizeof(*light) / 4, offsetof(GpuLightRecord, casts_shadow) / 4) &&
        light->radius > 0 && light->intensity >= 0 && light->softness >= 0 && light->falloff >= 0 &&
        light->ambient >= 0 && light->casts_shadow <= 1;
}

static GpuLightRecord default_light(const SceneParams *s) {
    return (GpuLightRecord){s->lamp_x, s->lamp_y, s->lamp_z, s->lamp_radius,
        s->warm_r, s->warm_g, s->warm_b, s->lamp_power, 1, 0.06f, 2.0f, 0.0f};
}

// The original submit entry point has no camera or material sidecars.
static SceneParams default_scene(uint32_t width, uint32_t height) {
    return (SceneParams){
        .m00 = 1.7320508f * (float)height / (float)width, .m11 = 1.7320508f, .m13 = -2.251666f,
        .m22 = -1.001001f, .m23 = 3.903904f, .m32 = -1, .m33 = 4,
        .ink_r = 0.07f, .ink_g = 0.04f, .ink_b = 0.06f, .ink_a = 0.95f,
        .warm_r = 1, .warm_g = 0.72f, .warm_b = 0.42f, .lamp_power = 1.8f, .cool_r = 0.32f,
        .cool_g = 0.51f, .cool_b = 0.75f, .focus_m = 4, .lamp_x = -1.2f, .lamp_y = 2.4f,
        .lamp_z = 0.8f, .lamp_radius = 3, .line_width = 1.2f, .paper_contrast = 0.6f,
        .cel_bands = 4, .gouache = 0.55f, .shadow = 0.8f};
}

static Surface default_surface(uint32_t kind) {
    Surface s = {.size_x = 1, .size_y = 1, .size_z = 1, .qw = 1,
        .r = 0.58f, .g = 0.37f, .b = 0.24f, .ink = 1, .alpha = 1};
    if (kind == 7 || kind == 9) s.size_y = 0.01f;
    if (kind == 6) s.size_z = 0.02f;
    if (kind == 3 || kind == 4 || kind == 10) s.size_x = s.size_z = 0.25f;
    return s;
}

static bool set_transform(VkAccelerationStructureInstanceKHR *dst, const InstanceRecord *obj,
                          Surface *s, uint32_t index, const VkDeviceAddress addresses[SHAPE_COUNT]) {
    if (obj->mesh_id >= COUNT(mesh_shape) || obj->scale <= 0 || !finite_words(&obj->tx, 4, SIZE_MAX) ||
        !finite_words(s, sizeof(*s) / 4, SIZE_MAX) || s->alpha < 0 || s->alpha > 1 ||
        s->wear < 0 || s->wear > 1 || s->grime < 0 || s->grime > 1 || s->stain < 0 || s->stain > 1 ||
        s->ink < 0 || s->rounding < 0 || s->sdf_softness < 0) return false;
    float sx = s->size_x * obj->scale, sy = s->size_y * obj->scale, sz = s->size_z * obj->scale;
    if (sx < 1e-6f || sy < 1e-6f || sz < 1e-6f || sx > 1e7f || sy > 1e7f || sz > 1e7f) return false;
    float norm = sqrtf(s->qx * s->qx + s->qy * s->qy + s->qz * s->qz + s->qw * s->qw);
    if (norm < 1e-7f || !isfinite(norm)) return false;
    float x = s->qx / norm, y = s->qy / norm, z = s->qz / norm, w = s->qw / norm;
    s->qx = x;
    s->qy = y;
    s->qz = z;
    s->qw = w;
    VkTransformMatrixKHR transform = {.matrix = {
        {(1 - 2 * (y*y + z*z)) * sx, 2 * (x*y - z*w) * sy, 2 * (x*z + y*w) * sz, obj->tx},
        {2 * (x*y + z*w) * sx, (1 - 2 * (x*x + z*z)) * sy, 2 * (y*z - x*w) * sz, obj->ty},
        {2 * (x*z - y*w) * sx, 2 * (y*z + x*w) * sy, (1 - 2 * (x*x + y*y)) * sz, obj->tz}
    }};
    bool casts = !(obj->flags & 3u) && obj->material_id != 6;
    bool needs_candidate = s->alpha < 1 || (obj->flags & 4u) != 0;
    *dst = (VkAccelerationStructureInstanceKHR){
        .transform = transform, .instanceCustomIndex = index & 0x00ffffffu,
        .mask = s->alpha == 0 ? 0u : casts ? 3u : 1u,
        .flags = VK_GEOMETRY_INSTANCE_TRIANGLE_FACING_CULL_DISABLE_BIT_KHR |
                 (needs_candidate ? VK_GEOMETRY_INSTANCE_FORCE_NO_OPAQUE_BIT_KHR : 0u),
        .accelerationStructureReference = addresses[mesh_shape[obj->mesh_id]]};
    return true;
}
#endif
