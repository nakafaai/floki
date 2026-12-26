#include "floki_vk_abi.h"

// ABI 1 uses row-major matrices, column vectors, Y up, -Z forward and Z in [0,1].
// The two dispatches share one entry point and the same descriptor layout.
struct Dispatch {
    float4 inv0, inv1, inv2, inv3;
    uint phase, lightCount, reserved0, reserved1;
};
[[vk::push_constant]] ConstantBuffer<Dispatch> dispatch;
[[vk::binding(0, 0)]] RaytracingAccelerationStructure world : register(t0);
[[vk::binding(1, 0)]] StructuredBuffer<FramePacket> frames : register(t1);
[[vk::binding(2, 0)]] StructuredBuffer<InstanceRecord> objects : register(t2);
[[vk::binding(3, 0)]] StructuredBuffer<SceneParams> scenes : register(t3);
[[vk::binding(4, 0)]] StructuredBuffer<Surface> surfaces : register(t4);
[[vk::binding(5, 0)]] StructuredBuffer<GpuLightRecord> lights : register(t5);
// Axial depth, normal + ray counts, pigment, and instance index + 1 (0 = sky).
[[vk::binding(6, 0)]] RWStructuredBuffer<uint4> layers : register(u0);
[[vk::binding(7, 0)]] RWStructuredBuffer<uint> pixels : register(u1);

static const float TAU = 6.28318530718;
static const uint PRIMARY = 1u;
static const uint SECONDARY = 2u;

uint mixBits(uint v) {
    v ^= v >> 16;
    v *= 0x7feb352du;
    v ^= v >> 15;
    v *= 0x846ca68bu;
    return v ^ (v >> 16);
}

float random01(uint seed) { return float(mixBits(seed) >> 8) * (1.0 / 16777216.0); }

float noise(float2 p, uint seed) {
    int2 cell = int2(floor(p));
    float2 w = frac(p);
    w = w * w * (3.0 - 2.0 * w);
    uint v = asuint(cell.x) + 65537u * asuint(cell.y) + seed;
    return lerp(lerp(random01(v), random01(v + 1u), w.x),
                lerp(random01(v + 65537u), random01(v + 65538u), w.x), w.y);
}

uint packColor(float3 rgb) {
    uint3 b = uint3(round(saturate(rgb) * 255.0));
    return b.x | (b.y << 8) | (b.z << 16);
}

float3 unpackColor(uint rgb) {
    return float3(uint3(rgb, rgb >> 8, rgb >> 16) & 255u) / 255.0;
}

float4 unproject(float4 clip) {
    return float4(dot(dispatch.inv0, clip), dot(dispatch.inv1, clip),
                  dot(dispatch.inv2, clip), dot(dispatch.inv3, clip));
}

float3 rotate(float4 q, float3 v) {
    return v + 2.0 * cross(q.xyz, cross(q.xyz, v) + q.w * v);
}

struct Hit {
    float t;
    uint index;
    float3 local;
    uint glass; // Nearest visible tint index + 1. Zero means no glass.
};

// Glass modulates the surface behind it without taking its depth, normal or
// outline. All other translucent meshes keep their seeded coverage decision.
Hit trace(float3 origin, float3 direction, float farT, uint mask, uint seed) {
    RayDesc ray;
    ray.Origin = origin;
    ray.Direction = direction;
    ray.TMin = 0.0001;
    ray.TMax = max(ray.TMin, farT);
    RayQuery<RAY_FLAG_NONE> query;
    uint flags = mask == PRIMARY ? RAY_FLAG_NONE : RAY_FLAG_ACCEPT_FIRST_HIT_AND_END_SEARCH;
    Hit h = {0.0, 0u, float3(0.0), 0u};
    float glassT = ray.TMax;
    query.TraceRayInline(world, flags, mask, ray);
    while (query.Proceed()) {
        if (query.CandidateType() == CANDIDATE_NON_OPAQUE_TRIANGLE) {
            uint i = query.CandidateInstanceID();
            if (mask == PRIMARY && (objects[i].flags & 4u) != 0u) {
                float t = query.CandidateTriangleRayT();
                if (t < glassT || (t == glassT && i + 1u < h.glass)) {
                    glassT = t;
                    h.glass = i + 1u;
                }
            } else if (random01(seed ^ objects[i].object_id) < surfaces[i].alpha) {
                query.CommitNonOpaqueTriangleHit();
            }
        }
    }
    if (query.CommittedStatus() == COMMITTED_TRIANGLE_HIT) {
        h.t = query.CommittedRayT();
        if (h.t <= glassT) h.glass = 0u;
        h.index = query.CommittedInstanceID();
        h.local = query.CommittedObjectRayOrigin() + query.CommittedObjectRayDirection() * h.t;
    }
    return h;
}

