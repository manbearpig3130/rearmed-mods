// rs-stems on macOS (stems_platform.h): htdemucs_6s converted to Core ML, on the Neural Engine, and the cache in AAC
// through AudioToolbox.
#import <AudioToolbox/AudioToolbox.h>
#import <CoreML/CoreML.h>
#import <Foundation/Foundation.h>
#include <pthread.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

#include "stems_dsp.h"
#include "stems_platform.h"

#define FAIL(...)                       \
  do {                                  \
    snprintf(err, errlen, __VA_ARGS__); \
    return -1;                          \
  } while (0)

const char MODEL_NAME[] = "htdemucs_6s.mlmodelc";
const char CACHE_EXT[] = ".m4a";

void platform_init(int serving) { (void)serving; }

void platform_thread_attr(void *attr) { pthread_attr_set_qos_class_np(attr, QOS_CLASS_UTILITY, 0); }

const char *model_device(void) { return "Core ML, on the Neural Engine and the CPU"; }

const char *platform_separating(int on) {
  (void)on;
  return NULL;
}

// ------------------------------------------------------------------------------------------------
// The model
// ------------------------------------------------------------------------------------------------
static MLModel *g_model;
static pthread_mutex_t g_model_lock = PTHREAD_MUTEX_INITIALIZER;

struct model_out {
  void *xo, *xto;  // the two MLMultiArrays, retained
};

static double now(void) {
  struct timespec t;
  clock_gettime(CLOCK_MONOTONIC, &t);
  return (double)t.tv_sec + t.tv_nsec * 1e-9;
}

static int load_locked(const char *home, double *secs, char *err, size_t errlen) {
  if (g_model) return 0;
  @autoreleasepool {
    double t = now();
    NSError *e = nil;
    NSString *path = [NSString stringWithFormat:@"%s/%s", home, MODEL_NAME];
    if (![[NSFileManager defaultManager] fileExistsAtPath:path])
      FAIL("no model at %s (stems/install.sh)", path.UTF8String);
    MLModelConfiguration *cfg = [[MLModelConfiguration alloc] init];
    cfg.computeUnits = MLComputeUnitsCPUAndNeuralEngine;  // never the GPU, which the game draws with
    g_model = [MLModel modelWithContentsOfURL:[NSURL fileURLWithPath:path] configuration:cfg error:&e];
    if (!g_model) FAIL("the model doesn't load: %s", e.localizedDescription.UTF8String);
    *secs = now() - t;
  }
  return 0;
}

int model_load(const char *home, double *secs, char *err, size_t errlen) {
  pthread_mutex_lock(&g_model_lock);
  int rc = load_locked(home, secs, err, errlen);
  pthread_mutex_unlock(&g_model_lock);
  return rc;
}

int model_predict(float *x, float *xt, model_out **out_, char *err, size_t errlen) {
  @autoreleasepool {
    NSError *e = nil;
    MLMultiArray *ax = [[MLMultiArray alloc] initWithDataPointer:x
                                                           shape:@[ @1, @4, @FRAMES, @BINS ]
                                                        dataType:MLMultiArrayDataTypeFloat32
                                                         strides:@[ @(4 * SPEC_PLANE), @(SPEC_PLANE), @BINS, @1 ]
                                                     deallocator:nil
                                                           error:&e];
    MLMultiArray *at = [[MLMultiArray alloc] initWithDataPointer:xt
                                                           shape:@[ @1, @2, @FOLD_ROWS, @FOLD_W ]
                                                        dataType:MLMultiArrayDataTypeFloat32
                                                         strides:@[ @(2 * FOLD), @(FOLD), @FOLD_W, @1 ]
                                                     deallocator:nil
                                                           error:&e];
    if (!ax || !at) FAIL("the model's inputs: %s", e.localizedDescription.UTF8String);
    MLDictionaryFeatureProvider *in = [[MLDictionaryFeatureProvider alloc] initWithDictionary:@{@"x" : ax, @"xt" : at}
                                                                                         error:&e];
    id<MLFeatureProvider> out = in ? [g_model predictionFromFeatures:in error:&e] : nil;
    if (!out) FAIL("the model: %s", e.localizedDescription.UTF8String);
    MLMultiArray *xo = [out featureValueForName:@"x_out"].multiArrayValue;
    MLMultiArray *xto = [out featureValueForName:@"xt_out"].multiArrayValue;
    if (!xo || !xto || xo.dataType != MLMultiArrayDataTypeFloat32 || xto.dataType != MLMultiArrayDataTypeFloat32 ||
        xo.strides[3].intValue != 1 || xto.strides[3].intValue != 1)
      FAIL("the model's outputs aren't the float32 x_out and xt_out this expects");
    model_out *o = calloc(1, sizeof *o);
    if (!o) FAIL("out of memory");
    o->xo = (void *)CFBridgingRetain(xo);
    o->xto = (void *)CFBridgingRetain(xto);
    *out_ = o;
  }
  return 0;
}

void model_read(model_out *o, int src, float *const gather[2], model_reader fn, void *ctx) {
  @autoreleasepool {
    MLMultiArray *xo = (__bridge MLMultiArray *)o->xo, *xto = (__bridge MLMultiArray *)o->xto;
    NSArray<NSNumber *> *sx = xo.strides, *stt = xto.strides;
    [xo getBytesWithHandler:^(const void *xb, NSInteger xsize) {
      [xto getBytesWithHandler:^(const void *tb, NSInteger tsize) {
        (void)xsize;
        (void)tsize;
        const float *xf = xb, *tf = tb;
        size_t cs = sx[1].unsignedLongValue, rs = sx[2].unsignedLongValue;
        size_t tcs = stt[1].unsignedLongValue, trs = stt[2].unsignedLongValue;
        const float *spec[4], *wave[2];
        for (int i = 0; i < 4; i++) spec[i] = xf + (size_t)(4 * src + i) * cs;
        for (int i = 0; i < 2; i++) {
          const float *p = tf + (size_t)(2 * src + i) * tcs;
          if (trs != FOLD_W) {  // rows with padding: gather them
            for (int r = 0; r < FOLD_ROWS; r++) memcpy(gather[i] + r * FOLD_W, p + r * trs, FOLD_W * sizeof(float));
            p = gather[i];
          }
          wave[i] = p;
        }
        fn(ctx, spec, rs, wave);
      }];
    }];
  }
}

