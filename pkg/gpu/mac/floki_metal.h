// Scalar ABI and scene preparation shared by the Windows and macOS drivers.
// Matrices are row-major. The GPU alone traces, shades and resolves pixels.
#pragma once
#include <math.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    uint32_t version, width, height, frame, ns_low, ns_high, seed_low, seed_high;
} FramePacket;

typedef struct {
    uint32_t mesh_id, material_id, object_id, flags;
    float tx, ty, tz, scale;
} InstanceRecord;

typedef struct {
    float view_proj[16], ink[4], warm[3], lamp_power, cool[3], focus_m;
    float lamp[3], lamp_radius, line_width, paper_contrast;
    uint32_t cel_bands;
    float gouache, aperture, pan_x, pan_y, shadow, eye[3], eye_valid;
} SceneParams;

typedef struct {
    float size[3], rounding, q[4], rgb[3], wear, grime, ink, velocity[2];
    float normal[3], stain, alpha, softness, taper, fold;
} Surface;

typedef struct {
    float pos[3], radius, rgb[3], intensity;
    uint32_t casts_shadow;
    float softness, falloff, ambient;
} GpuLightRecord;

enum { MAX_LIGHTS = 8, MAX_OBJECTS = 32768, MAX_DIMENSION = 8192 };
enum { INVALID = -1, UNAVAILABLE = -2, OVER_BUDGET = -3, DEVICE_ERROR = -4,
       NO_FRAME = -5, BUFFER_SMALL = -6, CODEC_ERROR = -7, BUSY = -8 };

typedef struct {
    FramePacket packet;
    SceneParams scene;
    float inverse[16];
    uint32_t count, light_count, node_count, pitch;
    GpuLightRecord lights[MAX_LIGHTS];
} Globals;

typedef struct { InstanceRecord record; Surface paint; } Object;
typedef struct { float lo[3], escape, hi[3], object; } Node;
typedef struct { float center[3], radius[3]; uint32_t id; } Bounds;

static_assert(sizeof(FramePacket) == 32 && offsetof(FramePacket, ns_low) == 16);
static_assert(sizeof(InstanceRecord) == 32 && offsetof(InstanceRecord, tx) == 16);
static_assert(sizeof(SceneParams) == 176 && offsetof(SceneParams, cel_bands) == 136);
static_assert(sizeof(Surface) == 96 && offsetof(Surface, alpha) == 80);
static_assert(sizeof(GpuLightRecord) == 48 && offsetof(GpuLightRecord, casts_shadow) == 32);
static_assert(sizeof(Globals) == 672 && offsetof(Globals, lights) == 288);
static_assert(sizeof(Node) == 32 && sizeof(Object) == 128);
// Both embedded shader targets read the tint and alpha directly from Item.
static_assert(offsetof(Object, paint.rgb) == 64 && offsetof(Object, paint.alpha) == 112);

uint64_t floki_gpu_create(uint32_t, uint32_t, uint32_t);
int32_t floki_gpu_submit(uint64_t, const FramePacket *, const InstanceRecord *, size_t);
int32_t floki_gpu_submit_scene(uint64_t, const FramePacket *, const InstanceRecord *, size_t,
                               const SceneParams *, const Surface *, size_t);
int32_t floki_gpu_submit_lit(uint64_t, const FramePacket *, const InstanceRecord *, size_t,
                             const SceneParams *, const Surface *, size_t, const GpuLightRecord *, size_t);
int32_t floki_gpu_finish(uint64_t);
int32_t floki_gpu_readback_rgba(uint64_t, uint8_t *, size_t);
uint64_t floki_gpu_vram_usage_bytes(uint64_t);
uint64_t floki_gpu_vram_budget_bytes(uint64_t);
uint64_t floki_gpu_dedicated_bytes(uint64_t);
int32_t floki_gpu_adapter_name(uint64_t, uint8_t *, size_t);
int32_t floki_gpu_nvenc_open(uint64_t, uint32_t, uint32_t, uint32_t);
uint32_t floki_gpu_encoder_engines(uint64_t, uint32_t);
int32_t floki_gpu_nvenc_encode(uint64_t, uint32_t, uint32_t, uint8_t *, size_t);
int32_t floki_gpu_encode_pair(uint64_t, uint32_t, uint8_t *, size_t, uint8_t *, size_t, uint32_t *, size_t);
int32_t floki_gpu_nvenc_close(uint64_t, uint32_t);
void floki_gpu_destroy(uint64_t);

