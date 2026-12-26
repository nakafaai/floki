/*
 * This copyright notice applies to this header file only:
 *
 * Copyright (c) 2010-2024 NVIDIA Corporation
 *
 * Permission is hereby granted, free of charge, to any person
 * obtaining a copy of this software and associated documentation
 * files (the "Software"), to deal in the Software without
 * restriction, including without limitation the rights to use,
 * copy, modify, merge, publish, distribute, sublicense, and/or sell
 * copies of the software, and to permit persons to whom the
 * software is furnished to do so, subject to the following
 * conditions:
 *
 * The above copyright notice and this permission notice shall be
 * included in all copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND,
 * EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES
 * OF MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND
 * NONINFRINGEMENT. IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT
 * HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY,
 * WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING
 * FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR
 * OTHER DEALINGS IN THE SOFTWARE.
 */
#pragma once

// NVENC 12.2 x64 ABI subset. Unused SDK structures retain their actual byte
// spans. Offsets and sizes below are checked against the Windows SDK layout.
#include <stddef.h>
#include <stdint.h>
#include <windows.h>
#include <d3d12.h>

#define NV_API (12u | (2u<<24))
#define NV_VER(n) (NV_API | ((n)<<16) | (7u<<28))
#define NV_EXT(n) (NV_VER(n) | (1u<<31))
enum { NV12_IMAGE = 1, NV_U8 = 0x40000000, NV_STREAM = 2, NV_HIGH_QUALITY = 1,
       NV_FORCE_IDR = 2, NV_OUTPUT_HEADERS = 4, NV_EOS = 8, NV_ENGINE_COUNT = 49 };

static const GUID nv_codec[2] = {
    {0x6bc82762,0x4e63,0x4ca4,{0xaa,0x85,0x1e,0x50,0xf3,0x21,0xf6,0xbf}},
    {0x790cdc88,0x4522,0x4d7b,{0x94,0x25,0xbd,0xa9,0x97,0x5f,0x76,0x03}}
};
static const GUID nv_profile[2] = {
    {0xe7cbc309,0x4f7a,0x4b89,{0xaf,0x2a,0xd5,0x37,0xc9,0x2b,0xe3,0x10}},
    {0xb514c39a,0xb55b,0x40fa,{0x87,0x8f,0xf1,0x25,0x3b,0x4d,0xfd,0xec}}
};
static const GUID nv_p4 = {0x90a7b826,0xdf06,0x4862,{0xb9,0xd2,0xcd,0x6d,0x73,0xa0,0x86,0x81}};

typedef struct {
    uint32_t version, deviceType;
    void *device, *reserved;
    uint32_t apiVersion;
    uint8_t tail[1524];
} NvOpen;

typedef struct {
    uint32_t version, mode, qpP, qpB, qpI, avgRate, maxRate, vbvSize, vbvDelay, flags;
    uint8_t quantizers[50];
    uint16_t lookahead;
    uint32_t offsets, qpMapMode, multiPass, tail[6];
} NvRate;

typedef struct {
    uint32_t overscanPresent, overscan, signalPresent, format, fullRange, colourPresent;
    uint32_t primaries, transfer, matrix;
} NvVui;

typedef struct {
    uint32_t version;
    GUID profile;
    uint32_t gopLength;
    int32_t frameIntervalP;
    uint32_t mono, fieldMode, mvPrecision;
    NvRate rate;
    union {
        struct { uint32_t flags, level, idrPeriod, options[15]; NvVui vui; } h264;
        struct { uint32_t options[4], flags, idrPeriod, controls[10]; NvVui vui; } hevc;
        uint64_t codecConfig[224];
    } codec;
    uint32_t reserved[278];
    void *reserved2[64];
} NvConfig;

typedef struct {
    uint32_t version, reserved;
    NvConfig config;
    uint8_t tail[1536];
} NvPreset;

typedef struct {
    uint32_t version;
    GUID codec, preset;
    uint32_t width, height, darWidth, darHeight, fps, denominator, async, ptd;
    uint32_t flags, privateSize, reserved;
    void *privateData;
    NvConfig *config;
    uint32_t maxWidth, maxHeight, hints[8], tuning, format;
    uint8_t tail[1656];
} NvInit;

