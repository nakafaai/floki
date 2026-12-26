// Scalar records shared by the C host and Slang StructuredBuffers.
// The build checks names, types, field offsets and element strides against Blood.
#ifndef FLOKI_VK_ABI_H
#define FLOKI_VK_ABI_H

#ifdef __SLANG__
#define FLOKI_WORD uint
#else
#include <stdint.h>
#define FLOKI_WORD uint32_t
#endif

struct FramePacket {
    FLOKI_WORD version, width, height, frame;
    FLOKI_WORD ns_low, ns_high, seed_low, seed_high;
};

struct InstanceRecord {
    FLOKI_WORD mesh_id, material_id, object_id, flags;
    float tx, ty, tz, scale;
};

struct SceneParams {
    float m00, m01, m02, m03;
    float m10, m11, m12, m13;
    float m20, m21, m22, m23;
    float m30, m31, m32, m33;
    float ink_r, ink_g, ink_b, ink_a;
    float warm_r, warm_g, warm_b, lamp_power;
    float cool_r, cool_g, cool_b, focus_m;
    float lamp_x, lamp_y, lamp_z, lamp_radius;
    float line_width, paper_contrast;
    FLOKI_WORD cel_bands;
    float gouache;
    float aperture, pan_x, pan_y, shadow;
    float eye_x, eye_y, eye_z, eye_valid;
};

struct Surface {
    float size_x, size_y, size_z, rounding;
    float qx, qy, qz, qw;
    float r, g, b, wear;
    float grime, ink, velocity_x, velocity_y;
    float normal_x, normal_y, normal_z, stain;
    float alpha, sdf_softness, sdf_taper, sdf_fold;
};

struct GpuLightRecord {
    float x, y, z, radius;
    float r, g, b, intensity;
    FLOKI_WORD casts_shadow;
    float softness, falloff, ambient;
};

#undef FLOKI_WORD
#ifndef __SLANG__
typedef struct FramePacket FramePacket;
typedef struct InstanceRecord InstanceRecord;
typedef struct SceneParams SceneParams;
typedef struct Surface Surface;
typedef struct GpuLightRecord GpuLightRecord;
static_assert(sizeof(FramePacket) == 32 && alignof(FramePacket) == 4);
static_assert(sizeof(InstanceRecord) == 32 && alignof(InstanceRecord) == 4);
static_assert(sizeof(SceneParams) == 176 && alignof(SceneParams) == 4);
static_assert(sizeof(Surface) == 96 && alignof(Surface) == 4);
static_assert(sizeof(GpuLightRecord) == 48 && alignof(GpuLightRecord) == 4);
#endif
#endif
