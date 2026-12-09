// rs-stems' signal processing around the model (stems_dsp.h). Every step is the one demucs takes (htdemucs.py _spec,
// _ispec, _magnitude, _mask; spec.py; apply.py), with torch.stft / torch.istft as demucs calls them: a periodic Hann
// window of 4096, hop 1024, centred with reflect padding, normalised (1/64 each way).
//
// On macOS with Accelerate's vDSP; elsewhere (or built with STEMS_PORTABLE_DSP, to hold the two side by side) with the
// plain loops and the real FFT below, which give vDSP's results to within rounding.
#include "stems_dsp.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#if defined(__APPLE__) && !defined(STEMS_PORTABLE_DSP)
#define USE_VDSP 1
#include <Accelerate/Accelerate.h>
#else
#define USE_VDSP 0
#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

// A real DFT of NFFT points through a complex FFT of NFFT / 2 (radix 2, in place), its twiddles worked out in double.
// fwd: X[k] = sum x[n] e^(-2 pi i k n / N), k < N / 2 (the Nyquist bin left out). inv: from bins k < N / 2 (the
// Nyquist bin taken as zero), x[n] = the plain sum over the whole Hermitian spectrum, X[0] + 2 Re sum_k X[k] e^(...)
// for 0 < k < N / 2, as vDSP's inverse gives it (no 1 / N).
#define HALF (NFFT / 2)
typedef struct {
  float cr[HALF / 2], ci[HALF / 2];  // e^(-2 pi i j / HALF), j < HALF / 2: the complex FFT's twiddles
  float wr[HALF], wi[HALF];          // e^(-2 pi i k / NFFT), k < HALF: the real DFT's
  uint16_t rev[HALF];
} rfft;

static void rfft_init(rfft *f) {
  for (int j = 0; j < HALF / 2; j++) {
    f->cr[j] = (float)cos(2 * M_PI * j / HALF);
    f->ci[j] = (float)-sin(2 * M_PI * j / HALF);
  }
  for (int k = 0; k < HALF; k++) {
    f->wr[k] = (float)cos(2 * M_PI * k / NFFT);
    f->wi[k] = (float)-sin(2 * M_PI * k / NFFT);
  }
  int bits = 0;
  while ((1 << bits) < HALF) bits++;
  for (int i = 0; i < HALF; i++) {
    int r = 0;
    for (int b = 0; b < bits; b++) r |= ((i >> b) & 1) << (bits - 1 - b);
    f->rev[i] = (uint16_t)r;
  }
}

// In place, HALF points; sign -1 forward, +1 inverse (unscaled)
static void cfft(const rfft *f, float *re, float *im, int sign) {
  for (int i = 0; i < HALF; i++) {
    int r = f->rev[i];
    if (r > i) {
      float t = re[i];
      re[i] = re[r];
      re[r] = t;
      t = im[i];
      im[i] = im[r];
      im[r] = t;
    }
  }
  for (int len = 2; len <= HALF; len <<= 1) {
    int half = len / 2, step = HALF / len;
    for (int i = 0; i < HALF; i += len)
      for (int j = 0; j < half; j++) {
        float wr = f->cr[j * step], wi = sign < 0 ? f->ci[j * step] : -f->ci[j * step];
        float *ar = re + i + j, *ai = im + i + j, *br = re + i + j + half, *bi = im + i + j + half;
        float tr = *br * wr - *bi * wi, ti = *br * wi + *bi * wr;
        *br = *ar - tr;
        *bi = *ai - ti;
        *ar += tr;
        *ai += ti;
      }
  }
}

// x (NFFT real) -> re, im (HALF bins)
static void rfft_fwd(const rfft *f, const float *x, float *re, float *im, float *zr, float *zi) {
  for (int n = 0; n < HALF; n++) {
    zr[n] = x[2 * n];
    zi[n] = x[2 * n + 1];
  }
  cfft(f, zr, zi, -1);
  for (int k = 0; k < HALF; k++) {
    int m = k ? HALF - k : 0;
    // E = (Z[k] + conj Z[m]) / 2, O = (Z[k] - conj Z[m]) / 2i, X = E + W^k O
    float er = 0.5f * (zr[k] + zr[m]), ei = 0.5f * (zi[k] - zi[m]);
    float orr = 0.5f * (zi[k] + zi[m]), oi = -0.5f * (zr[k] - zr[m]);
    re[k] = er + f->wr[k] * orr - f->wi[k] * oi;
    im[k] = ei + f->wr[k] * oi + f->wi[k] * orr;
  }
}