typedef struct {
    uint32_t version, width, height, pitch, flags, frame;
    uint64_t timestamp, duration;
    void *input, *output, *event;
    uint32_t format, structure, type;
    uint8_t tail[3284];
} NvPicture;

typedef struct {
    uint32_t version, flags;
    void *output, *offsets;
    uint32_t frame, status, slices, bytes;
    uint64_t timestamp, duration;
    void *data;
    uint8_t tail[1480];
} NvLock;

typedef struct {
    uint32_t version, subresource;
    void *input, *registered, *mapped;
    uint32_t format;
    uint8_t tail[1508];
} NvMap;

typedef struct {
    uint32_t version, reserved;
    ID3D12Fence *fence;
    uint64_t waitValue, signalValue;
    uint32_t flags, tail[7];
} NvFencePoint;

typedef struct {
    uint32_t version, reserved;
    void *buffer;
    NvFencePoint point;
    uint8_t tail[192];
} NvResource;

typedef struct {
    uint32_t version, type, width, height, pitch, subresource;
    void *resource, *registered;
    uint32_t format, usage;
    NvFencePoint *inputFence;
    uint8_t tail[1480];
} NvRegister;

typedef struct { uint32_t version, cap, reserved[62]; } NvCaps;
typedef struct {
    uint32_t version, reserved;
    void *enumerate[7];
    int (WINAPI *caps)(void *,GUID,NvCaps *,int *);
    void *presets[3];
    int (WINAPI *initialize)(void *,NvInit *);
    void *bufferOps[4];
    int (WINAPI *picture)(void *,NvPicture *);
    int (WINAPI *lock)(void *,NvLock *);
    int (WINAPI *unlock)(void *,void *);
    void *stats[6];
    int (WINAPI *map)(void *,NvMap *);
    int (WINAPI *unmap)(void *,void *);
    int (WINAPI *destroy)(void *);
    void *invalidate;
    int (WINAPI *open)(NvOpen *,void **);
    int (WINAPI *registerResource)(void *,NvRegister *);
    int (WINAPI *unregisterResource)(void *,void *);
    void *motionOps[5];
    const char *(WINAPI *error)(void *);
    void *cudaStreams;
    int (WINAPI *getPreset)(void *,GUID,GUID,int,NvPreset *);
    void *tail[278];
} NvApi;

typedef int (WINAPI *NvCreateApi)(NvApi *);
static_assert(sizeof(void *) == 8 && sizeof(NvOpen) == 1552 && offsetof(NvOpen, apiVersion) == 24);
static_assert(sizeof(NvInit) == 1800 && offsetof(NvInit, config) == 88 && offsetof(NvInit, tuning) == 136);
static_assert(sizeof(NvRate) == 128 && offsetof(NvRate, lookahead) == 90 && offsetof(NvRate, multiPass) == 100);
static_assert(sizeof(NvConfig) == 3584 && offsetof(NvConfig, codec) == 168 && sizeof(NvPreset) == 5128);
static_assert(offsetof(NvConfig, codec.h264.vui) == 240 && offsetof(NvConfig, codec.hevc.vui) == 232);
static_assert(sizeof(NvPicture) == 3360 && offsetof(NvPicture, input) == 40 && offsetof(NvPicture, output) == 48);
static_assert(sizeof(NvLock) == 1544 && offsetof(NvLock, bytes) == 36 && offsetof(NvLock, data) == 56);
static_assert(sizeof(NvMap) == 1544 && offsetof(NvMap, mapped) == 24);
static_assert(sizeof(NvResource) == 272 && sizeof(NvFencePoint) == 64 && sizeof(NvRegister) == 1536);
static_assert(offsetof(NvRegister, registered) == 32 && offsetof(NvRegister, inputFence) == 48);
static_assert(sizeof(NvApi) == 2552 && offsetof(NvApi, open) == 240 && offsetof(NvApi, getPreset) == 320);
static_assert(offsetof(NvApi, lock) == 144 && offsetof(NvApi, map) == 208);

typedef struct {
    HMODULE library;
    NvApi api;
    void *session;
    ID3D12Resource *texture, *bitstream;
    ID3D12Fence *complete;
    void *inputRegistration, *outputRegistration;
    NvResource input, output;
    uint32_t width, height, frame, engines;
    bool needsIdr, pending, broken;
} Encoder;

