// The same kernels compile as SM 5.1 and Metal 3. Buffer fields follow the
// scalar ABI. No cbuffer packing or platform-dependent float3 array stride.
#ifdef __METAL_VERSION__
#include <metal_stdlib>
using namespace metal;
#define lerp mix
#define frac fract
#define DYNAMIC
#define FIXED
#define GEOMETRY , device const Item *items, device const Node *nodes
#define GEOM_CALL , items, nodes
#define FRAME constant Frame &f
#else
#define DYNAMIC [loop]
#define FIXED [unroll]
#define GEOMETRY
#define GEOM_CALL
#define FRAME Frame f
#endif

struct Light {
    float4 positionRadius;
    float4 rgbPower;
    uint castShadow;
    float softness, falloff, ambient;
};

struct Frame {
    uint4 header, clockSeed;
    float4 vp[4];
    float4 ink, warm, cool, lamp;
    float width, paper;
    uint bands;
    float gouache;
    float4 lens, eye;
    float4 inv[4];
    uint4 sizes;
    Light lights[8];
};

struct Item {
    uint4 ids;
    float4 positionScale, sizeRadius, rotation, pigmentWear;
    float4 dirtInkVelocity, normalStain, alphaSdf;
};

struct Node { float4 lowSkip, highId; };
struct Ground { float4 normalDepth, rgbIndex; };
struct Wash { uint pigment; float depth, vx, vy; };
struct Ray { float3 origin, direction, reciprocal; };
struct Hit { float t; int index; float4 veil; };

#ifndef __METAL_VERSION__
StructuredBuffer<Frame> parameters : register(t0);
StructuredBuffer<Item> items : register(t1);
StructuredBuffer<Node> nodes : register(t2);
StructuredBuffer<Ground> ground : register(t3);
StructuredBuffer<Wash> wash : register(t4);
StructuredBuffer<uint> rgba : register(t5);
RWStructuredBuffer<Ground> groundOut : register(u0);
RWStructuredBuffer<Wash> washOut : register(u1);
RWStructuredBuffer<uint> resolved : register(u2);
RWStructuredBuffer<uint> nv12 : register(u3);
#endif

float hash2(float2 p) {
    float3 q = frac(p.xyx * float3(0.1031,0.1137,0.0973));
    q += dot(q,q.yzx+31.71);
    return frac((q.x+q.y)*q.z);
}

float grain(float2 p) {
    float2 i = floor(p), t = frac(p);
    t = t*t*(3.0-2.0*t);
    return lerp(lerp(hash2(i),hash2(i+float2(1,0)),t.x),
                lerp(hash2(i+float2(0,1)),hash2(i+float2(1,1)),t.x),t.y);
}

float3 unitVector(float3 v) { return v*rsqrt(max(1e-16,dot(v,v))); }

float3 turn(float4 q, float3 v) {
    return v+2.0*cross(q.xyz,cross(q.xyz,v)+q.w*v);
}

float3 localPoint(Item it, float3 p) {
    return turn(float4(-it.rotation.xyz,it.rotation.w),p-it.positionScale.xyz);
}

Ray makeRay(float3 p, float3 d) {
    Ray r;
    r.origin = p;
    r.direction = d;
    r.reciprocal = (step(0.0,d)*2.0-1.0)/max(abs(d),float3(1e-9,1e-9,1e-9));
    return r;
}

float2 interval(Ray r, float3 lo, float3 hi) {
    float3 a = (lo-r.origin)*r.reciprocal, b = (hi-r.origin)*r.reciprocal;
    float3 near3 = min(a,b), far3 = max(a,b);
    return float2(max(max(near3.x,near3.y),near3.z),min(min(far3.x,far3.y),far3.z));
}

float3 extent(Item it) { return it.sizeRadius.xyz*(0.5*it.positionScale.w); }

float boxDistance(float3 p, float3 e, float bevel) {
    float3 q = abs(p)-e+bevel;
    return length(max(q,0.0))+min(0.0,max(q.x,max(q.y,q.z)))-bevel;
}

float profileDistance(float2 q) {
    return length(max(q,0.0))+min(0.0,max(q.x,q.y));
}