float3 tintGlass(float3 rgb, uint glass) {
    if (glass == 0u) return rgb;
    Surface lens = surfaces[glass - 1u];
    return lerp(rgb, float3(lens.r, lens.g, lens.b), lens.alpha);
}

// Signed distance in local metres for bevels, creases and concentric pigment.
float shapeDistance(float3 p, float3 halfSize, uint mesh, float bevel) {
    float r = min(bevel, min(halfSize.x, min(halfSize.y, halfSize.z)) * 0.98);
    float3 u = p / halfSize;
    if (mesh == 2u || mesh == 5u || mesh == 8u)
        return (length(u) - 1.0) * min(halfSize.x, min(halfSize.y, halfSize.z));
    if (mesh == 3u || mesh == 4u || mesh == 10u) {
        u.y = (u.y - clamp(u.y, -0.5, 0.5)) * 2.0;
        return (length(u) - 1.0) * min(halfSize.x, halfSize.z);
    }
    if (mesh == 1u) {
        float2 d = float2((length(u.xz) - 1.0) * min(halfSize.x, halfSize.z), abs(p.y) - halfSize.y) + r;
        return length(max(d, 0.0)) + min(max(d.x, d.y), 0.0) - r;
    }
    float3 d = abs(p) - halfSize + r;
    return length(max(d, 0.0)) + min(max(d.x, max(d.y, d.z)), 0.0) - r;
}

float3 surfaceNormal(Hit h, InstanceRecord obj, Surface s, float3 view) {
    float3 halfSize = float3(s.size_x, s.size_y, s.size_z) * (obj.scale * 0.5);
    float3 p = h.local * (2.0 * halfSize);
    float r = s.rounding + s.sdf_softness;
    float e = min(0.001, 0.04 * min(halfSize.x, min(halfSize.y, halfSize.z)));
    float3 grad;
    [unroll] for (int k = 0; k < 3; ++k) {
        float3 delta = float3(0.0);
        delta[k] = e;
        grad[k] = shapeDistance(p + delta, halfSize, obj.mesh_id, r)
                - shapeDistance(p - delta, halfSize, obj.mesh_id, r);
    }
    float3 n = dot(grad, grad) > 1e-18 ? normalize(grad) : normalize(h.local);
    n += float3(s.normal_x + s.sdf_fold * sin(p.x * 36.0 + p.y * 7.0),
                s.normal_y + s.sdf_taper * length(n.xz), s.normal_z);
    n = rotate(float4(s.qx, s.qy, s.qz, s.qw), n);
    n = dot(n, n) > 1e-10 ? normalize(n) : view;
    return dot(n, view) < 0.0 ? -n : n;
}

float3 tangent(float3 n) {
    return normalize(cross(abs(n.y) < 0.9 ? float3(0, 1, 0) : float3(1, 0, 0), n));
}

// Cosine-weighted hemisphere, truncated in metres to preserve local contacts.
uint ambientHits(float3 p, float3 n, float rotation, uint seed) {
    float3 x = tangent(n), y = cross(n, x);
    uint hits = 0;
    [loop] for (uint j = 0; j < 4; ++j) {
        float angle = rotation + float(j) * 2.399963;
        float r2 = (float(j) + 0.5) * 0.25;
        float3 d = sqrt(1.0 - r2) * n + sqrt(r2) * (cos(angle) * x + sin(angle) * y);
        hits += trace(p, d, 0.72, SECONDARY, seed + j).t > 0.0 ? 1u : 0u;
    }
    return hits;
}