void model_release(model_out *o) {
  if (!o) return;
  @autoreleasepool {
    CFBridgingRelease(o->xo);
    CFBridgingRelease(o->xto);
  }
  free(o);
}

// ------------------------------------------------------------------------------------------------
// The cache in AAC: 256 kbps (128 kbps mono)
// ------------------------------------------------------------------------------------------------
static AudioStreamBasicDescription linear(uint32_t rate, uint32_t ch) {
  return (AudioStreamBasicDescription){.mSampleRate = rate,
                                       .mFormatID = kAudioFormatLinearPCM,
                                       .mFormatFlags = kAudioFormatFlagIsSignedInteger | kAudioFormatFlagIsPacked,
                                       .mBytesPerPacket = 2 * ch,
                                       .mFramesPerPacket = 1,
                                       .mBytesPerFrame = 2 * ch,
                                       .mChannelsPerFrame = ch,
                                       .mBitsPerChannel = 16};
}

int cache_encode(const char *path, const int16_t *pcm, uint32_t frames, uint32_t ch, uint32_t rate, char *err,
                 size_t errlen) {
  AudioStreamBasicDescription aac = {.mSampleRate = rate, .mFormatID = kAudioFormatMPEG4AAC, .mChannelsPerFrame = ch};
  AudioStreamBasicDescription lin = linear(rate, ch);
  CFURLRef url = CFURLCreateFromFileSystemRepresentation(NULL, (const UInt8 *)path, (CFIndex)strlen(path), false);
  ExtAudioFileRef f = NULL;
  OSStatus st = ExtAudioFileCreateWithURL(url, kAudioFileM4AType, &aac, NULL, kAudioFileFlags_EraseFile, &f);
  CFRelease(url);
  if (st) FAIL("can't create %s (%d)", path, (int)st);
  st = ExtAudioFileSetProperty(f, kExtAudioFileProperty_ClientDataFormat, sizeof lin, &lin);
  AudioConverterRef conv = NULL;
  UInt32 size = sizeof conv, rate_bits = ch == 1 ? 128000 : 256000;
  if (!st) st = ExtAudioFileGetProperty(f, kExtAudioFileProperty_AudioConverter, &size, &conv);
  if (!st) st = AudioConverterSetProperty(conv, kAudioConverterEncodeBitRate, sizeof rate_bits, &rate_bits);
  CFArrayRef config = NULL;
  if (!st) st = ExtAudioFileSetProperty(f, kExtAudioFileProperty_ConverterConfig, sizeof config, &config);
  for (uint32_t done = 0; !st && done < frames;) {
    uint32_t n = frames - done < 32768 ? frames - done : 32768;
    AudioBufferList abl = {1, {{ch, n * 2 * ch, (void *)(pcm + (size_t)done * ch)}}};
    st = ExtAudioFileWrite(f, n, &abl);
    done += n;
  }
  OSStatus st2 = ExtAudioFileDispose(f);
  if (st || st2) FAIL("AAC encoding failed (%d)", (int)(st ? st : st2));
  return 0;
}

struct cache_reader {
  ExtAudioFileRef f;
  uint32_t channels;
};

cache_reader *cache_open(const char *path, uint32_t rate, uint32_t channels, char *err, size_t errlen) {
  CFURLRef url = CFURLCreateFromFileSystemRepresentation(NULL, (const UInt8 *)path, (CFIndex)strlen(path), false);
  ExtAudioFileRef f = NULL;
  OSStatus st = ExtAudioFileOpenURL(url, &f);
  CFRelease(url);
  if (st) {
    snprintf(err, errlen, "can't open %s (%d)", path, (int)st);
    return NULL;
  }
  AudioStreamBasicDescription ff = {0};
  UInt32 size = sizeof ff;
  st = ExtAudioFileGetProperty(f, kExtAudioFileProperty_FileDataFormat, &size, &ff);
  if (st || (uint32_t)ff.mSampleRate != rate || ff.mChannelsPerFrame != channels) {
    ExtAudioFileDispose(f);
    snprintf(err, errlen, "%s doesn't fit the song", path);
    return NULL;
  }
  AudioStreamBasicDescription lin = linear(rate, channels);
  cache_reader *r = calloc(1, sizeof *r);
  if (!r || ExtAudioFileSetProperty(f, kExtAudioFileProperty_ClientDataFormat, sizeof lin, &lin)) {
    ExtAudioFileDispose(f);
    free(r);
    snprintf(err, errlen, "can't decode %s", path);
    return NULL;
  }
  r->f = f;
  r->channels = channels;
  return r;
}

uint32_t cache_read(cache_reader *r, int16_t *out, uint32_t frames) {
  UInt32 n = frames;
  AudioBufferList abl = {1, {{r->channels, n * 2 * r->channels, out}}};
  if (ExtAudioFileRead(r->f, &n, &abl)) return 0;
  return n;
}

void cache_close(cache_reader *r) {
  if (!r) return;
  ExtAudioFileDispose(r->f);
  free(r);
}