#ifdef FLOKI_GPU_IMPLEMENTATION
static bool admits(uint64_t limit, uint64_t current, uint64_t extra) {
    const uint64_t reserve = 128ull << 20;
    return current <= limit && reserve <= limit - current && extra <= limit - current - reserve;
}

static bool invert_camera(const float *m, float *out) {
    double a[4][8] = {0};
    for (int i = 0; i < 4; ++i) {
        for (int j = 0; j < 4; ++j) a[i][j] = m[4*i+j];
        a[i][i+4] = 1;
    }
    for (int k = 0; k < 4; ++k) {
        int pivot = k;
        for (int i = k+1; i < 4; ++i)
            if (fabs(a[i][k]) > fabs(a[pivot][k])) pivot = i;
        if (fabs(a[pivot][k]) < 1e-10) return false;
        for (int j = 0; j < 8; ++j) {
            double tmp = a[k][j];
            a[k][j] = a[pivot][j];
            a[pivot][j] = tmp;
        }
        double d = a[k][k];
        for (int j = 0; j < 8; ++j) a[k][j] /= d;
        for (int i = 0; i < 4; ++i) {
            if (i == k) continue;
            double factor = a[i][k];
            for (int j = 0; j < 8; ++j) a[i][j] -= factor * a[k][j];
        }
    }
    for (int i = 0; i < 16; ++i) {
        out[i] = (float)a[i/4][4+i%4];
        if (!isfinite(out[i])) return false;
    }
    return true;
}

static SceneParams default_scene(uint32_t w, uint32_t h) {
    // Eye (0,1.3,4), 60 degree vertical field of view, near/far 0.1/100.
    return (SceneParams){
        .view_proj = {1.7320508f*h/w,0,0,0, 0,1.7320508f,0,-2.251666f,
                      0,0,-1.001001f,3.903904f, 0,0,-1,4},
        .ink = {0.00699541f,0.00367651f,0.00303527f,1}, .warm = {0.904661f,0.423268f,0.084376f}, .lamp_power = 1.8f,
        .cool = {0.32f,0.51f,0.75f}, .focus_m = 4, .lamp = {-1.2f,2.4f,0.8f}, .lamp_radius = 3,
        .line_width = 1.2f, .paper_contrast = 0.6f, .cel_bands = 3, .gouache = 0.55f, .shadow = 0.8f,
    };
}

static Surface default_surface(uint32_t kind) {
    Surface s = {.size = {1,1,1}, .q = {0,0,0,1}, .rgb = {0.58f,0.37f,0.24f}, .ink = 1, .alpha = 1};
    if (kind == 7 || kind == 9) s.size[1] = 0.01f;
    if (kind == 6) s.size[2] = 0.02f;
    if (kind == 3 || kind == 4 || kind == 10) s.size[0] = s.size[2] = 0.25f;
    return s;
}

// Read scalar object representations without aliasing a struct as a float array.
static bool finite_words(const void *src, size_t bytes) {
    for (size_t i = 0; i < bytes; i += sizeof(float)) {
        float v;
        memcpy(&v, (const uint8_t *)src + i, sizeof(v));
        if (!isfinite(v) || fabsf(v) > 1e7f) return false;
    }
    return true;
}

static bool unit(float x) { return x >= 0 && x <= 1; }

static bool prepare_globals(Globals *g, const FramePacket *packet, const SceneParams *scene,
                            size_t count, const GpuLightRecord *lights, size_t nl) {
    if (!packet || packet->version != 1 || packet->ns_high > INT32_MAX || count > MAX_OBJECTS ||
        nl > MAX_LIGHTS || (nl && !lights)) return false;
    *g = (Globals){.packet = *packet, .count = (uint32_t)count, .light_count = nl ? (uint32_t)nl : 1,
                   .node_count = count ? (uint32_t)(2*count-1) : 0, .pitch = (packet->width+255u)&~255u};
    SceneParams *s = &g->scene;
    *s = scene ? *scene : default_scene(packet->width, packet->height);
    if (!finite_words(s, sizeof(*s)) || s->cel_bands < 2 || s->cel_bands > 65536 ||
        !unit(s->shadow) || !unit(s->gouache) || !unit(s->ink[3]) || s->focus_m <= 0 ||
        s->line_width <= 0 || s->aperture < 0 || s->paper_contrast < 0 ||
        !invert_camera(s->view_proj, g->inverse)) return false;
    if (s->eye_valid == 0) {
        float w = g->inverse[14];
        if (fabsf(w) < 1e-8f) w = 1;
        for (int k = 0; k < 3; ++k) s->eye[k] = g->inverse[4*k+2] / w;
    }
    if (nl) memcpy(g->lights, lights, nl*sizeof(*lights));
    else {
        GpuLightRecord *l = g->lights;
        memcpy(l->pos, s->lamp, sizeof(l->pos));
        memcpy(l->rgb, s->warm, sizeof(l->rgb));
        l->radius = s->lamp_radius;
        l->intensity = s->lamp_power;
        l->casts_shadow = 1;
        l->softness = 0.06f;
        l->falloff = 2;
    }
    for (unsigned i = 0; i < g->light_count; ++i) {
        const GpuLightRecord *l = &g->lights[i];
        if (!finite_words(l, sizeof(*l)) || l->radius <= 0 || l->intensity < 0 ||
            l->casts_shadow > 1 || l->softness < 0 || l->falloff < 0 || l->ambient < 0) return false;
    }
    return true;
}

