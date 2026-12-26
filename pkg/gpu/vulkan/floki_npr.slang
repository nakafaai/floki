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
    float4 veil; // Premultiplied pigment and remaining transmission.
};

bool luminous(InstanceRecord obj) {
    return any(bool2((obj.flags & 1u) != 0u, obj.material_id == 6u));
}

float flicker(FramePacket f, uint id) {
    // Eleven cycles per 2^34 ns, continuous across low-word wraps.
    float clock = float(f.ns_high & 3u) + float(f.ns_low) / 4294967296.0;
    return 0.78 + 0.22 * sin(TAU * (2.75 * clock + random01(id)));
}

// Object coordinates span [-0.5, 0.5]. Evaluate the projected ellipsoid
// radius so even flattened fog banks feather smoothly at grazing angles.
float coverage(uint mesh, float3 p, float3 d, float softness) {
    if (mesh == 9u) return smoothstep(0.0, 0.65, 1.0 - dot(p.xz, p.xz));
    if (any(uint3(mesh) == uint3(2, 5, 8))) {
        float3 offset = p - d * dot(p, d);
        return smoothstep(0.0, max(0.65, softness), 1.0 - dot(offset, offset));
    }
    // On a thin box the largest coordinate is the face itself.
    float3 a = abs(p);
    float edge = max(min(a.x, a.y), min(max(a.x, a.y), a.z));
    return smoothstep(0.0, max(0.12, softness), 1.0 - edge);
}

// Keep the nearest intersection per instance, including when a back face
// arrives first. All glass shares one key so only the closest pane tints.
Hit trace(float3 origin, float3 direction, float farT, FramePacket f) {
    RayDesc ray;
    ray.Origin = origin;
    ray.Direction = direction;
    ray.TMin = 0.0001;
    ray.TMax = max(ray.TMin, farT);
    RayQuery<RAY_FLAG_NONE> query;
    static const uint capacity = 16u;
    float4 front[capacity] = {}; // distance, instance, opacity, key
    uint count = 0;
    query.TraceRayInline(world, RAY_FLAG_NONE, PRIMARY, ray);
    while (query.Proceed()) {
        uint i = query.CandidateInstanceID();
        InstanceRecord obj = objects[i];
        Surface s = surfaces[i];
        float t = query.CandidateTriangleRayT();
        float3 d = query.CandidateObjectRayDirection();
        float3 p = 2.0 * (query.CandidateObjectRayOrigin() + d * t);
        bool glass = (obj.flags & 4u) != 0u;
        float alpha = s.alpha * select(glass, 1.0, coverage(obj.mesh_id, p, normalize(d), s.sdf_softness));
        if (alpha <= 0.0) continue;
        float key = select(glass, -1.0, float(i));
        uint j = 0;
        while (j < count) {
            if (front[j].w == key) break;
            ++j;
        }
        if (j < count) {
            if (select(front[j].x == t, front[j].y <= float(i), front[j].x < t)) continue;
        } else count = min(capacity, count + 1u);
        while (j > 0) {
            float4 prev = front[j - 1];
            if (select(prev.x == t, prev.y < float(i), prev.x < t)) break;
            if (j < capacity) front[j] = prev;
            --j;
        }
        if (j < capacity) front[j] = float4(t, float(i), alpha, key);
    }
    Hit h;
    h.t = 0.0;
    h.index = 0u;
    h.local = float3(0.0);
    h.veil = float4(0, 0, 0, 1);
    if (query.CommittedStatus() == COMMITTED_TRIANGLE_HIT) {
        h.t = query.CommittedRayT();
        h.index = query.CommittedInstanceID();
        h.local = query.CommittedObjectRayOrigin() + query.CommittedObjectRayDirection() * h.t;
    }
    for (uint j = 0; j < count; ++j) {
        float4 layer = front[j];
        if (layer.x >= select(h.t > 0.0, h.t, farT)) break;
        uint i = uint(layer.y);
        Surface s = surfaces[i];
        InstanceRecord obj = objects[i];
        float3 dye = float3(s.r, s.g, s.b);
        if (all(bool3(layer.w >= 0.0, obj.mesh_id == 8u, luminous(obj))))
            dye *= 1.2 * flicker(f, obj.object_id);
        h.veil.rgb += dye * (h.veil.a * layer.z);
        h.veil.a *= 1.0 - layer.z;
    }
    return h;
}

