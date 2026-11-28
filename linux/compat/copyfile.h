// Apple's <copyfile.h> for Linux: a file's data copied to a new file (linux/compat.c).
#ifndef RSM_COMPAT_COPYFILE_H
#define RSM_COMPAT_COPYFILE_H

typedef void *copyfile_state_t;
typedef unsigned int copyfile_flags_t;
#define COPYFILE_DATA (1u << 3)
#define COPYFILE_EXCL (1u << 17)

// from's data to the file to; with COPYFILE_EXCL only to a file that is not there yet. 0, or -1 with errno.
int copyfile(const char *from, const char *to, copyfile_state_t state, copyfile_flags_t flags);

#endif
