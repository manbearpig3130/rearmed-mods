// A plain PC song archive seen as a Mac one: what Plain Packages' PC archives (PlainPackagesPC) serve. The game on
// the Mac and on Linux reads Mac archives (*_m.psarc) only; an unencrypted PC archive (*_p.psarc: its table of
// contents not encrypted, its charts compressed but not encrypted), as RS Extended Range's 7- and 8-string charts
// come, differs from its Mac version only in where its files are, which RS Convert (rocksmithconvert 3.1.0) moves:
//   songs/bin/generic/  -> songs/bin/macos/     (the charts)
//   audio/windows/      -> audio/mac/           (the sound)
// in the names, in each name's MD5 in the table of contents, and in the aggregate graph (*.nt), where the sound's tag
// "dx9" is also "macos". The charts and the sound are the same bytes. pp_build makes that Mac archive's table of
// contents, its list of names and its graph, and reads the rest from the PC archive as it is: nothing is written to
// disk, and the archive keeps its magic (PSXR for RS Extended Range's own) and its plain table, as RS Convert's does.
// Nothing here touches the game.
#ifndef RS_PLAIN_PC_H
#define RS_PLAIN_PC_H

#include <stddef.h>
#include <stdint.h>

typedef struct pp_archive pp_archive;

// What a song archive's first 32 bytes say it is
enum { PP_NOT_PSARC = -1, PP_ENCRYPTED = 0, PP_PLAIN = 1 };
int pp_probe(const uint8_t *header, size_t n);

// The Mac archive made of the plain PC one open as fd (read with pread, not kept), or NULL with the reason in why
pp_archive *pp_build(int fd, char *why, size_t why_n);
int64_t pp_size(const pp_archive *a);
// Positional, as rc_file's read: the bytes read, 0 at or past the end, -1 for an error; fd is the PC archive, open
// for reading (any descriptor on it: several threads may read at once)
int64_t pp_read(const pp_archive *a, int fd, void *buf, uint64_t n, int64_t off);
// How many names the archive's Mac version moves (0: none was a PC one)
int pp_moved(const pp_archive *a);
void pp_free(pp_archive *a);

// A PC name's Mac counterpart in out: 1 if it moves, 0 if it stays (out has it as it is), -1 if out is too small
int pp_mac_name(const char *pc, char *out, size_t n);
// The aggregate graph's text with the Mac's folders and tag: malloc'ed (not terminated), its length in *out_n
char *pp_mac_graph(const char *text, size_t n, size_t *out_n);
void pp_md5(const void *data, size_t n, uint8_t out[16]);

#endif