// Signed distances in metres. Ellipsoids use a conservative gradient bound.
// Cloth folds, taper and rounded corners stay inside their transformed bounds.
float field(Item it, float3 p) {
    float3 e = extent(it);
    uint k = it.ids.x;
    float radius = min(e.x,min(e.y,e.z));
    float bevel = min(it.sizeRadius.w*it.positionScale.w,radius*0.99);
    float h = clamp(p.y/e.y,-1.0,1.0);
    float taper = clamp(it.alphaSdf.z,-0.85,0.85);
    float distanceToShape = 0.0;
    if (k == 1u || k == 9u) {
        float side = (length(p.xz/e.xz)-1.0)*min(e.x,e.z);
        distanceToShape = profileDistance(float2(side,abs(p.y)-e.y)+bevel)-bevel;
    } else if (k == 2u || k == 5u || k == 8u) {
        float3 v = p/e;
        if (k == 5u) {
            v.x /= 1.0-0.21*smoothstep(0.08,0.93,-h);
            v.z += 0.065*max(-h,0.0);
        }
        distanceToShape = (length(v)-1.0)*radius;
    } else if (k == 3u || k == 4u || k == 10u) {
        float r = radius;
        p.y -= clamp(p.y,r-e.y,e.y-r);
        float shrink = k == 4u ? 0.22 : k == 10u ? 0.42 : 0.0;
        r *= 1.0-saturate((shrink+abs(taper))*(0.5-0.5*h*(taper < 0.0 ? -1.0 : 1.0)));
        distanceToShape = length(p)-r;
    } else {
        if (k == 6u) {
            float folds = 0.36+0.36*saturate(abs(it.alphaSdf.w));
            float pleat = sin(p.x/e.x*11.0+1.6*h+sin(5.0*h)*0.3);
            p.z -= pleat*folds*e.z;
            e.z *= 1.0-folds;
            bevel = min(bevel,e.z*0.95);
        }
        distanceToShape = boxDistance(p,e,bevel);
    }
    return distanceToShape;
}

float intersectItem(Item it, Ray r, float limit) {
    float3 e = extent(it);
    Ray localRay = makeRay(localPoint(it,r.origin),turn(float4(-it.rotation.xyz,it.rotation.w),r.direction));
    float2 span = interval(localRay,-e,e);
    float t = max(0.0,span.x);
    float end = min(limit,span.y);
    float nearest = limit;
    if (t <= end) {
        if ((it.ids.x == 0u || it.ids.x == 7u) && it.sizeRadius.w == 0.0) {
            nearest = span.x >= 0.0 ? t : min(span.y,limit);
        } else {
            float eps = min(0.00045,min(e.x,min(e.y,e.z))*0.006);
            DYNAMIC for (int stepNo = 0; stepNo < 56 && t <= end+eps; ++stepNo) {
                float dist = abs(field(it,localRay.origin+localRay.direction*t));
                if (dist <= eps) {
                    nearest = min(limit,t);
                    break;
                }
                t += dist*(it.ids.x == 6u ? 0.64 : 0.92);
            }
        }
    }
    return nearest;
}

float3 normalAt(Item it, float3 p) {
    float3 e = extent(it);
    float eps = min(0.001,min(e.x,min(e.y,e.z))*0.1);
    float3 d = float3(eps,0,0);
    float3 n = float3(field(it,p+d.xyz)-field(it,p-d.xyz),
                      field(it,p+d.yxz)-field(it,p-d.yxz),
                      field(it,p+d.yzx)-field(it,p-d.yzx));
    return unitVector(unitVector(n)+it.normalStain.xyz);
}

uint mixBits(uint v) {
    v = (v^(v>>16u))*0x7feb352du;
    v = (v^(v>>15u))*0x846ca68bu;
    return v^(v>>16u);
}

// The Metal and D3D12 kernels use the same normalized local footprint as
// the Vulkan ray query. A decal lies in XZ, a particle is an ellipsoid.
float coverage(Item it, Ray r, float t) {
    float3 e = extent(it);
    float3 p = localPoint(it,r.origin+r.direction*t)/e;
    uint mesh = it.ids.x;
    float alpha = 1.0;
    if (mesh == 9u) {
        alpha = smoothstep(0.0,0.65,1.0-dot(p.xz,p.xz));
    } else if (mesh == 2u || mesh == 5u || mesh == 8u) {
        float3 d = normalize(turn(float4(-it.rotation.xyz,it.rotation.w),r.direction)/e);
        float3 offset = p-d*dot(p,d);
        alpha = smoothstep(0.0,max(0.65,it.alphaSdf.y),1.0-dot(offset,offset));
    } else {
        float3 a = abs(p);
        float edge = max(min(a.x,a.y),min(max(a.x,a.y),a.z));
        alpha = smoothstep(0.0,max(0.12,it.alphaSdf.y),1.0-edge);
    }
    return alpha;
}

