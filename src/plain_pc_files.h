// Plain Packages' PC archives (PlainPackagesPC): plain PC song archives served to the game as Mac ones, through RS
// Re-ARMed's file layer (rc_file.h). In each folder the game lists, a plain PC archive X_p.psarc (plain_pc.h: its
// table of contents and its charts not encrypted) is listed as X_m.psarc too, which reads as the Mac archive RS
// Convert would make of it, and X_p.psarc is left out of the listing, so the mods' own readers find the song once. A
// real Mac archive of that name, in any letter case, wins; an encrypted PC archive is left as it is. What a PC archive
// is is read once, again when its size or date changes.
#ifndef RS_PLAIN_PC_FILES_H
#define RS_PLAIN_PC_FILES_H

#include "rc_file.h"

// Registers the provider with provide (RS Re-ARMed's rc_file_provide): 0, or -1 as provide's answer
int plain_pc_provide(int (*provide)(const rc_file_provider *));

#endif
