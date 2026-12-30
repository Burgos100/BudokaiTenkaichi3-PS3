/*
 * Whether what the pads say is for a fight (port/ps3/ps3pad.c: the fight buttons and Square in a clash). It reads the
 * game's structures, so it is built in one of its files (battle_work.c), where a pointer takes 4 bytes: ps3pad.c is
 * built with pointers of 8 and found every field after one in the wrong place. pad_test.c includes it too.
 */
#include "battle/battle_setup.h"
#include "battle/btl_seq.h"
#include "battle/hud_e.h"

extern int Port_NetActive(void), Port_NetMe(void);

int Battle_PadFights(void) {
    BattleWork *work = Battle_GetWork();

    if (!work->running || gBtlSeq == NULL || !BtlSeq_IsFighting() || BattleReplay_IsActive() ||
        (work->flags & (BATTLE_FLAG_DEMO | BATTLE_FLAG_PAUSE | BATTLE_FLAG_LOADING | BATTLE_FLAG_RESTART))) {
        return 0;
    }
    /* Online only the owner of the pause menu uses it. The other pad still fights. */
    return !(work->flags & BATTLE_FLAG_PAUSE_MENU) ||
           (Port_NetActive() && BtlPause_GetMenuPad() != Port_NetMe());
}
