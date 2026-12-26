// Apple Silicon Metal 3 compute, IOSurface-backed CVPixelBuffer and mandatory
// hardware VideoToolbox compression. All public entry points share the C ABI.
#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#import <VideoToolbox/VideoToolbox.h>
#import <CoreVideo/CoreVideo.h>
#import <CoreMedia/CoreMedia.h>
#define FLOKI_GPU_IMPLEMENTATION
#include "floki_metal.h"

static const char program[] = {
#embed "../win/floki_shaders.hlsl"
};

enum { PAINT, OUTLINE, FINISH, VIDEO, PIPELINES };

@interface FlokiMetal : NSObject {
@public
    id<MTLDevice> device;
    id<MTLCommandQueue> queue;
    id<MTLComputePipelineState> kernels[PIPELINES];
    CVMetalTextureCacheRef cache;
}
@end

@implementation FlokiMetal
- (void)dealloc {
    if (cache) CFRelease(cache);
}
@end

typedef struct {
    VTCompressionSessionRef session;
    CMSampleBufferRef sample;
    uint32_t codec, fps;
    int64_t frame;
    bool needsIdr;
} Video;

@interface FlokiFrame : NSObject {
@public
    FlokiMetal *metal;
    id<MTLHeap> heap;
    id<MTLBuffer> geometry, ground, wash, rgba, readback;
    id<MTLFence> fence;
    id<MTLCommandBuffer> pending;
    Globals globals;
    Video encoders[2];
}
@end
@implementation FlokiFrame
@end

// Weak sharing keeps one queue alive precisely while any handles use it.
static __weak FlokiMetal *sharedMetal;
struct Native { CFTypeRef storage; };

static FlokiFrame *frame_of(Host *h) {
    return (__bridge FlokiFrame *)h->device->storage;
}

static FlokiMetal *make_metal(void) {
    FlokiMetal *m = sharedMetal;
    if (m) return m;
    m = [FlokiMetal new];
    m->device = MTLCreateSystemDefaultDevice();
    if (![m->device supportsFamily:MTLGPUFamilyMetal3]) return nil;
    m->queue = [m->device newCommandQueue];
    if (!m->queue) return nil;
    NSString *source = [[NSString alloc] initWithBytes:program length:sizeof(program) encoding:NSUTF8StringEncoding];
    MTLCompileOptions *options = [MTLCompileOptions new];
    options.languageVersion = MTLLanguageVersion3_0;
    NSError *error = nil;
    id<MTLLibrary> library = [m->device newLibraryWithSource:source options:options error:&error];
    if (!library) {
        NSLog(@"floki_gpu Metal compilation failed %@",error);
        return nil;
    }
    NSArray<NSString *> *names = @[@"paint",@"outline",@"finishPaint",@"toVideo"];
    for (unsigned i = 0; i < PIPELINES; ++i) {
        id<MTLFunction> fn = [library newFunctionWithName:names[i]];
        if (!fn) return nil;
        m->kernels[i] = [m->device newComputePipelineStateWithFunction:fn error:&error];
        if (!m->kernels[i]) {
            NSLog(@"floki_gpu Metal pipeline failed %@",error);
            return nil;
        }
    }
    NSDictionary *attrs = @{(__bridge NSString *)kCVMetalTextureUsage: @(MTLTextureUsageShaderWrite)};
    if (CVMetalTextureCacheCreate(kCFAllocatorDefault,NULL,m->device,
                                 (__bridge CFDictionaryRef)attrs,&m->cache) != kCVReturnSuccess) return nil;
    sharedMetal = m;
    return m;
}

static Memory native_memory(Host *h) {
    id<MTLDevice> d = frame_of(h)->metal->device;
    return (Memory){d.recommendedMaxWorkingSetSize,d.currentAllocatedSize};
}