// re, im (HALF bins; the Nyquist bin zero) -> x (NFFT real), the plain sum
static void rfft_inv(const rfft *f, const float *re, const float *im, float *x, float *zr, float *zi) {
  for (int k = 0; k < HALF; k++) {
    int m = k ? HALF - k : 0;
    // with X[HALF] = 0: 2E = X[k] + conj X[HALF - k], 2O = (X[k] - conj X[HALF - k]) W^-k, Z = 2E + i 2O
    float xmr = k ? re[m] : 0, xmi = k ? -im[m] : 0;  // conj X[HALF - k] (X[HALF] for k = 0)
    float er = re[k] + xmr, ei = im[k] + xmi;
    float dr = re[k] - xmr, di = im[k] - xmi;
    float orr = dr * f->wr[k] + di * f->wi[k], oi = di * f->wr[k] - dr * f->wi[k];  // times conj W^k
    zr[k] = er - oi;
    zi[k] = ei + orr;
  }
  cfft(f, zr, zi, +1);
  for (int n = 0; n < HALF; n++) {
    x[2 * n] = zr[n];
    x[2 * n + 1] = zi[n];
  }
}
#endif

#define PAD_L 1536                       // demucs pads the segment by HOP / 2 x 3 (reflecting) before the STFT
#define PAD_LEN (FRAMES * HOP + 2 * PAD_L)  // ... and at the end up to FRAMES x HOP + PAD_L: 347136 in all
#define OUT_AT (NFFT / 2 + PAD_L)        // the segment's first sample in the inverse STFT's overlap-add
#define OLA_LEN ((FRAMES + 4) * HOP + NFFT)

struct stft {
#if USE_VDSP
  vDSP_DFT_Setup fwd, inv;
#else
  rfft fft;
#endif
  float win[NFFT];
  float inv_env[HOP];  // 1 / the summed squared window of the overlapping frames, which torch.istft divides by
  float *pad, *ola;
  float frame[NFFT];
  float re[NFFT / 2], im[NFFT / 2], re2[NFFT / 2], im2[NFFT / 2];
};

stft *stft_new(void) {
  stft *s = calloc(1, sizeof *s);
  if (!s) return NULL;
#if USE_VDSP
  s->fwd = vDSP_DFT_zrop_CreateSetup(NULL, NFFT, vDSP_DFT_FORWARD);
  s->inv = vDSP_DFT_zrop_CreateSetup(s->fwd, NFFT, vDSP_DFT_INVERSE);
  int ok = s->fwd && s->inv;
#else
  rfft_init(&s->fft);
  int ok = 1;
#endif
  s->pad = malloc(PAD_LEN * sizeof(float));
  s->ola = malloc(OLA_LEN * sizeof(float));
  if (!ok || !s->pad || !s->ola) {
    stft_free(s);
    return NULL;
  }
  for (int i = 0; i < NFFT; i++) s->win[i] = (float)(0.5 - 0.5 * cos(2 * M_PI * i / NFFT));
  for (int i = 0; i < HOP; i++) {
    float e = 0;
    for (int k = 0; k < NFFT / HOP; k++) e += s->win[i + k * HOP] * s->win[i + k * HOP];
    s->inv_env[i] = 1.f / e;
  }
  return s;
}

void stft_free(stft *s) {
  if (!s) return;
#if USE_VDSP
  if (s->inv) vDSP_DFT_DestroySetup(s->inv);
  if (s->fwd) vDSP_DFT_DestroySetup(s->fwd);
#endif
  free(s->pad);
  free(s->ola);
  free(s);
}

// Mean and unbiased standard deviation, in double: the sums run over millions of values
static void stats(const float *a, size_t n, const float *b, size_t m, float *mean, float *std) {
  double s = 0, q = 0;
  for (size_t i = 0; i < n; i++) s += a[i];
  for (size_t i = 0; i < m; i++) s += b[i];
  double mu = s / (double)(n + m);
  for (size_t i = 0; i < n; i++) q += (a[i] - mu) * (a[i] - mu);
  for (size_t i = 0; i < m; i++) q += (b[i] - mu) * (b[i] - mu);
  *mean = (float)mu;
  *std = (float)sqrt(q / (double)(n + m - 1));
}

void vec_norm(float *x, size_t n, float mean, float div) {
#if USE_VDSP
  float neg = -mean;
  vDSP_vsadd(x, 1, &neg, x, 1, n);
  vDSP_vsdiv(x, 1, &div, x, 1, n);
#else
  for (size_t i = 0; i < n; i++) x[i] = (x[i] - mean) / div;
#endif
}

