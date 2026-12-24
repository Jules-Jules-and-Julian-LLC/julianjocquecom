/* Forced into every real game translation unit (gcc -include). Adds nothing to the game source. */
#ifndef NW_PRELUDE_H
#define NW_PRELUDE_H
/* z_sram_NES.c:1882 defines Sram_SaveSpecialEnterClockTown(PlayState*) (US) while the shared header still
 * declares the older SramContext* prototype; hide the header's declaration so the real definition compiles. */
#define Sram_SaveSpecialEnterClockTown nw_hdr_Sram_SaveSpecialEnterClockTown
#include "global.h"
#undef Sram_SaveSpecialEnterClockTown
struct PlayState;
void Sram_SaveSpecialEnterClockTown(struct PlayState* play);
#endif