float flicker(uint2 ticks, uint id) {
    float clock = float(ticks.y&3u)+float(ticks.x)/4294967296.0;
    float phase = float(mixBits(id)>>8u)*(1.0/16777216.0);
    return 0.78+0.22*sin(6.28318530718*(2.75*clock+phase));
}

// A shadow only needs the nearest caster, never a stack of colour layers.
Hit shadowHit(Ray r, float limit, uint nodeCount, int owner GEOMETRY) {
    Hit hit;
    hit.t = limit;
    hit.index = -1;
    hit.veil = float4(0,0,0,1);
    uint j = 0;
    DYNAMIC while (j < nodeCount) {
        Node node = nodes[j];
        float2 span = interval(r,node.lowSkip.xyz,node.highId.xyz);
        if (span.y < max(0.0,span.x) || span.x > hit.t) {
            j = uint(node.lowSkip.w);
            continue;
        }
        ++j;
        int idx = int(node.highId.w);
        if (idx < 0 || idx == owner) continue;
        Item it = items[idx];
        if (it.alphaSdf.x <= 0.0 || (it.ids.w&3u) != 0u || it.ids.y == 6u) continue;
        float t = intersectItem(it,r,hit.t);
        if (t < hit.t) {
            hit.t = t;
            hit.index = idx;
        }
    }
    return hit;
}

#define FRONT_CAPACITY 16
Hit traceRay(Ray r, float limit, uint nodeCount, uint2 ticks GEOMETRY) {
    Hit hit;
    hit.t = limit;
    hit.index = -1;
    hit.veil = float4(0,0,0,1);
    float4 front[FRONT_CAPACITY]; // distance, instance, opacity, key
    FIXED for (uint slot = 0; slot < FRONT_CAPACITY; ++slot) front[slot] = float4(0,0,0,0);
    uint count = 0;
    uint j = 0;
    DYNAMIC while (j < nodeCount) {
        Node node = nodes[j];
        float2 span = interval(r,node.lowSkip.xyz,node.highId.xyz);
        if (span.y < max(0.0,span.x) || span.x > hit.t) {
            j = uint(node.lowSkip.w);
            continue;
        }
        ++j;
        int idx = int(node.highId.w);
        if (idx < 0) continue;
        Item it = items[idx];
        if (it.alphaSdf.x <= 0.0) continue;
        float t = intersectItem(it,r,hit.t);
        if (t >= hit.t) continue;
        bool glass = (it.ids.w&4u) != 0u;
        if (!glass && it.alphaSdf.x == 1.0) {
            hit.t = t;
            hit.index = idx;
            continue;
        }
        float opacity = it.alphaSdf.x*(glass ? 1.0 : coverage(it,r,t));
        if (opacity <= 0.0) continue;
        // A BVH leaf occurs once. Only glass can replace an existing layer.
        uint k = count;
        if (glass) {
            FIXED for (uint g = 0; g < FRONT_CAPACITY; ++g) {
                if (g == count) break;
                if (front[g].w < 0.0) { k = g; break; }
            }
        }
        if (k < count) {
            if (front[k].x < t || (front[k].x == t && front[k].y <= float(idx))) continue;
        } else count = min(uint(FRONT_CAPACITY),count+1u);
        FIXED for (uint shift = 0; shift < FRONT_CAPACITY; ++shift) {
            if (k == 0) break;
            float4 prev = front[k-1];
            if (prev.x < t || (prev.x == t && prev.y < float(idx))) break;
            if (k < FRONT_CAPACITY) front[k] = prev;
            --k;
        }
        if (k < FRONT_CAPACITY) front[k] = float4(t,float(idx),opacity,glass ? -1.0 : float(idx));
    }
    DYNAMIC for (uint k = 0; k < count; ++k) {
        float4 layer = front[k];
        if (layer.x >= hit.t) break;
        Item it = items[uint(layer.y)];
        float3 dye = it.pigmentWear.xyz;
        if (layer.w >= 0.0 && it.ids.x == 8u && ((it.ids.w&1u) != 0u || it.ids.y == 6u))
            dye *= 1.2*flicker(ticks,it.ids.z);
        hit.veil.rgb += dye*(hit.veil.a*layer.z);
        hit.veil.a *= 1.0-layer.z;
    }
    return hit;
}