static bool allocate_targets(Host *h, FlokiFrame *s) {
    id<MTLDevice> d = s->metal->device;
    NSUInteger pixels = (NSUInteger)h->width*h->height;
    if (pixels*32 > d.maxBufferLength) return false;
    MTLResourceOptions flags = MTLResourceStorageModePrivate | MTLResourceHazardTrackingModeUntracked;
    MTLSizeAndAlign a = [d heapBufferSizeAndAlignWithLength:pixels*32 options:flags];
    MTLSizeAndAlign b = [d heapBufferSizeAndAlignWithLength:pixels*16 options:flags];
    NSUInteger offset = ((a.size+b.align-1)/b.align)*b.align;
    MTLHeapDescriptor *desc = [MTLHeapDescriptor new];
    desc.type = MTLHeapTypePlacement;
    desc.storageMode = MTLStorageModePrivate;
    desc.hazardTrackingMode = MTLHazardTrackingModeUntracked;
    desc.size = offset+b.size;
    Memory mem = native_memory(h);
    if (!admits(mem.limit,mem.usage,desc.size)) return false;
    s->heap = [d newHeapWithDescriptor:desc];
    s->ground = [s->heap newBufferWithLength:pixels*32 options:flags offset:0];
    s->wash = [s->heap newBufferWithLength:pixels*16 options:flags offset:offset];
    s->rgba = [s->heap newBufferWithLength:pixels*4 options:flags offset:0];
    s->fence = [d newFence];
    return s->ground && s->wash && s->rgba && s->fence;
}

static bool native_open(Host *h) {
    if (h->backend != 1) return false;
    @autoreleasepool {
        FlokiMetal *metal = make_metal();
        if (!metal) return false;
        h->device = calloc(1,sizeof(Native));
        if (!h->device) return false;
        FlokiFrame *s = [FlokiFrame new];
        h->device->storage = CFBridgingRetain(s);
        s->metal = metal;
        snprintf(h->name,sizeof(h->name),"%s",metal->device.name.UTF8String);
        // Apple Silicon reports unified memory and no dedicated VRAM.
        h->dedicated = 0;
        return allocate_targets(h,s);
    }
}

static int native_finish(Host *h) {
    @autoreleasepool {
        FlokiFrame *s = frame_of(h);
        if (!s->pending) return 0;
        [s->pending waitUntilCompleted];
        bool ok = s->pending.status == MTLCommandBufferStatusCompleted;
        if (!ok) {
            NSLog(@"floki_gpu Metal command failed %@",s->pending.error);
            h->has_frame = false;
        }
        s->pending = nil;
        return ok ? 0 : DEVICE_ERROR;
    }
}

static void native_close(Host *h) {
    if (!h->device) return;
    @autoreleasepool {
        native_finish(h);
        encoder_close(h,0);
        encoder_close(h,1);
        CFRelease(h->device->storage);
        free(h->device);
    }
}

static void dispatch_stage(FlokiFrame *s, id<MTLComputeCommandEncoder> encoder, unsigned stage) {
    [encoder setComputePipelineState:s->metal->kernels[stage]];
    [encoder setBytes:&s->globals length:sizeof(Globals) atIndex:0];
    MTLSize size = MTLSizeMake(s->globals.packet.width,s->globals.packet.height,1);
    [encoder dispatchThreads:size threadsPerThreadgroup:MTLSizeMake(8,8,1)];
    [encoder updateFence:s->fence];
    [encoder endEncoding];
}

static int native_submit(Host *h, const Submission *input, const Globals *globals) {
    (void)input;
    @autoreleasepool {
        if (native_finish(h)) return DEVICE_ERROR;
        FlokiFrame *s = frame_of(h);
        s->globals = *globals;
        NSUInteger cap = h->capacity ? h->capacity : 1;
        NSUInteger bytes = cap*(sizeof(Object)+2*sizeof(Node));
        if (s->geometry.length < bytes)
            s->geometry = [s->metal->device newBufferWithLength:bytes options:MTLResourceStorageModeShared];
        if (!s->geometry) return OVER_BUDGET;
        if (globals->count) {
            memcpy(s->geometry.contents,h->objects,globals->count*sizeof(Object));
            memcpy((uint8_t *)s->geometry.contents+cap*sizeof(Object),h->nodes,globals->node_count*sizeof(Node));
        }
        id<MTLCommandBuffer> cmd = [s->metal->queue commandBuffer];
        id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
        if (!enc) return DEVICE_ERROR;
        [enc setBuffer:s->geometry offset:0 atIndex:1];
        [enc setBuffer:s->geometry offset:cap*sizeof(Object) atIndex:2];
        [enc setBuffer:s->ground offset:0 atIndex:3];
        dispatch_stage(s,enc,PAINT);
        enc = [cmd computeCommandEncoder];
        if (!enc) return DEVICE_ERROR;
        [enc waitForFence:s->fence];
        [enc setBuffer:s->geometry offset:0 atIndex:1];
        [enc setBuffer:s->ground offset:0 atIndex:3];
        [enc setBuffer:s->wash offset:0 atIndex:4];
        dispatch_stage(s,enc,OUTLINE);
        enc = [cmd computeCommandEncoder];
        if (!enc) return DEVICE_ERROR;
        [enc waitForFence:s->fence];
        [enc setBuffer:s->wash offset:0 atIndex:4];
        [enc setBuffer:s->rgba offset:0 atIndex:5];
        dispatch_stage(s,enc,FINISH);
        s->pending = cmd;
        [cmd commit];
        return 0;
    }
}