// Shadow and AO rays measure the nearest caster's opacity continuously.
float obstruction(float3 origin, float3 direction, float farT) {
    RayDesc ray;
    ray.Origin = origin;
    ray.Direction = direction;
    ray.TMin = 0.0001;
    ray.TMax = max(ray.TMin, farT);
    RayQuery<RAY_FLAG_NONE> query;
    query.TraceRayInline(world, RAY_FLAG_NONE, SECONDARY, ray);
    while (query.Proceed()) query.CommitNonOpaqueTriangleHit();
    if (query.CommittedStatus() != COMMITTED_TRIANGLE_HIT) return 0.0;
    return surfaces[query.CommittedInstanceID()].alpha;
}

// Signed distance in local metres for bevels, creases and concentric pigment.
float shapeDistance(float3 p, float3 halfSize, uint mesh, float bevel) {
    float r = min(bevel, min(halfSize.x, min(halfSize.y, halfSize.z)) * 0.98);
    float3 u = p / halfSize;
    if (any(uint3(mesh) == uint3(2, 5, 8)))
        return (length(u) - 1.0) * min(halfSize.x, min(halfSize.y, halfSize.z));
    if (any(uint3(mesh) == uint3(3, 4, 10))) {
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
    return select(dot(n, view) < 0.0, -n, n);
}

float3 tangent(float3 n) {
    return normalize(cross(select(abs(n.y) < 0.9, float3(0, 1, 0), float3(1, 0, 0)), n));
}

// Cosine-weighted hemisphere, truncated in metres to preserve local contacts.
float ambientHits(float3 p, float3 n, float rotation) {
    float3 x = tangent(n), y = cross(n, x);
    float hits = 0.0;
    [loop] for (uint j = 0; j < 4; ++j) {
        float angle = rotation + float(j) * 2.399963;
        float r2 = (float(j) + 0.5) * 0.25;
        float3 d = sqrt(1.0 - r2) * n + sqrt(r2) * (cos(angle) * x + sin(angle) * y);
        hits += obstruction(p, d, 0.72);
    }
    return hits;
}

float shadowHits(float3 p, float3 toLight, GpuLightRecord light, float rotation) {
    if (light.casts_shadow == 0u || dot(toLight, toLight) < 1e-8) return 0u;
    float3 z = normalize(toLight), x = tangent(z), y = cross(z, x);
    float hits = 0.0;
    uint samples = select(light.softness > 0.0, 6u, 1u);
    [loop] for (uint j = 0; j < samples; ++j) {
        float angle = rotation + float(j) * 2.399963;
        float radius = length(toLight) * tan(min(light.softness, 1.4)) * sqrt((float(j) + 0.5) / 6.0);
        float3 d = toLight + radius * (cos(angle) * x + sin(angle) * y);
        hits += obstruction(p, normalize(d), length(d) - 0.0002);
    }
    return select(samples == 1u, hits * 6.0, hits);
}

float3 pigment(float2 uv, InstanceRecord obj, Surface s, float brush, float3 paperColor) {
    uint id = obj.object_id;
    float mottling = noise(uv * 4.0, id);
    float tooth = noise(uv * float2(24.0, 11.0), id);
    float paint = 1.0 + 0.08 * (brush - 0.5);
    if (obj.material_id == 1u)
        paint += 0.056 * sin(uv.y * 96.0 + 12.0 * noise(uv * float2(2.0, 14.0), id));
    if (obj.material_id == 2u) paint += 0.08 * (tooth - 0.5) + 0.12 * (mottling - 0.5);
    if (obj.material_id == 3u) {
        float2 joint = abs(frac(uv * 3.0) - 0.5);
        paint *= 1.0 - 0.43 * smoothstep(0.47, 0.495, max(joint.x, joint.y));
    }
    if (obj.material_id == 4u) paint += 0.08 * sin(uv.x * 49.0 + mottling * 6.0) + 0.1 * (tooth - 0.5);
    paint *= 1.0 - 0.50 * s.grime * mottling - 0.40 * s.stain * smoothstep(0.34, 0.64, mottling);
    return lerp(float3(s.r, s.g, s.b) * paint, paperColor, 0.32 * s.wear * smoothstep(0.66, 0.95, tooth));
}

// Band the surface orientation. Distance and visibility are continuous
// envelopes, so moving a lamp cannot stamp a circular step on a flat wall.
float celLight(float facing, float fade, float up, uint bands, float paint) {
    float feather = 0.06 + 0.12 / float(bands);
    float mid = smoothstep(0.18 - feather, 0.18 + feather, facing);
    float high = smoothstep(0.65 - feather, 0.65 + feather, facing);
    float cel = select(bands == 2u, smoothstep(0.31, 0.51, facing), 0.44 * mid + 0.56 * high);
    float cone = 0.16 + 0.84 * smoothstep(0.35, 0.93, up);
    return lerp(cel, facing, 0.12) * fade * lerp(1.0, cone, paint);
}

// Palette anchors in the renderer's square-root transfer space.
// Keep neutral art neutral, and retain blue practicals as a dim counterlight.
float3 lampDye(float3 tint, float chroma) {
    float key = smoothstep(-0.52, -0.08, tint.r - tint.b);
    float3 amber = float3(244, 174, 82) / 255.0;
    return lerp(tint, amber * amber, chroma * key * 0.76) * lerp(1.0, 0.16 + 1.14 * key, chroma);
}

float3 nightWash(float3 base, float3 cool, float chroma, float rim, float ao) {
    float3 indigo = float3(17, 27, 58) / 255.0;
    float value = saturate(dot(base, float3(0.9, 1.5, 0.6)));
    float3 shade = lerp(cool * 0.065, indigo * indigo, chroma);
    return (shade * value + base * (0.038 + 0.10 * rim)) * (ao * saturate(cool.r + cool.g + cool.b));
}

uint4 shade(uint2 xy, FramePacket f, SceneParams sc) {
    float2 uv = (float2(xy) + 0.5) / float2(f.width, f.height);
    float2 ndc = float2(2.0 * uv.x - 1.0, 1.0 - 2.0 * uv.y);
    float4 a = unproject(float4(ndc, 0, 1)), b = unproject(float4(ndc, 1, 1));
    float3 origin = a.xyz / a.w;
    float3 range = b.xyz - b.w * origin;
    float3 ray = normalize(range);
    float farT = abs(b.w) > 1e-9 ? length(range) / abs(b.w) : 1e6;
    Hit hit = trace(origin, ray, farT, f);
    float3 cool = float3(sc.cool_r, sc.cool_g, sc.cool_b);
    if (hit.t <= 0.0) {
        float3 sky = cool * (0.12 + 0.08 * uv.y);
        return uint4(asuint(1e8), 0u, packColor(hit.veil.rgb + hit.veil.a * sky), 0u);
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
    float brush = noise(paper * float2(6.0, 17.0), obj.object_id);
    float3 warm = float3(sc.warm_r, sc.warm_g, sc.warm_b);
    float3 base = pigment(paper, obj, s, brush, 0.5 * (warm + cool));
    float rotation = TAU * random01(obj.object_id);
    float ao = ambientHits(p, n, rotation);
    float rim = pow(saturate(1.0 + dot(n, ray)), 2.0);
    float chroma = saturate(1.5 * (warm.r - warm.b));
    float3 lit = nightWash(base, cool, chroma, rim, 1.0 - 0.15 * float(ao));
    uint blocked = 0u;
    [loop] for (uint k = 0; k < dispatch.lightCount; ++k) {
        GpuLightRecord light = lights[k];
        float3 d = float3(light.x, light.y, light.z) - p;
        float dist = max(length(d), 0.0001);
        float incidence = saturate((dot(n, d / dist) + 0.12) / 1.12);
        // The radius is the half-power distance shared with the other backends.
        float fade = 1.0 / (1.0 + pow(dist / light.radius, max(0.1, light.falloff)));
        float3 tint = lampDye(float3(light.r, light.g, light.b), chroma) * light.intensity;
        lit += base * tint * (0.18 * light.ambient * fade);
        if (fade * incidence <= 0.0) continue;
        float occluded = shadowHits(p, d, light, rotation);
        if (k == 0u) blocked = uint(round(occluded));
        float visibility = 1.0 - sc.shadow * float(occluded) / 6.0;
        float paint = saturate(sc.gouache * 3.0);
        // Bounce light opens the shadow on skin and, more subtly, fabric.
        paint *= 1.0 - 0.82 * float(obj.material_id == 5u) - 0.38 * float(obj.material_id == 4u);
        float cel = celLight(incidence, fade, d.y / dist, sc.cel_bands, paint);
        lit += base * tint * (cel * visibility);
    }
    bool emits = luminous(obj);
    float3 rgb = select(emits, base * 1.2, lit) * (1.0 + sc.gouache * (brush - 0.5) * 0.14);
    if (all(bool2(emits, obj.mesh_id == 8u))) rgb *= flicker(f, obj.object_id);
    uint detail = packColor(n * 0.5 + 0.5) | (blocked << 24) | (uint(round(ao)) << 28);
    return uint4(asuint(depth), detail, packColor(hit.veil.rgb + hit.veil.a * rgb), hit.index + 1u);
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
        if (any(uint2(dst) >= uint2(f.width, f.height))) continue;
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
    float3 soot = float3(20, 12, 10) / 255.0;
    ink = lerp(ink, soot * soot, saturate(1.5 * (sc.warm_r - sc.warm_b)));
    float width = 0.0;
    uint inkGroup = 0u;
    float2 motion = float2(sc.pan_x, sc.pan_y);
    if (center.w != 0u) {
        inkGroup = objects[center.w - 1u].flags >> 8u;
        Surface s = surfaces[center.w - 1u];
        width = sc.line_width * s.ink;
        motion += float2(s.velocity_x, s.velocity_y);
    }
    float wobble = noise(float2(xy) * float2(0.034, 0.072), f.seed_low);
    int radius = int(clamp(round(width * (1.04 + wobble * 0.48)), 1.0, 24.0));
    float edge = 0.0;
    float blur = saturate(abs(depth - sc.focus_m) / max(depth, 0.01)) * sc.aperture;
    float3 wash = c;
    float weight = 1.0;
    [unroll] for (int k = 0; k < 4; ++k) {
        int2 delta = int2((k == 0) - (k == 1), (k == 2) - (k == 3));
        uint4 neighbor = sampleLayer(xy + radius * delta, f);
        float relative = abs(depth - asfloat(neighbor.x)) / max(depth, 0.001);
        float bend = 1.0 - dot(normal, unpackColor(neighbor.y) * 2.0 - 1.0);
        float contour = max(smoothstep(0.018, 0.065, relative), smoothstep(0.09, 0.46, bend));
        if (center.w != neighbor.w) {
            // Only join adjacent pieces. Preserve occlusion and the outer silhouette.
            bool joined = false;
            if (inkGroup != 0u && neighbor.w != 0u && relative < 0.035)
                joined = (objects[neighbor.w - 1u].flags >> 8u) == inkGroup;
            contour = select(joined, contour * 0.18, 1.0);
            if (neighbor.w != 0u && surfaces[neighbor.w - 1u].ink <= 0.0) contour = 0.0;
        } else {
            contour *= 0.64 / sqrt(float(radius));
        }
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
    float line = saturate(edge * saturate(width * 1.45) * sc.ink_a);
    c = lerp(c, ink, line / (1.0 + 0.13 * blur));
    float speed = length(motion);
    if (speed > 0.5) {
        float2 trail = motion * min(1.0, 96.0 / speed);
        [unroll] for (int j = 1; j <= 5; ++j) {
            uint4 tap = sampleLayer(xy + int2(round(trail * (0.16 * float(j)))), f);
            if (asfloat(tap.x) > depth * 1.025) continue;
            c = lerp(c, unpackColor(tap.z), (0.22 - 0.025 * float(j)) * saturate(speed / 10.0));
        }
    }
    uint strokeKey = pixels[uint(xy.y) * f.width + uint(xy.x)];
    if (all(bool3(width > 0.0, (strokeKey >> 20) > depthKey(depth), (strokeKey & 32767u) + 1u != center.w))) {
        float alpha = float((strokeKey >> 15) & 31u) / 31.0;
        c = lerp(c, ink, alpha * sc.ink_a * (0.32 + 0.31 * wobble));
    }
    float grain = random01(seed) - 0.5;
    c *= 1.0 + sc.paper_contrast * (0.19 * grain + 0.18 * (wobble - 0.5));
    return packColor(sqrt(saturate(c))) | 0xff000000u;
}

[shader("compute")]
[numthreads(8, 8, 1)]
void main(uint3 id : SV_DispatchThreadID) {
    FramePacket f = frames[0];
    if (any(id.xy >= uint2(f.width, f.height)) || f.version != 1u) return;
    uint index = id.y * f.width + id.x;
    uint seed = mixBits(index ^ f.seed_low) ^ f.seed_high;
    SceneParams sc = scenes[0];
    if (dispatch.phase == 0u) {
        uint4 layer = shade(id.xy, f, sc);
        layers[index] = layer;
        trailInk(int2(id.xy), f, layer);
    } else {
        pixels[index] = paint(int2(id.xy), f, sc, seed);
    }
}
