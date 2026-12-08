// Lines into a non-blocking FIFO, each whole and none mixed into another (Tone Host's commands: src/mod_tone_host.c;
// tests/test_fifo_writer.c). A FIFO takes a write of up to PIPE_BUF (512 bytes on macOS, 4096 on Linux) whole or not
// at all; a longer one, a tone's knobs or its plan, may go in part when the FIFO is nearly full. The rest is kept and
// goes before anything else, so the reader never gets the start of one line followed by another line.
#ifndef FIFO_WRITER_H
#define FIFO_WRITER_H

#include <errno.h>
#include <stddef.h>
#include <string.h>
#include <unistd.h>

enum { FIFO_REST = 16384 };  // more than the longest line sent (a tone's knobs, 8 KB)

typedef struct {
  int fd;  // -1: none
  size_t rest_len;
  char rest[FIFO_REST];  // what a write left of its text: sent first
} fifo_writer;

// The rest out first: 1 when none is left, 0 when the FIFO is full, -1 when it is broken
static inline int fifo_flush(fifo_writer *w) {
  while (w->rest_len) {
    const ssize_t k = write(w->fd, w->rest, w->rest_len);
    if (k < 0) return errno == EAGAIN || errno == EINTR ? 0 : -1;
    if (k == 0) return 0;
    memmove(w->rest, w->rest + k, w->rest_len - (size_t)k);
    w->rest_len -= (size_t)k;
  }
  return 1;
}

// A text (whole lines): 1 when it went or is on its way (its rest kept), 0 when the FIFO had no room for any of it
// (worth sending again), -1 when the FIFO is broken (the caller closes it). A text past FIFO_REST that goes in part has
// its rest dropped: a broken line, never another's text inside it.
static inline int fifo_send(fifo_writer *w, const char *text, size_t n) {
  if (w->fd < 0) return 1;
  const int flushed = fifo_flush(w);
  if (flushed <= 0) return flushed;
  size_t sent = 0;
  while (sent < n) {
    const ssize_t k = write(w->fd, text + sent, n - sent);
    if (k < 0 && errno == EINTR) continue;
    if (k < 0 && errno != EAGAIN) return -1;
    if (k <= 0) break;
    sent += (size_t)k;
  }
  if (!sent && n) return 0;
  if (sent < n) {
    const size_t left = n - sent;
    if (left <= sizeof w->rest) {
      memcpy(w->rest, text + sent, left);
      w->rest_len = left;
    }
  }
  return 1;
}

static inline void fifo_reset(fifo_writer *w, int fd) {
  w->fd = fd;
  w->rest_len = 0;
}

#endif