static bool object_bounds(Bounds *box, Object *o, uint32_t id) {
    const InstanceRecord *r = &o->record;
    Surface *s = &o->paint;
    if (r->mesh_id > 10 || !finite_words((const uint8_t *)r + offsetof(InstanceRecord,tx),16) ||
        r->scale <= 0 || !finite_words(s, sizeof(*s)) ||
        s->rounding < 0 || s->ink < 0 || !unit(s->alpha) || !unit(s->wear) || !unit(s->grime) || !unit(s->stain))
        return false;
    float *q = s->q;
    float len = sqrtf(q[0]*q[0] + q[1]*q[1] + q[2]*q[2] + q[3]*q[3]);
    if (len < 1e-7f) return false;
    for (int k = 0; k < 4; ++k) q[k] /= len;
    float x = q[0], y = q[1], z = q[2], w = q[3];
    float rot[3][3] = {
        {1-2*(y*y+z*z), 2*(x*y-z*w), 2*(x*z+y*w)},
        {2*(x*y+z*w), 1-2*(x*x+z*z), 2*(y*z-x*w)},
        {2*(x*z-y*w), 2*(y*z+x*w), 1-2*(x*x+y*y)}
    };
    *box = (Bounds){.center = {r->tx,r->ty,r->tz}, .id = id};
    for (int k = 0; k < 3; ++k) {
        float extent = s->size[k]*r->scale;
        if (extent < 1e-6f || extent > 1e7f) return false;
        for (int j = 0; j < 3; ++j) box->radius[j] += fabsf(rot[j][k])*extent*0.5f;
    }
    return true;
}

static int order_bounds(const Bounds *a, const Bounds *b, int axis) {
    if (a->center[axis] != b->center[axis]) return a->center[axis] < b->center[axis] ? -1 : 1;
    return (int)a->id - (int)b->id;
}

static int by_x(const void *a, const void *b) { return order_bounds(a,b,0); }
static int by_y(const void *a, const void *b) { return order_bounds(a,b,1); }
static int by_z(const void *a, const void *b) { return order_bounds(a,b,2); }

// Preorder escape indices let a shader reject a subtree without a per-ray stack.
static uint32_t build_nodes(Node *nodes, Bounds *boxes, uint32_t n, uint32_t start) {
    Node *node = &nodes[start];
    int axis = 0;
    for (int k = 0; k < 3; ++k) {
        float lo = INFINITY, hi = -INFINITY;
        for (uint32_t i = 0; i < n; ++i) {
            lo = fminf(lo, boxes[i].center[k] - boxes[i].radius[k]);
            hi = fmaxf(hi, boxes[i].center[k] + boxes[i].radius[k]);
        }
        node->lo[k] = lo - 0.0001f;
        node->hi[k] = hi + 0.0001f;
        if (hi-lo > node->hi[axis]-node->lo[axis]) axis = k;
    }
    uint32_t end = start+1;
    node->object = n == 1 ? (float)boxes[0].id : -1;
    if (n > 1) {
        qsort(boxes, n, sizeof(*boxes), axis == 0 ? by_x : axis == 1 ? by_y : by_z);
        end = build_nodes(nodes, boxes, n/2, end);
        end = build_nodes(nodes, boxes+n/2, n-n/2, end);
    }
    node->escape = (float)end;
    return end;
}

static bool prepare_geometry(Object *objects, Node *nodes, const InstanceRecord *records,
                             const Surface *surfaces, uint32_t n, Bounds *scratch) {
    for (uint32_t i = 0; i < n; ++i) {
        objects[i].record = records[i];
        objects[i].paint = surfaces ? surfaces[i] : default_surface(records[i].mesh_id);
        if (!object_bounds(scratch+i, objects+i, i)) return false;
    }
    if (n) build_nodes(nodes, scratch, n, 0);
    return true;
}