// The segment, reflected at both ends (without repeating the edge sample), PAD_L before and the rest after
static void reflect_pad(const float *x, float *out) {
  for (int i = 0; i < PAD_L; i++) out[i] = x[PAD_L - i];
  memcpy(out + PAD_L, x, SEG * sizeof(float));
  for (int i = PAD_L + SEG; i < PAD_LEN; i++) out[i] = x[2 * (SEG - 1) - (i - PAD_L)];
}

void seg_pre(stft *s, const float *left, const float *right, float *x, float *xt, seg_stats *st) {
  const float *ch[2] = {left, right};
  for (int c = 0; c < 2; c++) {
    float *re = x + (size_t)(2 * c) * SPEC_PLANE, *im = x + (size_t)(2 * c + 1) * SPEC_PLANE;
    reflect_pad(ch[c], s->pad);
    // torch.stft's own centring pads another NFFT / 2, and demucs drops its first two and last two frames: the frames
    // kept start at the padded segment's first sample, so that padding never reaches them
#if USE_VDSP
    const float scale = 1.f / 128;  // vDSP's forward real DFT is twice the DFT; the normalised STFT divides by 64
    for (int f = 0; f < FRAMES; f++) {
      DSPSplitComplex z = {s->re, s->im};
      vDSP_vmul(s->pad + (size_t)f * HOP, 1, s->win, 1, s->frame, 1, NFFT);
      vDSP_ctoz((const DSPComplex *)s->frame, 2, &z, 1, NFFT / 2);
      vDSP_DFT_Execute(s->fwd, s->re, s->im, re + (size_t)f * BINS, im + (size_t)f * BINS);
      im[(size_t)f * BINS] = 0;  // vDSP packs the Nyquist bin there; the DC bin of a real signal has no imaginary part
    }
    vDSP_vsmul(re, 1, &scale, re, 1, SPEC_PLANE);
    vDSP_vsmul(im, 1, &scale, im, 1, SPEC_PLANE);
#else
    const float scale = 1.f / 64;  // the normalised STFT
    for (int f = 0; f < FRAMES; f++) {
      const float *p = s->pad + (size_t)f * HOP;
      for (int i = 0; i < NFFT; i++) s->frame[i] = p[i] * s->win[i];
      float *fr = re + (size_t)f * BINS, *fi = im + (size_t)f * BINS;
      rfft_fwd(&s->fft, s->frame, fr, fi, s->re, s->im);
      fi[0] = 0;  // the DC bin of a real signal has no imaginary part
      for (int k = 0; k < BINS; k++) {
        fr[k] *= scale;
        fi[k] *= scale;
      }
    }
#endif
  }
  // the spectrogram normalised over all four planes, the waveform over both channels
  stats(x, 2 * (size_t)SPEC_PLANE, x + 2 * (size_t)SPEC_PLANE, 2 * (size_t)SPEC_PLANE, &st->mean, &st->std);
  vec_norm(x, 4 * (size_t)SPEC_PLANE, st->mean, 1e-5f + st->std);
  stats(left, SEG, right, SEG, &st->meant, &st->stdt);
  for (int c = 0; c < 2; c++) {
    float *t = xt + (size_t)c * FOLD;
    memcpy(t, ch[c], SEG * sizeof(float));
    vec_norm(t, SEG, st->meant, 1e-5f + st->stdt);
    memset(t + SEG, 0, (FOLD - SEG) * sizeof(float));
  }
}

void seg_post(stft *s, const float *const spec[4], size_t row_stride, const float *const wave[2], const seg_stats *st,
              float *left, float *right) {
  float *out[2] = {left, right};
  const float scale = 1.f / 64;  // the inverse real DFT is the plain sum; the normalised iSTFT divides by 64
  for (int c = 0; c < 2; c++) {
    const float *re = spec[2 * c], *im = spec[2 * c + 1];
    memset(s->ola, 0, OLA_LEN * sizeof(float));
    for (int f = 0; f < FRAMES; f++) {
      float *o = s->ola + (size_t)(f + 2) * HOP;  // demucs pads two empty frames in front
#if USE_VDSP
      DSPSplitComplex z = {s->re2, s->im2};
      vDSP_vsmsa(re + (size_t)f * row_stride, 1, &st->std, &st->mean, s->re, 1, BINS);
      vDSP_vsmsa(im + (size_t)f * row_stride, 1, &st->std, &st->mean, s->im, 1, BINS);
      s->im[0] = 0;  // the Nyquist bin, padded with zero by demucs (the DC bin's imaginary part is ignored)
      vDSP_DFT_Execute(s->inv, s->re, s->im, s->re2, s->im2);
      vDSP_ztoc(&z, 1, (DSPComplex *)s->frame, 2, NFFT / 2);
      vDSP_vmul(s->frame, 1, s->win, 1, s->frame, 1, NFFT);
      vDSP_vsma(s->frame, 1, &scale, o, 1, o, 1, NFFT);
#else
      const float *fr = re + (size_t)f * row_stride, *fi = im + (size_t)f * row_stride;
      for (int k = 0; k < BINS; k++) {
        s->re[k] = fr[k] * st->std + st->mean;
        s->im[k] = fi[k] * st->std + st->mean;
      }
      s->im[0] = 0;  // the DC bin's imaginary part is ignored; the Nyquist bin, padded by demucs, is zero
      rfft_inv(&s->fft, s->re, s->im, s->frame, s->re2, s->im2);
      for (int i = 0; i < NFFT; i++) o[i] += s->frame[i] * s->win[i] * scale;
#endif
    }
    for (int i = 0; i < SEG; i++)
      out[c][i] = s->ola[OUT_AT + i] * s->inv_env[(OUT_AT + i) % HOP] + (wave[c][i] * st->stdt + st->meant);
  }
}

