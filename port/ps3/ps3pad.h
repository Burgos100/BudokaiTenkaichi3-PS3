#ifndef BT3_PS3_PAD_H
#define BT3_PS3_PAD_H

/* Order of the normal inputs in the fight settings. Values in the file refer to this same list. */
enum {
    FIGHT_GUARD, FIGHT_DASH, FIGHT_HIT, FIGHT_BLAST, FIGHT_WAVE, FIGHT_CHARGE, FIGHT_RISE, FIGHT_FALL,
    FIGHT_SWITCH, FIGHT_FORM, FIGHT_CAMERA, FIGHT_RS_UP, FIGHT_RS_DOWN, FIGHT_RS_LEFT, FIGHT_RS_RIGHT, FIGHT_COUNT
};

int Pad_FightInput(void);
void Pad_FightInit(void);
int Pad_FightButton(int player, int action);
void Pad_FightSwap(int player, int action, int button);
void Pad_FightReset(int player);
/* Physical inputs for capture: 0 for idle, -1 for multiple or fixed buttons, otherwise an input index plus 1. */
int Pad_FightCapture(const unsigned char *data);

#endif