// The C service is shareable. Tokens never expose raw addresses. A caller
// racing close either finishes first or receives INVALID, including on reuse.
#ifdef _WIN32
static SRWLOCK registry_lock = SRWLOCK_INIT;
static void enter_driver(void) { AcquireSRWLockExclusive(&registry_lock); }
static void leave_driver(void) { ReleaseSRWLockExclusive(&registry_lock); }
#else
#include <pthread.h>
static pthread_mutex_t registry_lock = PTHREAD_MUTEX_INITIALIZER;
static void enter_driver(void) { pthread_mutex_lock(&registry_lock); }
static void leave_driver(void) { pthread_mutex_unlock(&registry_lock); }
#endif

typedef struct Native Native;
typedef struct Host {
    struct Host *next;
    uint64_t token, dedicated;
    uint32_t width, height, backend, capacity;
    Native *device;
    bool has_frame;
    char name[256];
    Bounds *bounds;
    Object *objects;
    Node *nodes;
} Host;

typedef struct {
    const FramePacket *packet;
    const InstanceRecord *instances;
    size_t count;
    const SceneParams *scene;
    const Surface *surfaces;
    const GpuLightRecord *lights;
    size_t light_count;
} Submission;

typedef struct { uint64_t limit, usage; } Memory;
typedef struct { uint8_t *bytes; size_t capacity; uint32_t written; } Output;
static bool native_open(Host *);
static void native_close(Host *);
static Memory native_memory(Host *);
static int native_submit(Host *, const Submission *, const Globals *);
static int native_finish(Host *);
static int native_read(Host *, uint8_t *, size_t);
static int encoder_open(Host *, uint32_t, uint32_t, uint32_t);
static int encoder_close(Host *, uint32_t);
static int encode(Host *, uint32_t, bool, Output [2]);

static Host *sessions;
static uint64_t last_token;

static Host *lookup(uint64_t token) {
    for (Host *h = sessions; h; h = h->next)
        if (h->token == token) return h;
    return NULL;
}

uint64_t floki_gpu_create(uint32_t backend, uint32_t w, uint32_t h) {
    if (!w || !h || w > MAX_DIMENSION || h > MAX_DIMENSION) return 0;
    Host *host = calloc(1,sizeof(Host));
    if (!host) return 0;
    host->width = w;
    host->height = h;
    host->backend = backend;
    enter_driver();
    uint64_t token = 0;
    if (native_open(host)) {
        token = host->token = ++last_token;
        host->next = sessions;
        sessions = host;
    } else {
        native_close(host);
        free(host);
    }
    leave_driver();
    return token;
}

void floki_gpu_destroy(uint64_t token) {
    enter_driver();
    Host **p = &sessions;
    while (*p && (*p)->token != token) p = &(*p)->next;
    if (*p) {
        Host *h = *p;
        *p = h->next;
        native_close(h);
        free(h->bounds);
        free(h->objects);
        free(h->nodes);
        free(h);
    }
    leave_driver();
}

static bool reserve_scene(Host *h, uint32_t count) {
    if (count <= h->capacity) return true;
    uint32_t cap = 16;
    while (cap < count) cap *= 2;
    Bounds *bounds = malloc(cap*sizeof(Bounds));
    Object *objects = malloc(cap*sizeof(Object));
    Node *nodes = malloc(2*cap*sizeof(Node));
    if (!bounds || !objects || !nodes) {
        free(bounds);
        free(objects);
        free(nodes);
        return false;
    }
    free(h->bounds);
    free(h->objects);
    free(h->nodes);
    h->bounds = bounds;
    h->objects = objects;
    h->nodes = nodes;
    h->capacity = cap;
    return true;
}

static int render(Host *h, const Submission *s) {
    Globals globals;
    if (!h || !s->packet || s->packet->width != h->width || s->packet->height != h->height ||
        (s->count && !s->instances) || !prepare_globals(&globals, s->packet, s->scene, s->count,
                                                        s->lights, s->light_count)) return INVALID;
    if (h->backend != 2) {
        Memory m = native_memory(h);
        if (!admits(m.limit, m.usage, 0) || !reserve_scene(h, globals.count)) return OVER_BUDGET;
        if (!prepare_geometry(h->objects, h->nodes, s->instances, s->surfaces,
                              globals.count, h->bounds)) return INVALID;
    }
    h->has_frame = false;
    int rc = native_submit(h, s, &globals);
    h->has_frame = rc == 0;
    return rc;
}

static int32_t submit(uint64_t token, Submission s) {
    enter_driver();
    int rc = render(lookup(token), &s);
    leave_driver();
    return rc;
}