static int native_read(Host *h, uint8_t *dst, size_t capacity) {
    (void)capacity;
    @autoreleasepool {
        if (native_finish(h)) return DEVICE_ERROR;
        FlokiFrame *s = frame_of(h);
        NSUInteger bytes = s->rgba.length;
        if (!s->readback)
            s->readback = [s->metal->device newBufferWithLength:bytes options:MTLResourceStorageModeShared];
        if (!s->readback) return OVER_BUDGET;
        id<MTLCommandBuffer> cmd = [s->metal->queue commandBuffer];
        id<MTLBlitCommandEncoder> enc = [cmd blitCommandEncoder];
        if (!enc) return DEVICE_ERROR;
        [enc copyFromBuffer:s->rgba sourceOffset:0 toBuffer:s->readback destinationOffset:0 size:bytes];
        [enc endEncoding];
        s->pending = cmd;
        [cmd commit];
        if (native_finish(h)) return DEVICE_ERROR;
        memcpy(dst,s->readback.contents,bytes);
        return 0;
    }
}

static void output_callback(void *context, void *source, OSStatus status,
                            VTEncodeInfoFlags flags, CMSampleBufferRef sample) {
    (void)source;
    @autoreleasepool {
        Video *v = context;
        if (!status && !(flags & kVTEncodeInfo_FrameDropped) && sample && CMSampleBufferDataIsReady(sample))
            v->sample = (CMSampleBufferRef)CFRetain(sample);
    }
}

static int encoder_close(Host *h, uint32_t slot) {
    @autoreleasepool {
        Video *v = &frame_of(h)->encoders[slot];
        OSStatus rc = noErr;
        if (v->session) {
            rc = VTCompressionSessionCompleteFrames(v->session,kCMTimeInvalid);
            VTCompressionSessionInvalidate(v->session);
            CFRelease(v->session);
        }
        if (v->sample) CFRelease(v->sample);
        *v = (Video){0};
        return rc ? CODEC_ERROR : 0;
    }
}

