/*
 * What the settings do to a pad's bytes before the game has them: Square in a clash, and a stick's deadzone. Included by
 * gs_input.c (PC) and ps3pad.c (PS3), which have B_SQUARE, range(), Port_Setting(), Port_SettingSave() and Port_SettingsWrite().
 */
/* "Clashes: Square counts as a direction" (setting clash_square, off by default; BT3_CLASH_SQUARE=1).
 *
 * In a clash (two beams or two rushes meeting) the game counts one thing: the frames in which a direction is newly
 * pressed (input 51 = BTLC_DIR_P; BtlAct_ClashStruggleHandler and BtlAct_ClashBlowsHandler). Turning the stick is
 * the usual way to make them, four a turn; tapping directions makes them as well. With the setting on, while this
 * player's fighter is in a clash action, Square is taken off the pad and each press of it holds the stick in the
 * next of up, right, down, left for as long as it is held: one press, one newly pressed direction, as a tap of
 * the d-pad gives. The stick and the d-pad go on working beside it.
 *
 * A press can be made to count for more than one (setting clash_square_x, in quarters: 4, 6, 7, 8 or 9 for 1, 1.5,
 * 1.75, 2 or 2.25; 2.25 unless set; BT3_CLASH_SQUARE_X): the d-pad has four buttons to tap in turn and the stick four
 * directions a turn, Square is one button. What a press is worth beyond one is kept as credit, and whenever a
 * whole point of it is owed the stick is put in the next direction for one frame without a press: four presses at
 * 1.75 give 2, 2, 2, 1. Still at most one newly pressed direction a frame, the game's own limit, and credit does
 * not pile up beyond two points or outlast the clash.
 *
 * This is done to the pad's own bytes, before they reach the game or the other player of an online match: the
 * game sees an ordinary pad, so the two copies of an online match compute the same fight whoever has it on. */
static int sClashSquare = -1;

int Port_ClashSquare(void) {
    if (sClashSquare < 0) {
        sClashSquare = getenv("BT3_CLASH_SQUARE") != NULL ? atoi(getenv("BT3_CLASH_SQUARE")) != 0 : Port_Setting("clash_square", 0) != 0;
    }
    return sClashSquare;
}

/* What a press of Square is worth in a clash, in quarters of a point (4, 6, 7, 8 or 9). */
static int sClashSquareX = -1;

int Port_ClashSquareX(void) {
    if (sClashSquareX < 0) {
        int x = getenv("BT3_CLASH_SQUARE_X") != NULL ? atoi(getenv("BT3_CLASH_SQUARE_X")) : Port_Setting("clash_square_x", 9);
        sClashSquareX = x == 4 || x == 6 || x == 7 || x == 8 || x == 9 ? x : 9;
    }
    return sClashSquareX;
}

void Port_ClashSquareXSet(int quarters) {
    sClashSquareX = quarters == 4 || quarters == 6 || quarters == 7 || quarters == 8 || quarters == 9 ? quarters : 9;
    Port_SettingSave("clash_square_x", sClashSquareX);
    Port_SettingsWrite(); /* (in the file at once: the value was lost at the end unless another setting was written after it) */
}

void Port_ClashSquareSet(int on) {
    sClashSquare = on != 0;
    Port_SettingSave("clash_square", sClashSquare);
    Port_SettingsWrite();
}