static int nv_error(Encoder *e, const char *action, int status) {
    const char *detail = e->api.error && e->session ? e->api.error(e->session) : NULL;
    fprintf(stderr,"floki_gpu NVENC %s failed (%d) %s\n", action, status, detail ? detail : "");
    return CODEC_ERROR;
}

static int nv_configure(Encoder *e, ID3D12Device *device, uint32_t codec, uint32_t fps) {
    e->library = LoadLibraryExW(L"nvEncodeAPI64.dll",NULL,LOAD_LIBRARY_SEARCH_SYSTEM32);
    if (!e->library) return UNAVAILABLE;
    NvCreateApi create = (NvCreateApi)GetProcAddress(e->library,"NvEncodeAPICreateInstance");
    e->api.version = NV_VER(2);
    NvApi *api = &e->api;
    if (!create || create(api) || !api->open || !api->initialize || !api->map || !api->unmap ||
        !api->registerResource || !api->unregisterResource || !api->picture || !api->lock ||
        !api->unlock || !api->destroy || !api->getPreset) return UNAVAILABLE;
    NvOpen open = {.version=NV_VER(1), .device=device, .apiVersion=NV_API};
    int status = api->open(&open,&e->session);
    if (status) return nv_error(e,"open",status);
    NvCaps caps = {.version=NV_VER(1), .cap=NV_ENGINE_COUNT};
    int count = 0;
    if (api->caps && !api->caps(e->session,nv_codec[codec],&caps,&count) && count > 0) e->engines = count;

    NvPreset preset = {.version=NV_EXT(5), .config.version=NV_EXT(9)};
    status = api->getPreset(e->session,nv_codec[codec],nv_p4,NV_HIGH_QUALITY,&preset);
    if (status) return nv_error(e,"preset",status);
    NvConfig *config = &preset.config;
    config->version = NV_EXT(9);
    config->profile = nv_profile[codec];
    config->gopLength = fps*2;
    config->frameIntervalP = 1;
    // Constant QP, no B frames or lookahead. Each submission yields one access unit.
    config->rate.mode = 0;
    config->rate.qpI = config->rate.qpP = config->rate.qpB = 18;
    config->rate.flags = 1u<<9;
    config->rate.lookahead = 0;
    config->rate.multiPass = 0;
    NvVui *vui;
    if (codec == 0) {
        config->codec.h264.flags |= 1u<<12;
        config->codec.h264.idrPeriod = config->gopLength;
        vui = &config->codec.h264.vui;
    } else {
        config->codec.hevc.flags |= 1u<<7;
        config->codec.hevc.idrPeriod = config->gopLength;
        vui = &config->codec.hevc.vui;
    }
    *vui = (NvVui){.signalPresent=1, .format=5, .colourPresent=1, .primaries=1, .transfer=1, .matrix=1};
    NvInit init = {.version=NV_EXT(7), .codec=nv_codec[codec], .preset=nv_p4, .ptd=1,
                   .width=e->width, .height=e->height, .darWidth=e->width, .darHeight=e->height,
                   .fps=fps, .denominator=1, .config=config, .maxWidth=e->width, .maxHeight=e->height,
                   .tuning=NV_HIGH_QUALITY, .format=NV12_IMAGE};
    status = api->initialize(e->session,&init);
    return status ? nv_error(e,"initialize",status) : 0;
}

static int nv_register(Encoder *e, uint32_t capacity) {
    NvRegister input = {.version=NV_VER(5), .width=e->width, .height=e->height,
                        .resource=e->texture, .format=NV12_IMAGE};
    int status = e->api.registerResource(e->session,&input);
    if (status) return nv_error(e,"register NV12",status);
    e->inputRegistration = input.registered;
    NvRegister output = {.version=NV_VER(5), .width=capacity, .height=1,
                         .resource=e->bitstream, .format=NV_U8, .usage=NV_STREAM};
    status = e->api.registerResource(e->session,&output);
    if (status) return nv_error(e,"register bitstream",status);
    e->outputRegistration = output.registered;
    return 0;
}

static int nv_unmap(Encoder *e) {
    int status = 0;
    if (e->output.buffer) status = e->api.unmap(e->session,e->output.buffer);
    if (e->input.buffer) status |= e->api.unmap(e->session,e->input.buffer);
    e->input.buffer = e->output.buffer = NULL;
    if (status) {
        e->broken = true;
        return nv_error(e,"unmap",status);
    }
    return 0;
}