int32_t floki_gpu_submit(uint64_t token, const FramePacket *p, const InstanceRecord *i, size_t n) {
    return submit(token, (Submission){.packet=p, .instances=i, .count=n});
}

int32_t floki_gpu_submit_scene(uint64_t token, const FramePacket *p, const InstanceRecord *i, size_t n,
                               const SceneParams *s, const Surface *a, size_t na) {
    return floki_gpu_submit_lit(token,p,i,n,s,a,na,NULL,0);
}

int32_t floki_gpu_submit_lit(uint64_t token, const FramePacket *p, const InstanceRecord *i, size_t n,
                             const SceneParams *s, const Surface *a, size_t na,
                             const GpuLightRecord *l, size_t nl) {
    if (!s || n != na || (n && !a)) return INVALID;
    return submit(token, (Submission){p,i,n,s,a,l,nl});
}

int32_t floki_gpu_finish(uint64_t token) {
    enter_driver();
    Host *h = lookup(token);
    int rc = h ? native_finish(h) : INVALID;
    leave_driver();
    return rc;
}

int32_t floki_gpu_readback_rgba(uint64_t token, uint8_t *bytes, size_t size) {
    enter_driver();
    Host *h = lookup(token);
    int rc = !h || !bytes ? INVALID : !h->has_frame ? NO_FRAME :
             size < (size_t)h->width*h->height*4 ? BUFFER_SMALL : native_read(h, bytes, size);
    leave_driver();
    return rc;
}

static Memory memory_of(uint64_t token) {
    enter_driver();
    Host *h = lookup(token);
    Memory m = h ? native_memory(h) : (Memory){0};
    leave_driver();
    return m;
}

uint64_t floki_gpu_vram_usage_bytes(uint64_t token) { return memory_of(token).usage; }
uint64_t floki_gpu_vram_budget_bytes(uint64_t token) { return memory_of(token).limit; }

uint64_t floki_gpu_dedicated_bytes(uint64_t token) {
    enter_driver();
    Host *h = lookup(token);
    uint64_t size = h ? h->dedicated : 0;
    leave_driver();
    return size;
}

int32_t floki_gpu_adapter_name(uint64_t token, uint8_t *dst, size_t capacity) {
    enter_driver();
    Host *h = lookup(token);
    int rc = INVALID;
    if (h && dst) {
        size_t n = strlen(h->name);
        rc = n > capacity ? BUFFER_SMALL : (int)n;
        if (rc > 0) memcpy(dst,h->name,n);
    }
    leave_driver();
    return rc;
}

int32_t floki_gpu_nvenc_open(uint64_t token, uint32_t slot, uint32_t codec, uint32_t fps) {
    if (slot > 1 || codec > 1 || !fps || fps > 240) return INVALID;
    enter_driver();
    Host *h = lookup(token);
    int rc = !h || ((h->width|h->height)&1) ? INVALID :
             h->backend == 2 ? UNAVAILABLE : encoder_open(h,slot,codec,fps);
    leave_driver();
    return rc;
}

int32_t floki_gpu_nvenc_close(uint64_t token, uint32_t slot) {
    if (slot > 1) return INVALID;
    enter_driver();
    Host *h = lookup(token);
    int rc = !h ? INVALID : h->backend == 2 ? UNAVAILABLE : encoder_close(h,slot);
    leave_driver();
    return rc;
}

static int encode_outputs(uint64_t token, uint32_t mask, bool key, Output outputs[2]) {
    enter_driver();
    Host *h = lookup(token);
    int rc = !h ? INVALID : h->backend == 2 ? UNAVAILABLE : !h->has_frame ? NO_FRAME :
             encode(h, mask, key, outputs);
    leave_driver();
    return rc;
}

int32_t floki_gpu_nvenc_encode(uint64_t token, uint32_t slot, uint32_t key, uint8_t *dst, size_t n) {
    if (slot > 1 || !dst || !n) return INVALID;
    Output out[2] = {0};
    out[slot] = (Output){dst,n,0};
    int rc = encode_outputs(token,1u << slot,key != 0,out);
    return rc ? rc : (int32_t)out[slot].written;
}

int32_t floki_gpu_encode_pair(uint64_t token, uint32_t key, uint8_t *a, size_t na, uint8_t *b, size_t nb,
                              uint32_t *sizes, size_t count) {
    if (!a || !b || !na || !nb || !sizes || count < 2) return INVALID;
    Output out[2] = {{a,na,0},{b,nb,0}};
    int rc = encode_outputs(token,3,key != 0,out);
    sizes[0] = out[0].written;
    sizes[1] = out[1].written;
    return rc;
}
#endif