static void clash_square(int socket, unsigned *btn, unsigned char *lx, unsigned char *ly) {
    extern void *BtlChar_FindByObjId(int objId); /* the game: the fighter of a side, NULL outside a fight */
    extern int BtlAct_GetCurrent(void *chr);     /* its action */
    extern int Port_NetActive(void), Port_NetMe(void);
    static int dir[2], was[2], credit[2]; /* (credit: quarters of a point owed beyond the press's own) */
    int side = Port_NetActive() ? Port_NetMe() : socket, in = 0, down = (*btn & B_SQUARE) != 0, extra = 0;
    void *chr;

    if (!Port_ClashSquare()) {
        return;
    }
    if (getenv("BT3_CLASH_TEST") != NULL) {
        in = 1; /* testing: as if in a clash all the time */
    } else if ((chr = BtlChar_FindByObjId(side)) != NULL) {
        int action = BtlAct_GetCurrent(chr);
        in = (action >= 0x130 && action <= 0x132) || action == 0xFA || action == 0xFB || action == 0xFC;
    }
    if (!in) {
        was[socket] = down; /* (a Square held into the clash is not a press in it) */
        credit[socket] = 0;
        return;
    }
    if (down && !was[socket]) {
        dir[socket] = (dir[socket] + 1) & 3;
        credit[socket] += Port_ClashSquareX() - 4;
        if (credit[socket] > 8) {
            credit[socket] = 8;
        }
    } else if (credit[socket] >= 4) { /* a whole point is owed: the next direction for this frame, without a press */
        dir[socket] = (dir[socket] + 1) & 3;
        credit[socket] -= 4;
        extra = 1;
    }
    was[socket] = down;
    *btn &= ~(unsigned)B_SQUARE;
    if (down || extra) {
        switch (dir[socket]) {
        case 0: *ly = 0x00; break; /* up */
        case 1: *lx = 0xFF; break; /* right */
        case 2: *ly = 0xFF; break; /* down */
        default: *lx = 0x00; break; /* left */
        }
    }
}

/* The sticks.
 *
 * The game (src/sys/pad.c, Pad_Update) takes each axis as a byte, 0..255 with the rest between 127 and 128, and
 * gives every axis by itself a deadzone of PAD_STICK_DEADZONE = 50 of the 127.5 (39%): value = (|byte - 127.5| -
 * 50) / 77.5, zero below. The pair is then brought inside the unit circle, and the stick counts as a direction
 * (the menus, dashes, the clash counter) when the larger of the two values is beyond 0.5: 69.6% of the way on an
 * axis. Its zone of rest is therefore a square, and a diagonal starts late.
 *
 * Deadzone -1 ("Original") passes the controller's bytes as they are: that. A deadzone d of 0..PORT_DEADZONE_MAX
 * percent is a round one instead: with m the stick's distance from the centre (0..1, the corners of a square gate
 * cut to 1), nothing below d, and from there
 *     out = (m - d) / (1 - d)        in the stick's own direction
 * which is zero at the edge of the zone and 1 at full tilt. The bytes are then the ones the game's own formula
 * turns back into `out` (0x80 for zero, else 127.5 +- (50 + |out| * 77.5), to the nearest of the 78 steps a side),
 * so the game is left as it is and its direction test, 0.5 of `out`, falls at d + (1 - d) / 2 of the way: half way
 * between the zone's edge and full tilt, in every direction. It is done to the pad's bytes, before they reach the
 * game or the other player of an online match (as the Square option above).
 */
static unsigned char game_byte(double v) {
    double a = fabs(v) * 77.5;
    int k;

    if (a < 0.25) { /* (nearer to nothing than to the first step, 0.5) */
        return 0x80;
    }
    k = range((int)a, 0, 77); /* the steps are at k + 0.5 */
    return (unsigned char)(v > 0.0 ? 178 + k : 77 - k);
}

static void stick_bytes(int deadzone, int x, int y, unsigned char *bx, unsigned char *by) {
    double fx = x < -32767 ? -1.0 : x / 32767.0, fy = y < -32767 ? -1.0 : y / 32767.0;
    double m = sqrt(fx * fx + fy * fy), d = deadzone / 100.0, out;

    if (deadzone < 0) {
        *bx = (unsigned char)((x + 32768) >> 8);
        *by = (unsigned char)((y + 32768) >> 8);
        return;
    }
    if (m <= d || m <= 0.0) {
        *bx = *by = 0x80;
        return;
    }
    out = ((m > 1.0 ? 1.0 : m) - d) / (1.0 - d);
    *bx = game_byte(fx / m * out);
    *by = game_byte(fy / m * out);
}