uint shadowHits(float3 p, float3 toLight, GpuLightRecord light, float rotation, uint seed) {
    if (light.casts_shadow == 0u || dot(toLight, toLight) < 1e-8) return 0u;
    float3 z = normalize(toLight), x = tangent(z), y = cross(z, x);
    uint hits = 0;
    uint samples = light.softness > 0.0 ? 6u : 1u;
    [loop] for (uint j = 0; j < samples; ++j) {
        float angle = rotation + float(j) * 2.399963;
        float radius = length(toLight) * tan(min(light.softness, 1.4)) * sqrt((float(j) + 0.5) / 6.0);
        float3 d = toLight + radius * (cos(angle) * x + sin(angle) * y);
        hits += trace(p, normalize(d), length(d) - 0.0002, SECONDARY, seed + j).t > 0.0 ? 1u : 0u;
    }
    return samples == 1u ? hits * 6u : hits;
}

float3 pigment(float2 uv, InstanceRecord obj, Surface s, float brush, float3 paperColor) {
    uint id = obj.object_id;
    float mottling = noise(uv * 4.0, id);
    float tooth = noise(uv * float2(67.0, 32.0), id);
    float paint = 1.0 + 0.13 * (brush - 0.5);
    if (obj.material_id == 1u)
        paint += 0.085 * sin(uv.y * 180.0 + 12.0 * noise(uv * float2(2.0, 14.0), id));
    if (obj.material_id == 2u) paint += 0.15 * (tooth - 0.5) + 0.12 * (mottling - 0.5);
    if (obj.material_id == 3u) {
        float2 joint = abs(frac(uv * 3.0) - 0.5);
        paint *= 1.0 - 0.43 * smoothstep(0.47, 0.495, max(joint.x, joint.y));
    }
    if (obj.material_id == 4u) paint += 0.08 * sin(uv.x * 49.0 + mottling * 6.0) + 0.1 * (tooth - 0.5);
    paint *= 1.0 - 0.50 * s.grime * mottling - 0.40 * s.stain * smoothstep(0.34, 0.64, mottling);
    return lerp(float3(s.r, s.g, s.b) * paint, paperColor, s.wear * smoothstep(0.68, 0.92, tooth));
}