static int encoder_open(Host *h, uint32_t slot, uint32_t codec, uint32_t fps) {
    @autoreleasepool {
        Video *v = &frame_of(h)->encoders[slot];
        if (v->session) return BUSY;
        Memory mem = native_memory(h);
        if (!admits(mem.limit,mem.usage,(uint64_t)h->width*h->height*4)) return OVER_BUDGET;
        NSDictionary *spec = @{
            (__bridge NSString *)kVTVideoEncoderSpecification_RequireHardwareAcceleratedVideoEncoder: @YES
        };
        NSDictionary *attrs = @{
            (__bridge NSString *)kCVPixelBufferPixelFormatTypeKey: @(kCVPixelFormatType_32BGRA),
            (__bridge NSString *)kCVPixelBufferMetalCompatibilityKey: @YES,
            (__bridge NSString *)kCVPixelBufferIOSurfacePropertiesKey: @{}
        };
        CMVideoCodecType type = codec ? kCMVideoCodecType_HEVC : kCMVideoCodecType_H264;
        OSStatus st = VTCompressionSessionCreate(kCFAllocatorDefault,h->width,h->height,type,
            (__bridge CFDictionaryRef)spec,(__bridge CFDictionaryRef)attrs,NULL,output_callback,v,&v->session);
        if (st || !v->session) return UNAVAILABLE;
        v->fps = fps;
        v->codec = codec;
        CFStringRef profile = codec ? kVTProfileLevel_HEVC_Main_AutoLevel : kVTProfileLevel_H264_High_AutoLevel;
        NSDictionary *properties = @{
            (__bridge NSString *)kVTCompressionPropertyKey_ProfileLevel: (__bridge NSString *)profile,
            (__bridge NSString *)kVTCompressionPropertyKey_RealTime: @YES,
            (__bridge NSString *)kVTCompressionPropertyKey_AllowFrameReordering: @NO,
            (__bridge NSString *)kVTCompressionPropertyKey_ExpectedFrameRate: @(fps),
            (__bridge NSString *)kVTCompressionPropertyKey_MaxKeyFrameInterval: @(2*fps),
            (__bridge NSString *)kVTCompressionPropertyKey_Quality: @0.90,
            (__bridge NSString *)kVTCompressionPropertyKey_ColorPrimaries: (__bridge NSString *)kCVImageBufferColorPrimaries_ITU_R_709_2,
            (__bridge NSString *)kVTCompressionPropertyKey_TransferFunction: (__bridge NSString *)kCVImageBufferTransferFunction_ITU_R_709_2,
            (__bridge NSString *)kVTCompressionPropertyKey_YCbCrMatrix: (__bridge NSString *)kCVImageBufferYCbCrMatrix_ITU_R_709_2
        };
        st = VTSessionSetProperties(v->session,(__bridge CFDictionaryRef)properties);
        if (!st) st = VTCompressionSessionPrepareToEncodeFrames(v->session);
        CFTypeRef active = NULL;
        if (!st) st = VTSessionCopyProperty(v->session,kVTCompressionPropertyKey_UsingHardwareAcceleratedVideoEncoder,
                                            kCFAllocatorDefault,&active);
        bool hardware = !st && active && CFEqual(active,kCFBooleanTrue);
        if (active) CFRelease(active);
        if (!hardware) {
            encoder_close(h,slot);
            return UNAVAILABLE;
        }
        return 0;
    }
}

uint32_t floki_gpu_encoder_engines(uint64_t token, uint32_t slot) {
    // VideoToolbox verifies hardware use but does not publish an engine count.
    (void)token;
    (void)slot;
    return 0;
}

static OSStatus parameter_set(CMFormatDescriptionRef fmt, bool hevc, size_t index,
                              const uint8_t **data, size_t *length, size_t *count, int *prefix) {
    if (hevc) return CMVideoFormatDescriptionGetHEVCParameterSetAtIndex(fmt,index,data,length,count,prefix);
    return CMVideoFormatDescriptionGetH264ParameterSetAtIndex(fmt,index,data,length,count,prefix);
}

static bool start_nal(Output *out, size_t bytes) {
    size_t available = out->capacity-out->written;
    if (available < 4 || bytes > available-4 || (uint64_t)out->written+4+bytes > INT32_MAX) return false;
    const uint8_t prefix[] = {0,0,0,1};
    memcpy(out->bytes+out->written,prefix,sizeof(prefix));
    out->written += 4;
    return true;
}

static int annex_b(Video *v, Output *out) {
    CMFormatDescriptionRef fmt = CMSampleBufferGetFormatDescription(v->sample);
    CMBlockBufferRef block = CMSampleBufferGetDataBuffer(v->sample);
    if (!fmt || !block) return CODEC_ERROR;
    CFArrayRef attachments = CMSampleBufferGetSampleAttachmentsArray(v->sample,false);
    bool sync = true;
    if (attachments && CFArrayGetCount(attachments)) {
        CFDictionaryRef first = CFArrayGetValueAtIndex(attachments,0);
        sync = CFDictionaryGetValue(first,kCMSampleAttachmentKey_NotSync) != kCFBooleanTrue;
    }
    int prefix = 0;
    size_t length = 0, count = 0;
    const uint8_t *data = NULL;
    if (parameter_set(fmt,v->codec,0,&data,&length,&count,&prefix) || prefix < 1 || prefix > 4)
        return CODEC_ERROR;
    if (sync) {
        for (size_t i = 0; i < count; ++i) {
            if (parameter_set(fmt,v->codec,i,&data,&length,NULL,NULL) || !length) return CODEC_ERROR;
            if (!start_nal(out,length)) return BUFFER_SMALL;
            memcpy(out->bytes+out->written,data,length);
            out->written += (uint32_t)length;
        }
    }
    // AVCC/HVCC use big-endian lengths. The CMBlockBuffer may be discontiguous.
    size_t total = CMBlockBufferGetDataLength(block), pos = 0;
    if (!total) return CODEC_ERROR;
    while (pos < total) {
        uint8_t head[4];
        if (total-pos < (size_t)prefix || CMBlockBufferCopyDataBytes(block,pos,prefix,head)) return CODEC_ERROR;
        uint32_t bytes = 0;
        for (int j = 0; j < prefix; ++j) bytes = (bytes<<8)|head[j];
        pos += prefix;
        if (!bytes || bytes > total-pos) return CODEC_ERROR;
        if (!start_nal(out,bytes)) return BUFFER_SMALL;
        if (CMBlockBufferCopyDataBytes(block,pos,bytes,out->bytes+out->written)) return CODEC_ERROR;
        out->written += bytes;
        pos += bytes;
    }
    return 0;
}