float contact(float3 p, float3 n, int owner, uint count GEOMETRY) {
    float ao = 0.0;
    float3 probe = p+n*0.085;
    uint j = 0;
    DYNAMIC while (j < count) {
        Node b = nodes[j];
        float3 d = max(b.lowSkip.xyz-probe,probe-b.highId.xyz);
        if (max(d.x,max(d.y,d.z)) > 0.26) {
            j = uint(b.lowSkip.w);
            continue;
        }
        ++j;
        int idx = int(b.highId.w);
        if (idx < 0 || idx == owner) continue;
        Item o = items[idx];
        if ((o.ids.w&2u) != 0u || o.ids.x >= 8u) continue;
        float gap = field(o,localPoint(o,probe));
        ao = max(ao,(1.0-smoothstep(-0.02,0.26,gap))*o.alphaSdf.x);
    }
    return 1.0-0.40*ao;
}

float2 projectBrush(float3 p, float3 n) {
    float3 axis = abs(n);
    return axis.y > max(axis.x,axis.z) ? p.xz : (axis.x > axis.z ? p.zy : p.xy);
}

// All patterns are anchored to local coordinates, including when the lens pans.
float3 surfacePaint(Item it, float3 p, float3 n, float2 seed) {
    float2 uv = projectBrush(p,n);
    float2 st = uv+seed+float2(float(it.ids.z%157u),float(it.ids.z%79u))*0.19;
    float pool = grain(st*3.4), fleck = grain(st*47.0);
    float3 dye = it.pigmentWear.xyz;
    float value = 0.92+pool*0.14+fleck*0.05;
    uint material = it.ids.y;
    if (material == 1u) {
        float knot = length(float2(frac(st.x*0.81)-0.5,frac(st.y*2.7)-0.5));
        float fibre = st.y*126.0 + grain(st*float2(2,15))*7.0 + 1.9*sin(knot*13.0);
        float pores = grain(st*float2(6,250));
        value *= 0.86+0.07*sin(fibre)+0.06*sin(fibre*2.37)+0.14*pores;
        value *= 0.55+0.45*smoothstep(0.0,0.009,abs(frac(uv.y*4.5+0.5)-0.5));
    } else if (material == 2u) {
        float cracks = abs(grain(st*5.2+pool*1.6+fleck*0.09)-0.51);
        float fracture = (1.0-smoothstep(0.002,0.016,cracks))*smoothstep(0.25,0.69,pool);
        value *= (1.0-fracture*(0.22+it.pigmentWear.w*0.52))*(0.82+0.29*fleck);
    } else if (material == 3u) {
        float2 tiled = uv*2.5;
        float2 seam = abs(frac(tiled)-0.5);
        float mortar = smoothstep(0.472,0.498,max(seam.x,seam.y)+0.008*(fleck-0.5));
        value *= (0.85+0.21*hash2(floor(tiled)))*(1.0-0.56*mortar);
        dye *= 1.0-0.18*mortar;
    } else if (material == 4u || it.ids.x == 6u) {
        float crease = abs(sin(uv.x*27.0+2.1*pool+uv.y*3.8));
        float weave = grain(st*float2(135,64));
        value *= 0.74+0.23*smoothstep(0.0,0.39,crease)+0.07*weave;
    } else if (material == 5u) {
        dye *= lerp(0.75,1.0,smoothstep(-0.3,0.68,n.z));
    }
    float damp = smoothstep(0.39,0.8,grain(st*float2(8,2))+0.17*(fleck-0.5));
    float dirt = it.dirtInkVelocity.x*(0.24+0.76*damp)+it.normalStain.w*(1.0-pool);
    value *= 1.0-0.22*it.pigmentWear.w*smoothstep(0.56,0.78,fleck);
    return max(0.0,dye*value*(1.0-0.61*saturate(dirt)));
}