static int nv_send(Encoder *e, ID3D12Fence *ready, uint64_t value, bool key) {
    NvMap input = {.version=NV_VER(4), .registered=e->inputRegistration};
    NvMap output = {.version=NV_VER(4), .registered=e->outputRegistration};
    int status = e->api.map(e->session,&input);
    if (status) return nv_error(e,"map input",status);
    e->input = (NvResource){.version=NV_VER(1), .buffer=input.mapped,
        .point={.version=NV_VER(1), .fence=ready, .waitValue=value, .flags=1}};
    status = e->api.map(e->session,&output);
    if (status) {
        nv_unmap(e);
        return nv_error(e,"map output",status);
    }
    e->output = (NvResource){.version=NV_VER(1), .buffer=output.mapped,
        .point={.version=NV_VER(1), .fence=e->complete, .signalValue=(uint64_t)e->frame+1, .flags=2}};
    NvPicture pic = {.version=NV_EXT(7), .width=e->width, .height=e->height,
                     .frame=e->frame, .timestamp=e->frame, .input=&e->input, .output=&e->output,
                     .format=NV12_IMAGE, .structure=1};
    if (!e->frame || key || e->needsIdr) pic.flags = NV_FORCE_IDR | NV_OUTPUT_HEADERS;
    status = e->api.picture(e->session,&pic);
    if (status) {
        e->broken = true;
        nv_unmap(e);
        return nv_error(e,"encode",status);
    }
    ++e->frame;
    e->pending = true;
    return 0;
}

static int nv_receive(Encoder *e, Output *output) {
    NvLock lock = {.version=NV_EXT(2), .output=&e->output};
    int rc = 0;
    // Only the video engine signals this fence. The queue's fence is never
    // advanced by the other encoder, even if it completes out of order.
    if (FAILED(ID3D12Fence_SetEventOnCompletion(e->complete,e->frame,NULL)) ||
        ID3D12Fence_GetCompletedValue(e->complete) == UINT64_MAX) {
        e->broken = true;
        e->pending = false;
        return DEVICE_ERROR;
    }
    int status = e->api.lock(e->session,&lock);
    if (status) {
        e->broken = true;
        rc = nv_error(e,"lock",status);
    } else {
        // hwEncodeStatus reports picture progress (2 on complete Ada frames).
        // The API return code, output fence and Annex B prefix validate the lock.
        const uint8_t *p = lock.data;
        if (!p || lock.bytes < 5 || p[0] || p[1] || (p[2] != 1 && (p[2] || p[3] != 1))) {
            fprintf(stderr,"floki_gpu NVENC frame %u status=%u bytes=%u\n",lock.frame,lock.status,lock.bytes);
            rc = CODEC_ERROR;
        }
        else if (lock.bytes > output->capacity) rc = BUFFER_SMALL;
        else {
            memcpy(output->bytes,lock.data,lock.bytes);
            output->written = lock.bytes;
        }
        status = e->api.unlock(e->session,&e->output);
        if (status) rc = nv_error(e,"unlock",status);
    }
    if (nv_unmap(e)) rc = CODEC_ERROR;
    e->needsIdr = rc != 0;
    e->pending = false;
    return rc;
}

static int nv_release(Encoder *e) {
    int rc = 0;
    if (e->session) {
        if (e->frame && !e->broken) {
            NvPicture end = {.version=NV_EXT(7), .flags=NV_EOS};
            if (e->api.picture(e->session,&end)) rc = CODEC_ERROR;
        }
        if (nv_unmap(e)) rc = CODEC_ERROR;
        if (e->inputRegistration && e->api.unregisterResource(e->session,e->inputRegistration)) rc = CODEC_ERROR;
        if (e->outputRegistration && e->api.unregisterResource(e->session,e->outputRegistration)) rc = CODEC_ERROR;
        if (e->api.destroy(e->session)) rc = CODEC_ERROR;
    }
    if (e->texture) ID3D12Resource_Release(e->texture);
    if (e->bitstream) ID3D12Resource_Release(e->bitstream);
    if (e->complete) ID3D12Fence_Release(e->complete);
    if (e->library) FreeLibrary(e->library);
    *e = (Encoder){0};
    return rc;
}