float seg_weight(int i) { return (float)(i < SEG / 2 ? i + 1 : SEG - i) / (float)(SEG / 2); }

// ------------------------------------------------------------------------------------------------
// Resampling
// ------------------------------------------------------------------------------------------------
static int gcd(int a, int b) { return b ? gcd(b, a % b) : a; }

static double bessel_i0(double x) {
  double s = 1, t = 1;
  for (int k = 1; k < 64 && t > 1e-14 * s; k++) {
    t *= (x / (2 * k)) * (x / (2 * k));
    s += t;
  }
  return s;
}

int rs_init(resampler *r, int in_rate, int out_rate) {
  const double zeros = 16, beta = 8.6, rolloff = 0.94;  // ~80 dB stopband, passband to 94% of the lower Nyquist
  int g = gcd(in_rate, out_rate);
  r->up = out_rate / g;
  r->down = in_rate / g;
  double fc = (out_rate < in_rate ? (double)out_rate / in_rate : 1.0) * rolloff, hw = zeros / fc;
  r->half = (int)ceil(hw);
  int n = 2 * r->half;
  r->taps = malloc((size_t)r->up * (size_t)n * sizeof(float));
  if (!r->taps) return -1;
  for (int p = 0; p < r->up; p++) {
    float *h = r->taps + (size_t)p * n;
    double sum = 0;
    for (int i = 0; i < n; i++) {
      double x = (double)p / r->up + r->half - 1 - i, u = fc * x, v = 0;
      if (fabs(x) < hw) {
        double q = x / hw;
        v = fc * (u == 0 ? 1 : sin(M_PI * u) / (M_PI * u)) * bessel_i0(beta * sqrt(1 - q * q)) / bessel_i0(beta);
      }
      h[i] = (float)v;
      sum += v;
    }
    for (int i = 0; i < n; i++) h[i] = (float)(h[i] / sum);  // each phase passes DC unchanged
  }
  return 0;
}

void rs_free(resampler *r) {
  free(r->taps);
  r->taps = NULL;
}

size_t rs_length(const resampler *r, size_t in_len) {
  return (size_t)(((uint64_t)in_len * (uint64_t)r->up + (uint64_t)r->down - 1) / (uint64_t)r->down);
}

void rs_run(const resampler *r, const float *in, size_t n, float *out, size_t j0, size_t j1) {
  int taps = 2 * r->half;
  for (size_t j = j0; j < j1; j++) {
    uint64_t pos = (uint64_t)j * (uint64_t)r->down;
    long start = (long)(pos / (uint64_t)r->up) - r->half + 1;
    const float *h = r->taps + (size_t)(pos % (uint64_t)r->up) * (size_t)taps;
    if (start >= 0 && (size_t)start + (size_t)taps <= n) {
#if USE_VDSP
      vDSP_dotpr(in + start, 1, h, 1, out + j, (vDSP_Length)taps);
#else
      float acc = 0;
      for (int i = 0; i < taps; i++) acc += in[start + i] * h[i];
      out[j] = acc;
#endif
    } else {
      float acc = 0;
      for (int i = 0; i < taps; i++)
        if (start + i >= 0 && (size_t)(start + i) < n) acc += in[start + i] * h[i];
      out[j] = acc;
    }
  }
}

size_t rs_ready(const resampler *r, size_t ready, size_t n, size_t out_len) {
  if (ready >= n) return out_len;
  if (ready <= (size_t)r->half) return 0;
  // output j reads input up to floor(j x down / up) + half, which must be before `ready`
  uint64_t m = (uint64_t)(ready - (size_t)r->half);
  size_t j = (size_t)((m * (uint64_t)r->up + (uint64_t)r->down - 1) / (uint64_t)r->down);
  return j < out_len ? j : out_len;
}
