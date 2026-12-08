// Lines into a full non-blocking pipe (src/fifo_writer.h): a long line that goes in part has its rest sent before the
// next line, no line is ever inside another, a full pipe says so, and a broken one says that.
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "../src/fifo_writer.h"
#include "check.h"

// Everything the reader has now, appended to got
static void drain(int fd, char *got, size_t *len, size_t cap) {
  for (;;) {
    const ssize_t k = read(fd, got + *len, cap - *len);
    if (k <= 0) return;
    *len += (size_t)k;
  }
}

int main(void) {
  signal(SIGPIPE, SIG_IGN);
  int p[2];
  CHECK(pipe(p) == 0);
  fcntl(p[0], F_SETFL, O_NONBLOCK);
  fcntl(p[1], F_SETFL, O_NONBLOCK);
  static fifo_writer w;
  fifo_reset(&w, p[1]);

  // the pipe filled up to a few hundred bytes of room
  static char fill[1 << 20];
  memset(fill, 'f', sizeof fill);
  size_t filled = 0;
  for (;;) {
    const ssize_t k = write(p[1], fill, 64);
    if (k <= 0) break;
    filled += (size_t)k;
  }
  CHECK(filled > 0);
  static char got[1 << 21];
  size_t len = 0;
  // room for a few hundred bytes: a longer line goes in part, its rest kept. Linux keeps a pipe's bytes in whole
  // pages and has room again only when a page is read whole: there the room is a page.
#ifdef __linux__
  const size_t room = (size_t)sysconf(_SC_PAGESIZE);
#else
  const size_t room = 600;
#endif
  const size_t n = room + 2400;  // (3000 on the Mac)
  for (size_t freed = 0; freed < room;) {
    const ssize_t k = read(p[0], got + len, room - freed);
    if (k <= 0) break;
    len += (size_t)k, freed += (size_t)k;
  }
  static char line[(1 << 16) + 1];
  CHECK(n < sizeof line);
  memset(line, 'x', n - 1);
  memcpy(line, "plantone 1", 10);
  line[n - 1] = '\n';
  CHECK(fifo_send(&w, line, n) == 1);
  CHECK(w.rest_len > 0 && w.rest_len < n);
  // a short line while the rest waits: not sent (the pipe is full again), worth sending again
  CHECK(fifo_send(&w, "time s 1.000\n", 13) == 0);
  // the reader takes everything; the rest goes first, then the next line
  drain(p[0], got, &len, sizeof got);
  CHECK(fifo_send(&w, "time s 2.000\n", 13) == 1);
  CHECK(w.rest_len == 0);
  drain(p[0], got, &len, sizeof got);
  got[len] = 0;
  CHECK(len == filled + n + 13);
  CHECK(!memcmp(got + filled, line, n));                     // the long line whole, nothing inside it
  CHECK(!strcmp(got + filled + n, "time s 2.000\n"));        // and the next after it

  // a pipe with no room at all: 0, nothing kept
  for (;;)
    if (write(p[1], fill, 64) <= 0) break;
  CHECK(fifo_send(&w, "gear a=1\n", 9) == 0 && w.rest_len == 0);
  // no reader: broken
  close(p[0]);
  CHECK(fifo_send(&w, "gear a=1\n", 9) == -1);
  // none: as sent
  fifo_reset(&w, -1);
  CHECK(fifo_send(&w, "x\n", 2) == 1);
  close(p[1]);
  return check_done("test_fifo_writer");
}