uint4 shade(uint2 xy, FramePacket f, SceneParams sc, uint seed) {
    float2 uv = (float2(xy) + 0.5) / float2(f.width, f.height);
    float2 ndc = float2(2.0 * uv.x - 1.0, 1.0 - 2.0 * uv.y);
    float4 a = unproject(float4(ndc, 0, 1)), b = unproject(float4(ndc, 1, 1));
    float3 origin = a.xyz / a.w;
    float3 range = b.xyz - b.w * origin;
    float3 ray = normalize(range);
    float farT = abs(b.w) > 1e-9 ? length(range) / abs(b.w) : 1e6;
    Hit hit = trace(origin, ray, farT, PRIMARY, seed);
    float3 cool = float3(sc.cool_r, sc.cool_g, sc.cool_b);
    if (hit.t <= 0.0) {
        float3 sky = cool * (0.12 + 0.08 * uv.y);
        return uint4(asuint(1e8), 0u, packColor(tintGlass(sky, hit.glass)), 0u);
    }

    InstanceRecord obj = objects[hit.index];
    Surface s = surfaces[hit.index];
    float3 position = origin + ray * hit.t;
    float3 n = surfaceNormal(hit, obj, s, -ray);
    float3 forward = float3(sc.m30, sc.m31, sc.m32);
    float3 eye = float3(sc.eye_x, sc.eye_y, sc.eye_z);
    float depth = sc.eye_valid > 0.0 && dot(forward, forward) > 0.0
                ? dot(position - eye, normalize(forward)) : hit.t;
    float3 p = position + n * max(0.00025, hit.t * 0.000015);
    float3 local = hit.local * float3(s.size_x, s.size_y, s.size_z) * obj.scale;
    float2 paper = local.xy + local.z * float2(0.61, 0.79);
    float brush = noise(paper * float2(16.0, 42.0), obj.object_id);
    float3 warm = float3(sc.warm_r, sc.warm_g, sc.warm_b);
    float3 base = pigment(paper, obj, s, brush, 0.5 * (warm + cool));
    float rotation = TAU * random01(seed);
    uint ao = ambientHits(p, n, rotation, seed);
    float rim = pow(saturate(1.0 + dot(n, ray)), 2.0);
    float3 lit = cool * (0.23 + 0.18 * rim + 0.07 * n.y) * (1.0 - 0.15 * float(ao));
    uint blocked = 0u;
    [loop] for (uint k = 0; k < dispatch.lightCount; ++k) {
        GpuLightRecord light = lights[k];
        float3 d = float3(light.x, light.y, light.z) - p;
        float dist = max(length(d), 0.0001);
        float incidence = saturate(dot(n, d / dist));
        // The radius is the half-power distance shared with the other backends.
        float fade = 1.0 / (1.0 + pow(dist / light.radius, max(0.1, light.falloff)));
        float3 tint = float3(light.r, light.g, light.b) * light.intensity;
        lit += tint * light.ambient * fade;
        if (fade * incidence <= 0.0) continue;
        uint occluded = shadowHits(p, d, light, rotation, seed);
        if (k == 0u) blocked = occluded;
        float visibility = 1.0 - sc.shadow * float(occluded) / 6.0;
        float bands = float(sc.cel_bands - 1u);
        float level = saturate(incidence * fade + (brush - 0.5) * 0.07 * sc.gouache) * bands;
        float steps = (floor(level) + smoothstep(0.39, 0.61, frac(level))) / bands;
        lit += tint * lerp(steps, incidence * fade, 0.22) * visibility;
    }
    bool emits = (obj.flags & 1u) != 0u || obj.material_id == 6u;
    float3 rgb = base * (emits ? float3(1.2) : lit) * (1.0 + sc.gouache * (brush - 0.5) * 0.22);
    if (emits && obj.mesh_id == 8u) {
        // Eleven complete flicker cycles per 2^34 ns. Reduce the absolute
        // clock before conversion to float to avoid jumps at low-word wraps.
        float clock = float(f.ns_high & 3u) + float(f.ns_low) / 4294967296.0;
        rgb *= 0.78 + 0.22 * sin(TAU * (2.75 * clock + random01(obj.object_id)));
    }
    uint detail = packColor(n * 0.5 + 0.5) | (blocked << 24) | (ao << 28);
    return uint4(asuint(depth), detail, packColor(tintGlass(rgb, hit.glass)), hit.index + 1u);
}

uint4 sampleLayer(int2 xy, FramePacket f) {
    int2 p = clamp(xy, int2(0), int2(f.width, f.height) - 1);
    return layers[uint(p.y) * f.width + uint(p.x)];
}

// Pack the nearest stroke first, then its opacity, then a stable instance tie
// breaker. Integer max is order independent even for overlapping movers.
uint depthKey(float depth) {
    return uint(clamp(2048.0 - 96.0 * log2(max(depth, 1e-6)), 1.0, 4095.0));
}

void trailInk(int2 xy, FramePacket f, uint4 layer) {
    if (layer.w == 0u) return;
    Surface s = surfaces[layer.w - 1u];
    float2 v = float2(s.velocity_x, s.velocity_y);
    float speed = length(v);
    if (speed < 1.5 || s.ink <= 0.0) return;
    float reach = min(24.0, speed * 0.7);
    int steps = int(ceil(reach));
    uint key = depthKey(asfloat(layer.x)) << 20;
    [loop] for (int j = 1; j <= steps; ++j) {
        float u = float(j) / float(steps);
        int2 dst = xy - int2(round(v * (reach * u / speed)));
        if (any(dst < 0) || any(dst >= int2(f.width, f.height))) continue;
        uint alpha = uint(round(31.0 * saturate(s.ink * speed / 12.0) * (1.0 - u * 0.89)));
        if (alpha == 0u) continue;
        InterlockedMax(pixels[uint(dst.y) * f.width + uint(dst.x)], key | (alpha << 15) | (layer.w - 1u));
    }
}