static int video_surface(FlokiFrame *s, CVPixelBufferRef buffer) {
    CVMetalTextureRef image = NULL;
    CVReturn status = CVMetalTextureCacheCreateTextureFromImage(kCFAllocatorDefault,s->metal->cache,buffer,
        NULL,MTLPixelFormatBGRA8Unorm,s->globals.packet.width,s->globals.packet.height,0,&image);
    if (status || !image) return DEVICE_ERROR;
    id<MTLTexture> tex = CVMetalTextureGetTexture(image);
    id<MTLCommandBuffer> cmd = [s->metal->queue commandBuffer];
    id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
    if (!tex || !enc) {
        CFRelease(image);
        return DEVICE_ERROR;
    }
    [enc setBuffer:s->rgba offset:0 atIndex:5];
    [enc setTexture:tex atIndex:0];
    dispatch_stage(s,enc,VIDEO);
    [cmd commit];
    [cmd waitUntilCompleted];
    CFRelease(image);
    return cmd.status == MTLCommandBufferStatusCompleted ? 0 : DEVICE_ERROR;
}

static int encode(Host *h, uint32_t mask, bool key, Output outputs[2]) {
    @autoreleasepool {
        FlokiFrame *s = frame_of(h);
        if (native_finish(h)) return DEVICE_ERROR;
        for (unsigned i = 0; i < 2; ++i)
            if ((mask&(1u<<i)) && !s->encoders[i].session) return UNAVAILABLE;
        Video *source = &s->encoders[(mask&1u) ? 0 : 1];
        CVPixelBufferPoolRef pool = VTCompressionSessionGetPixelBufferPool(source->session);
        CVPixelBufferRef buffer = NULL;
        if (!pool || CVPixelBufferPoolCreatePixelBuffer(kCFAllocatorDefault,pool,&buffer)) return OVER_BUDGET;
        int rc = video_surface(s,buffer);
        uint32_t pending = 0;
        if (!rc) {
            for (unsigned i = 0; i < 2; ++i) {
                if (!(mask&(1u<<i))) continue;
                Video *v = &s->encoders[i];
                NSDictionary *options = (key || v->needsIdr || !v->frame) ?
                    @{(__bridge NSString *)kVTEncodeFrameOptionKey_ForceKeyFrame: @YES} : nil;
                OSStatus status = VTCompressionSessionEncodeFrame(v->session,buffer,CMTimeMake(v->frame,v->fps),
                    CMTimeMake(1,v->fps),(__bridge CFDictionaryRef)options,NULL,NULL);
                if (status) rc = CODEC_ERROR;
                else {
                    pending |= 1u<<i;
                    ++v->frame;
                }
            }
        }
        CVPixelBufferRelease(buffer);
        for (unsigned i = 0; i < 2; ++i) {
            if (!(pending&(1u<<i))) continue;
            Video *v = &s->encoders[i];
            OSStatus status = VTCompressionSessionCompleteFrames(v->session,kCMTimeInvalid);
            int result = status || !v->sample ? CODEC_ERROR : annex_b(v,&outputs[i]);
            if (result) rc = result;
            if (v->sample) CFRelease(v->sample);
            v->sample = NULL;
        }
        for (unsigned i = 0; i < 2; ++i)
            if (mask&(1u<<i)) s->encoders[i].needsIdr = rc != 0;
        return rc;
    }
}
