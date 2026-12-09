// What the library's shared sources take from macOS's C library, for Linux: included before each of them by
// linux/build.sh (-include). The headers beside it stand in for Apple's by their own names (CommonCrypto, mach,
// copyfile.h), with linux/compat.c behind them.
#ifndef RSM_LINUX_H
#define RSM_LINUX_H

#ifndef _GNU_SOURCE
#define _GNU_SOURCE  // strcasestr, memmem, asprintf, process_vm_readv
#endif
#include <features.h>
#include <spawn.h>
#include <stddef.h>
#include <string.h>
#include <sys/stat.h>

// struct stat's times, as macOS names them
#define st_mtimespec st_mtim
#define st_atimespec st_atim
#define st_ctimespec st_ctim

// posix_spawn's "pass on only the files the actions name", which Linux has not got: its one use, Song Stems' helper,
// closes the rest with posix_spawn_file_actions_addclosefrom_np on Linux instead.
#ifndef POSIX_SPAWN_CLOEXEC_DEFAULT
#define POSIX_SPAWN_CLOEXEC_DEFAULT 0
#endif

// strlcpy and strlcat came to glibc with 2.38
#if !__GLIBC_PREREQ(2, 38)
static inline size_t rsm_strlcpy(char *to, const char *from, size_t room) {
  size_t n = strlen(from);
  if (room) {
    size_t take = n < room - 1 ? n : room - 1;
    memcpy(to, from, take);
    to[take] = 0;
  }
  return n;
}
static inline size_t rsm_strlcat(char *to, const char *from, size_t room) {
  size_t have = strnlen(to, room);
  return have == room ? room + strlen(from) : have + rsm_strlcpy(to + have, from, room - have);
}
#define strlcpy rsm_strlcpy
#define strlcat rsm_strlcat
#endif

#endif
