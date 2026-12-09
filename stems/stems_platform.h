// What rs-stems takes from the system it runs on: the model, and the codec of the cache. macOS has them in
// stems_apple.m (the model on the Neural Engine through Core ML, the cache in AAC through AudioToolbox), Linux in
// stems_linux.c (the model through ONNX Runtime, on the CPU or an NVIDIA GPU, the cache in Opus). Everything else is
// rs_stems.c's.
#ifndef STEMS_PLATFORM_H
#define STEMS_PLATFORM_H
#include <stddef.h>
#include <stdint.h>

// The model, htdemucs_6s's network, in the helper's folder under MODEL_NAME. Its inputs and outputs are the same on
// both: x, 4 planes of FRAMES x BINS in (time, frequency) order, and xt, 2 planes of FOLD (stems_dsp.h); x_out, 24
// planes in the same order (4 for each of the six sources), and xt_out, 12 planes of FOLD (2 for each).
extern const char MODEL_NAME[];

// Loads it once (the first call; later ones return at once). 0 when it's loaded, -1 with err.
int model_load(const char *home, double *secs, char *err, size_t errlen);
// Where it runs, for the log, once it's loaded
const char *model_device(void);

// One segment through the model. 0 with *out, the outputs, kept until model_release; -1 with err.
typedef struct model_out model_out;
int model_predict(float *x, float *xt, model_out **out, char *err, size_t errlen);

// Source src's outputs, handed to fn: its 4 spectral planes (rows of BINS, row_stride apart) and its 2 waveform planes
// (FOLD long; copied into gather, 2 planes of FOLD, when the model's rows are padded). Only good during the call.
typedef void (*model_reader)(void *ctx, const float *const spec[4], size_t row_stride, const float *const wave[2]);
void model_read(model_out *o, int src, float *const gather[2], model_reader fn, void *ctx);
void model_release(model_out *o);

// The cache's codec: a song without its part, kept as CACHE_EXT, and read back frame for frame (frame N of the file is
// frame N of the song).
extern const char CACHE_EXT[];

// pcm: frames x channels, interleaved, at rate. 0 when it's written, -1 with err.
int cache_encode(const char *path, const int16_t *pcm, uint32_t frames, uint32_t channels, uint32_t rate, char *err,
                 size_t errlen);

// NULL, with err, if it can't be read or isn't at the song's rate and channels
typedef struct cache_reader cache_reader;
cache_reader *cache_open(const char *path, uint32_t rate, uint32_t channels, char *err, size_t errlen);
// Up to frames frames into out (interleaved): how many, 0 at its end or on an error
uint32_t cache_read(cache_reader *r, int16_t *out, uint32_t frames);
void cache_close(cache_reader *r);

// The helper's threads out of the game's way: Apple's utility QoS on the threads it starts (the system's own priority
// elsewhere, set for the whole process by stems_linux.c's platform_init)
void platform_init(int serving);
void platform_thread_attr(void *pthread_attr);

// A separation starting (1) and ending (0). On Linux the helper and the game's real-time threads take cores apart
// while it runs (stems_linux.c); nothing on macOS. A line for the log, or NULL.
const char *platform_separating(int on);
#endif