// Band the surface orientation. Distance and visibility are continuous
// envelopes, so moving a lamp cannot stamp a circular step on a flat wall.
float celLight(float facing, float fade, float up, uint bands, float paint) {
    float feather = 0.06 + 0.12 / float(bands);
    float mid = smoothstep(0.18 - feather, 0.18 + feather, facing);
    float high = smoothstep(0.65 - feather, 0.65 + feather, facing);
    float cel = bands == 2u ? smoothstep(0.31, 0.51, facing) : 0.44 * mid + 0.56 * high;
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

float3 illuminate(Hit hit, Ray ray, float3 pos, float3 n, float3 base, uint material, FRAME GEOMETRY) {
    if (dot(n,ray.direction) > 0.0) n = -n;
    float ao = contact(pos,n,hit.index,f.sizes.z GEOM_CALL);
    float rim = pow(saturate(1.0+dot(n,ray.direction)),2.0);
    float paint = saturate(f.gouache*3.0);
    float chroma = saturate(1.5*(f.warm.r-f.warm.b));
    float3 wash = nightWash(base,f.cool.rgb,chroma,rim,ao);
    // Retain the calibrated unpainted pigment when gouache is disabled.
    float3 fill = f.cool.rgb*(0.30+0.15*n.y+0.26*rim)+0.07;
    float3 lit = fill*ao;
    DYNAMIC for (uint j = 0u; j < f.sizes.y; ++j) {
        Light lamp = f.lights[j];
        float3 delta = lamp.positionRadius.xyz-pos;
        float range = max(0.001,length(delta));
        float3 dir = delta/range;
        float cosine = saturate((dot(n,dir)+0.12)/1.12);
        float falloff = 1.0/(1.0+pow(abs(range/lamp.positionRadius.w),max(0.1,lamp.falloff)));
        float vis = 1.0;
        if (lamp.castShadow != 0u && cosine > 0.0 && f.lens.w > 0.0) {
            Ray shadowRay = makeRay(pos+n*0.0015,dir);
            Hit blocker = shadowHit(shadowRay,range-0.002,f.sizes.z,hit.index GEOM_CALL);
            if (blocker.index >= 0) {
                Item occ = items[blocker.index];
                float penumbra = max(0.001,lamp.softness*blocker.t);
                float3 rel = localPoint(occ,shadowRay.origin+dir*(blocker.t+penumbra));
                float solid = 1.0-smoothstep(-penumbra,penumbra,field(occ,rel));
                vis -= f.lens.w*occ.alphaSdf.x*(0.5+0.5*solid);
            }
        }
        float cone = paint*(1.0-0.82*float(material == 5u)-0.38*float(material == 4u));
        float cel = celLight(cosine,falloff,dir.y,f.bands,cone);
        float3 tint = lampDye(lamp.rgbPower.rgb,chroma)*lamp.rgbPower.w;
        wash += base*tint*(cel*vis+0.18*lamp.ambient*falloff);
        if (paint < 1.0) {
            float flux = saturate((dot(n,dir)+0.18)/1.18)*falloff*vis;
            float bands = float(f.bands-1u);
            float level = flux*bands;
            float stepped = (floor(level)+smoothstep(0.32,0.68,frac(level)))/bands;
            float dry = lerp(flux,stepped,0.36)+lamp.ambient*falloff;
            lit += lamp.rgbPower.rgb*lamp.rgbPower.w*dry*lerp(1.0,ao,0.55);
        }
    }
    float3 glaze = base*lit+rim*f.cool.rgb*0.055;
    float distanceFog = saturate((hit.t-3.5)*0.024);
    return lerp(lerp(glaze,f.cool.rgb*0.48,distanceFog),wash,paint);
}

struct Pigment { float3 color, normal; };

Pigment shade(Hit hit, Ray ray, float2 seed, FRAME GEOMETRY) {
    Pigment result;
    float sky = saturate(0.55+0.38*ray.direction.y);
    result.color = f.cool.rgb*(0.14+0.23*sky)+f.warm.rgb*0.035;
    result.normal = float3(0,0,0);
    if (hit.index >= 0) {
        Item it = items[hit.index];
        float3 pos = ray.origin+ray.direction*hit.t;
        float3 p = localPoint(it,pos);
        float3 localNormal = normalAt(it,p);
        result.normal = turn(it.rotation,localNormal);
        float3 base = surfacePaint(it,p,localNormal,seed);
        if ((it.ids.w&1u) != 0u || it.ids.y == 6u) {
            result.color = base*1.35+0.26*f.warm.rgb;
            if (it.ids.x == 8u) result.color *= flicker(f.clockSeed.xy,it.ids.z);
        } else result.color = illuminate(hit,ray,pos,result.normal,base,it.ids.y,f GEOM_CALL);
    }
    return result;
}

float4 unproject(float4 clip, FRAME) {
    return float4(dot(f.inv[0],clip),dot(f.inv[1],clip),dot(f.inv[2],clip),dot(f.inv[3],clip));
}

#ifdef __METAL_VERSION__
kernel void paint(uint2 xy [[thread_position_in_grid]], constant Frame &f [[buffer(0)]],
    device const Item *items [[buffer(1)]], device const Node *nodes [[buffer(2)]],
    device Ground *groundOut [[buffer(3)]]) {
#else
[numthreads(8,8,1)]
void paint(uint3 groupPixel : SV_DispatchThreadID) {
    uint2 xy = groupPixel.xy;
    Frame f = parameters[0];
#endif
    uint2 size = f.header.yz;
    if (any(xy >= size)) return;
    float2 ndc = (float2(xy)+0.5)/float2(size)*float2(2,-2)+float2(-1,1);
    float4 a = unproject(float4(ndc,0,1),f);
    float4 b = unproject(float4(ndc,1,1),f);
    float3 start = a.xyz/a.w;
    float3 end = b.xyz/max(1e-8,b.w);
    Ray ray = makeRay(start,unitVector(end-start));
    float limit = length(end-start);
    Hit hit = traceRay(ray,limit,f.sizes.z,f.clockSeed.xy GEOM_CALL);
    float2 seed = float2(f.clockSeed.zw%uint2(541u,571u))*0.021;
    Pigment pigment = shade(hit,ray,seed,f GEOM_CALL);
    float3 rgb = hit.veil.rgb+hit.veil.a*pigment.color;
    float3 normal = pigment.normal;
    float depth = 1e5;
    if (hit.index >= 0) {
        float3 pos = start+ray.direction*hit.t;
        depth = max(0.001,dot(f.vp[3],float4(pos,1)));
        if (abs(f.vp[3].w-1.0) < 1e-6 && dot(f.vp[3].xyz,f.vp[3].xyz) < 1e-8)
            depth = length(pos-f.eye.xyz);
        else if (f.eye.w > 0.0) depth = max(0.001,dot(f.vp[3].xyz,pos-f.eye.xyz));
    }
    // A soft shoulder preserves bright practicals without glossy highlights.
    rgb = sqrt(saturate(rgb/(0.92+0.34*rgb)));
    Ground g;
    g.normalDepth = float4(normal,depth);
    int tag = hit.index;
    if (hit.index >= 0) {
        if (items[hit.index].ids.x == 8u) tag = -2-hit.index;
    }
    g.rgbIndex = float4(rgb,float(tag));
    groundOut[xy.y*size.x+xy.x] = g;
}

uint pixelIndex(int2 p, uint2 size) {
    int2 c = clamp(p,int2(0,0),int2(size)-int2(1,1));
    return uint(c.y)*size.x+uint(c.x);
}

uint packColor(float3 rgb) {
    uint3 u = uint3(floor(saturate(rgb)*255.0+0.5));
    return u.r | (u.g<<8u) | (u.b<<16u) | 0xff000000u;
}

float3 unpackColor(uint u) {
    return float3(float(u&255u),float((u>>8u)&255u),float((u>>16u)&255u))/255.0;
}

#ifdef __METAL_VERSION__
kernel void outline(uint2 xy [[thread_position_in_grid]], constant Frame &f [[buffer(0)]],
    device const Item *items [[buffer(1)]], device const Ground *ground [[buffer(3)]],
    device Wash *washOut [[buffer(4)]]) {
#else
[numthreads(8,8,1)]
void outline(uint3 groupPixel : SV_DispatchThreadID) {
    uint2 xy = groupPixel.xy;
    Frame f = parameters[0];
#endif
    uint2 size = f.header.yz;
    if (any(xy >= size)) return;
    uint index = xy.y*size.x+xy.x;
    Ground center = ground[index];
    int id = int(center.rgbIndex.w);
    bool particle = id < -1;
    if (particle) id = -2-id;
    float2 velocity = f.lens.yz;
    float thickness = 0.0;
    bool cloth = false;
    uint inkGroup = 0u;
    if (id >= 0) {
        Item it = items[id];
        velocity += it.dirtInkVelocity.zw;
        thickness = it.dirtInkVelocity.y;
        if (it.ids.x == 8u) thickness *= 0.16;
        cloth = it.ids.x == 6u;
        inkGroup = it.ids.w >> 8u;
    }
    float2 pixel = float2(xy);
    float wobble = grain(pixel*float2(0.034,0.072)+float2(1.1,7.4));
    float brush = min(16.0,f.width*thickness)*(1.04+0.48*wobble);
    int radius = int(clamp(floor(brush+0.5),1.0,16.0));
    float4 gx = float4(0,0,0,0), gy = gx;
    float crease = 0.0;
    float3 mist = float3(0,0,0);
    float mass = 0.0;
    float depth = center.normalDepth.w;
    FIXED for (int j = -1; j <= 1; ++j) {
        FIXED for (int i = -1; i <= 1; ++i) {
            int2 pos = int2(xy)+int2(i,j)*radius;
            Ground tap = ground[pixelIndex(pos,size)];
            // Only fully opaque particles own depth and need a softened outline.
            if (particle || tap.rgbIndex.w < -1.0) {
                float weight = float((2-abs(i))*(2-abs(j)))/16.0;
                mist += tap.rgbIndex.rgb*weight;
                mass += weight;
                tap = center;
            }
            if (tap.rgbIndex.w >= 0.0) {
                if (items[int(tap.rgbIndex.w)].dirtInkVelocity.y <= 0.0) tap = center;
            }
            float4 v = tap.normalDepth;
            v.w = clamp((v.w-depth)/max(depth,0.2),-0.35,0.35);
            int other = int(tap.rgbIndex.w);
            bool joined = false;
            if (!particle && inkGroup != 0u && other >= 0 && other != id && abs(v.w) < 0.035) {
                joined = (items[other].ids.w >> 8u) == inkGroup;
                if (joined) v.xyz = lerp(center.normalDepth.xyz,v.xyz,0.18);
            }
            gx += v*float(i*(2-abs(j)));
            gy += v*float(j*(2-abs(i)));
            if (!particle && !joined && other != id)
                crease = max(crease,0.72+0.28*smoothstep(0.006,0.055,abs(v.w)));
        }
    }
    float nEdge = sqrt(dot(gx.xyz,gx.xyz)+dot(gy.xyz,gy.xyz))*0.25;
    float zEdge = length(float2(gx.w,gy.w))*0.25;
    // Inside a pleat, pressure changes the sampling span, not the curvature.
    // Keep silhouettes intact without stamping black dashes on smooth folds.
    if (cloth && crease == 0.0) nEdge *= 0.56/float(radius);
    float detail = smoothstep(0.34,1.08,nEdge)*0.64/sqrt(float(radius));
    float edge = max(crease,max(detail,smoothstep(0.055,0.24,zEdge)));
    float coverage = edge*f.ink.a*saturate(f.width*thickness*1.45);
    float3 soot = lerp(f.ink.rgb,float3(20,12,10)/255.0,saturate(1.5*(f.warm.r-f.warm.b)));
    float3 rgb = lerp(center.rgbIndex.rgb,soot,coverage)*(1.0-mass)+mist;
    Wash inked;
    inked.pigment = packColor(rgb);
    inked.depth = depth;
    inked.vx = velocity.x;
    inked.vy = velocity.y;
    washOut[index] = inked;
}

#ifdef __METAL_VERSION__
kernel void finishPaint(uint2 xy [[thread_position_in_grid]], constant Frame &f [[buffer(0)]],
    device const Wash *wash [[buffer(4)]], device uint *resolved [[buffer(5)]]) {
#else
[numthreads(8,8,1)]
void finishPaint(uint3 groupPixel : SV_DispatchThreadID) {
    uint2 xy = groupPixel.xy;
    Frame f = parameters[0];
#endif
    uint2 size = f.header.yz;
    if (any(xy >= size)) return;
    uint index = xy.y*size.x+xy.x;
    Wash center = wash[index];
    float3 rgb = unpackColor(center.pigment);
    float2 velocity = clamp(float2(center.vx,center.vy),float2(-96,-96),float2(96,96));
    float smear = smoothstep(0.8,12.0,length(velocity));
    float focus = f.cool.w;
    float coc = min(f.lens.x,30.0)*saturate(abs(1.0-focus/max(center.depth,0.02)));
    float2 p = float2(xy);
    float tooth = hash2(p+float2(0.16,0.87));
    float blot = grain(p*float2(0.042,0.126)+tooth*0.15);
    float2 axis = float2(cos(blot*3.1),sin(blot*3.1));
    float3 accumulated = rgb;
    float weights = 1.0;
    if (coc > 0.4 || smear > 0.01 || f.gouache > 0.0) {
        FIXED for (int k = 1; k <= 12; ++k) {
            float t = float(k)/12.0;
            axis = float2(-0.73737*axis.x-0.67549*axis.y,0.67549*axis.x-0.73737*axis.y);
            float2 dab = axis*sqrt(t)*(coc+f.gouache*1.65)*float2(1.0,0.78);
            float2 sampleAt = p+dab-velocity*(t*smear*0.81);
            Wash tap = wash[pixelIndex(int2(floor(sampleAt+0.5)),size)];
            float3 color = unpackColor(tap.pigment);
            float distanceGate = saturate(1.0-abs(tap.depth-center.depth)/max(0.04,center.depth*0.16));
            float pigmentGate = 1.0-smoothstep(0.08,0.36,length(rgb-color));
            float diffusion = saturate(coc*0.45+smear);
            float weight = lerp(0.58*f.gouache*pigmentGate*distanceGate,
                                0.38+0.62*distanceGate,diffusion);
            accumulated += color*weight;
            weights += weight;
        }
    }
    rgb = accumulated/weights;
    float paint = saturate(f.gouache*3.0);
    float paper = (tooth-0.5)*lerp(0.071,0.028,paint)+(blot-0.5)*0.057
                + (grain(p*lerp(0.36,0.085,paint))-0.5)*0.029;
    rgb += paper*min(f.paper,2.0)*(0.45+0.55*saturate(dot(rgb,float3(0.4,0.9,0.3))));
    resolved[index] = packColor(rgb);
}

#ifndef __METAL_VERSION__
// One word per four luma samples or two chroma pairs. Both planes stay on
// the GPU, including the last partial word at widths such as 3870.
[numthreads(8,8,1)]
void video(uint3 tid : SV_DispatchThreadID) {
    uint2 size = parameters[0].header.yz;
    uint pitch = parameters[0].sizes.w/4u;
    uint col = tid.x*4u, y = tid.y;
    if (col >= size.x || y >= size.y+size.y/2u) return;
    float3 weights = float3(0.2126,0.7152,0.0722);
    uint word = 0;
    if (y < size.y) {
        [unroll] for (uint j = 0; j < 4; ++j) {
            if (col+j >= size.x) continue;
            float luma = dot(unpackColor(rgba[y*size.x+col+j]),weights);
            word |= uint(floor(16.5+219.0*luma)) << (j*8u);
        }
    } else {
        [unroll] for (uint j = 0; j < 2; ++j) {
            uint x = col+j*2u;
            if (x+1u >= size.x) continue;
            uint idx = (y-size.y)*2u*size.x+x;
            float3 avg = (unpackColor(rgba[idx])+unpackColor(rgba[idx+1u])+
                          unpackColor(rgba[idx+size.x])+unpackColor(rgba[idx+size.x+1u]))*0.25;
            float luma = dot(weights,avg);
            uint cb = uint(clamp(floor(128.5+224.0*(avg.b-luma)/1.8556),16.0,240.0));
            uint cr = uint(clamp(floor(128.5+224.0*(avg.r-luma)/1.5748),16.0,240.0));
            word |= (cb|(cr<<8u)) << (j*16u);
        }
    }
    nv12[y*pitch+tid.x] = word;
}
#else
kernel void toVideo(uint2 xy [[thread_position_in_grid]], constant Frame &f [[buffer(0)]],
    device const uint *rgba [[buffer(5)]], texture2d<float, access::write> bgra [[texture(0)]]) {
    uint2 size = f.header.yz;
    if (all(xy < size)) bgra.write(float4(unpackColor(rgba[xy.y*size.x+xy.x]),1.0),xy);
}
#endif