// Only the completed first dispatch is sampled, including when a stroke crosses
// a workgroup boundary. Reject background trails behind a nearer occluder.
uint paint(int2 xy, FramePacket f, SceneParams sc, uint seed) {
    uint4 center = sampleLayer(xy, f);
    float depth = asfloat(center.x);
    float3 normal = unpackColor(center.y) * 2.0 - 1.0;
    float3 ink = float3(sc.ink_r, sc.ink_g, sc.ink_b);
    float3 c = unpackColor(center.z);
    float width = sc.line_width;
    uint inkGroup = 0u;
    float2 motion = float2(sc.pan_x, sc.pan_y);
    if (center.w != 0u) {
        inkGroup = objects[center.w - 1u].flags >> 8u;
        Surface s = surfaces[center.w - 1u];
        width *= s.ink;
        motion += float2(s.velocity_x, s.velocity_y);
    }
    float wobble = noise(float2(xy) * 0.15, f.seed_low);
    int radius = int(clamp(round(width * (0.68 + wobble * 0.68)), 1.0, 24.0));
    float edge = 0.0;
    float blur = saturate(abs(depth - sc.focus_m) / max(depth, 0.01)) * sc.aperture;
    float3 wash = c;
    float weight = 1.0;
    [unroll] for (int k = 0; k < 4; ++k) {
        int2 delta = int2((k == 0) - (k == 1), (k == 2) - (k == 3));
        uint4 neighbor = sampleLayer(xy + radius * delta, f);
        float relative = abs(depth - asfloat(neighbor.x)) / max(depth, 0.001);
        float bend = 1.0 - dot(normal, unpackColor(neighbor.y) * 2.0 - 1.0);
        float contour = max(smoothstep(0.009, 0.045, relative), smoothstep(0.09, 0.46, bend));
        if (center.w != neighbor.w) {
            // Only join adjacent pieces. Preserve occlusion and the outer silhouette.
            bool joined = false;
            if (inkGroup != 0u && neighbor.w != 0u && relative < 0.035)
                joined = (objects[neighbor.w - 1u].flags >> 8u) == inkGroup;
            contour = joined ? contour * 0.18 : max(contour, 0.75);
        }
        if (center.w == 0u && neighbor.w == 0u) contour = 0.0;
        edge = max(edge, contour);
        if (blur >= 0.5) {
            uint4 tap = sampleLayer(xy + int(round(blur)) * delta, f);
            if (asfloat(tap.x) <= depth * 1.04) {
                wash += unpackColor(tap.z);
                weight += 1.0;
            }
        }
    }
    c = wash / weight;
    float line = saturate(edge * min(1.0, width) * sc.ink_a * (0.75 + 0.34 * wobble));
    c = lerp(c, ink, line / (1.0 + 0.38 * blur));
    float speed = length(motion);
    if (speed > 0.5) {
        float2 trail = motion * min(1.0, 96.0 / speed);
        [unroll] for (int j = 1; j <= 5; ++j) {
            uint4 tap = sampleLayer(xy + int2(round(trail * (0.16 * float(j)))), f);
            if (asfloat(tap.x) > depth * 1.025) continue;
            float3 stroke = tap.w == center.w ? unpackColor(tap.z) : ink;
            c = lerp(c, stroke, (0.22 - 0.025 * float(j)) * saturate(speed / 10.0));
        }
    }
    uint strokeKey = pixels[uint(xy.y) * f.width + uint(xy.x)];
    if ((strokeKey >> 20) > depthKey(depth) && (strokeKey & 32767u) + 1u != center.w) {
        float alpha = float((strokeKey >> 15) & 31u) / 31.0;
        c = lerp(c, ink, alpha * sc.ink_a * (0.32 + 0.31 * wobble));
    }
    float grain = random01(seed) - 0.5;
    c *= 1.0 + sc.paper_contrast * (0.48 * grain + 0.25 * (wobble - 0.5));
    return packColor(sqrt(saturate(c))) | 0xff000000u;
}

[shader("compute")]
[numthreads(8, 8, 1)]
void main(uint3 id : SV_DispatchThreadID) {
    FramePacket f = frames[0];
    if (id.x >= f.width || id.y >= f.height || f.version != 1u) return;
    uint index = id.y * f.width + id.x;
    uint seed = mixBits(index ^ f.seed_low) ^ f.seed_high;
    SceneParams sc = scenes[0];
    if (dispatch.phase == 0u) {
        uint4 layer = shade(id.xy, f, sc, seed);
        layers[index] = layer;
        trailInk(int2(id.xy), f, layer);
    } else {
        pixels[index] = paint(int2(id.xy), f, sc, seed);
    }
}
