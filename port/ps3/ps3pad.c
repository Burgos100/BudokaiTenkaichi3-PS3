/*
 * The pads on PS3: LV2's libpad (io/pad) → the game's PS2 18-byte pad frame.
 *
 * The frame (the game's own pads: scePad2Read via plat_stub.c, which gets here through Port_PadRead):
 *     data[0] = the left/right/down/up/start/R3/L3/select keys' bits, pressed = 0 (active low)
 *     data[1] = square/cross/circle/triangle/R1/L1/R2/L2, pressed = 0
 *     data[2..5] = right stick x, y, left stick x, y (0x80 at rest)
 *     data[6..17] = the pressure of right, left, up, down, triangle, circle, cross, square, L1, R1, L2, R2
 *
 * libpad's padData is the same table in big-endian u16 fields with the value in the low byte
 * (verified by disassembling PSL1GHT's generated code for the struct, port/ps3/padprobe.sh):
 *     byte 9  = the first group's bits, pressed = 1 (active high): left 0x80 down 0x40 right 0x20
 *               up 0x10 start 0x08 R3 0x04 L3 0x02 select 0x01
 *     byte 11 = the second group: square 0x80 cross 0x40 circle 0x20 triangle 0x10 R1 0x08
 *               L1 0x04 R2 0x02 L2 0x01
 *     bytes 13, 15, 17, 19 = right x, right y, left x, left y
 *     bytes 21..43 = pressures, in the same order as the frame
 * So the conversion is: the two digital bytes inverted (the game's more is the PS2's less), the
 * stick bytes taken as they are, the pressure bytes taken as they are.
 */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <io/pad.h>
#include "battle/battle_setup.h"
#include "battle/btl_seq.h"
#include "battle/hud_e.h"
#include "ps3_config.h"
#include "ps3pad.h"
#include "ps3panel.h"
#include "sys/pad.h"

extern int Port_Setting(const char *name, int def); /* plat_settings.c */
extern void Port_SettingSave(const char *name, int value);
extern int Port_NetActive(void), Port_NetMe(void);

#define PD_PORTS 2
#define B_SQUARE PAD_SQUARE
static int range(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }
#define Port_SettingsWrite() ((void)0) /* the panel does it, once, as it closes */
#include "../src/gs/pad_rules.h"
#undef Port_SettingsWrite

static int sPadOn;      /* 0 not yet started, -1 libpad refused, 1 running */
static unsigned sKnown; /* which ports were connected last read (bit per port) */
static int sSmallMotor[MAX_PADS], sLargeMotor[MAX_PADS];
/* libpad zero-fills padData when the pad has no new input (len == 0). Keep the last real frame per port:
   a zero-filled frame would put the sticks at 0 (full up-left) and make the game's menus move by themselves. */
static unsigned char sLast[PD_PORTS][18];

static const struct { unsigned bit; int pressure; } kFightInput[FIGHT_COUNT] = {
    [FIGHT_GUARD] = {PAD_CIRCLE, 11}, [FIGHT_DASH] = {PAD_CROSS, 12}, [FIGHT_HIT] = {PAD_SQUARE, 13},
    [FIGHT_BLAST] = {PAD_TRIANGLE, 10}, [FIGHT_WAVE] = {PAD_L1, 14}, [FIGHT_CHARGE] = {PAD_L2, 16},
    [FIGHT_RISE] = {PAD_R1, 15}, [FIGHT_FALL] = {PAD_R2, 17}, [FIGHT_SWITCH] = {PAD_L3, 0},
    [FIGHT_FORM] = {PAD_R3, 0}, [FIGHT_CAMERA] = {PAD_SELECT, 0},
};
static const char *const kFightParts[2][3] = {
    {"fight_p1_1", "fight_p1_2", "fight_p1_3"}, {"fight_p2_1", "fight_p2_2", "fight_p2_3"}
};
#define FIGHT_NORMAL UINT64_C(0xedcba9876543210)
static uint64_t sFightMap[PD_PORTS] = {FIGHT_NORMAL, FIGHT_NORMAL}; /* 15 four-bit input indices */

static int fight_button(uint64_t map, int action) { return (map >> (4 * action)) & 15; }

void Pad_FightInit(void) {
    int player, part, action;

    for (player = 0; player < PD_PORTS; player++) {
        uint64_t map = 0;
        unsigned seen = 0;

        for (part = 0; part < 3; part++) {
            int value = Port_Setting(kFightParts[player][part], -1);
            if (value < 0 || value > 0xFFFFF) {
                break;
            }
            map |= (uint64_t)value << (20 * part);
        }
        for (action = 0; part == 3 && action < FIGHT_COUNT; action++) {
            int button = fight_button(map, action);
            if (button >= FIGHT_COUNT || (seen & (1u << button))) {
                break;
            }
            seen |= 1u << button;
        }
        __atomic_store_n(&sFightMap[player], action == FIGHT_COUNT ? map : FIGHT_NORMAL, __ATOMIC_RELAXED);
    }
}

static void fight_save(int player, uint64_t map) {
    int part;

    __atomic_store_n(&sFightMap[player], map, __ATOMIC_RELAXED);
    for (part = 0; part < 3; part++) {
        Port_SettingSave(kFightParts[player][part], (map >> (20 * part)) & 0xFFFFF);
    }
}

int Pad_FightButton(int player, int action) {
    return fight_button(__atomic_load_n(&sFightMap[player], __ATOMIC_RELAXED), action);
}

void Pad_FightSwap(int player, int action, int button) {
    uint64_t map = __atomic_load_n(&sFightMap[player], __ATOMIC_RELAXED);
    uint64_t changed = fight_button(map, action) ^ button;
    int other;

    if (changed == 0) {
        return;
    }
    for (other = 0; other < FIGHT_COUNT; other++) {
        if (fight_button(map, other) == button) {
            fight_save(player, map ^ (changed << (4 * action)) ^ (changed << (4 * other)));
            return;
        }
    }
}

void Pad_FightReset(int player) { fight_save(player, FIGHT_NORMAL); }

int Pad_FightInput(void) {
    const BattleWork *work = Battle_GetWork();

    if (!work->running || gBtlSeq == NULL || !BtlSeq_IsFighting() || BattleReplay_IsActive() ||
        (work->flags & (BATTLE_FLAG_DEMO | BATTLE_FLAG_PAUSE | BATTLE_FLAG_LOADING | BATTLE_FLAG_RESTART))) {
        return 0;
    }
    /* Online only the owner of the pause menu uses it. The other pad still fights. */
    return !(work->flags & BATTLE_FLAG_PAUSE_MENU) ||
           (Port_NetActive() && BtlPause_GetMenuPad() != Port_NetMe());
}

static unsigned pad_buttons(const unsigned char *data) { return (unsigned)(data[1] << 8 | data[0]) ^ 0xFFFF; }

/* Pad_Update (src/sys/pad.c) tests the dominant axis after the game's deadzone.
   A raw offset greater than 50 + 77.5 / 2 means the resulting axis is past 0.5. */
static int fight_stick(const unsigned char *data) {
    int x = data[2] * 2 - 255, y = data[3] * 2 - 255, axis = abs(x) > abs(y) ? x : y;

    if (abs(axis) <= (255 + 2 * PAD_STICK_DEADZONE) / 2) {
        return -1;
    }
    return abs(x) > abs(y) ? (x < 0 ? FIGHT_RS_LEFT : FIGHT_RS_RIGHT) : (y < 0 ? FIGHT_RS_UP : FIGHT_RS_DOWN);
}

int Pad_FightCapture(const unsigned char *data) {
    unsigned buttons = pad_buttons(data);
    int stick = fight_stick(data), i;

    if (buttons == 0) {
        return stick + 1;
    }
    if (stick >= 0 || (buttons & (buttons - 1))) {
        return -1;
    }
    for (i = 0; i < FIGHT_RS_UP; i++) {
        if (buttons == kFightInput[i].bit) {
            return i + 1;
        }
    }
    return -1;
}

static void fight_remap(int socket, unsigned char *data) {
    uint64_t map = __atomic_load_n(&sFightMap[socket], __ATOMIC_RELAXED);
    unsigned buttons, out;
    unsigned char pressure[8];
    int action, stick, to = -1, strength = 255;
    static const unsigned char kAxis[] = {3, 3, 2, 2};

    if (map == FIGHT_NORMAL) {
        return;
    }
    buttons = pad_buttons(data);
    out = buttons & (PAD_START | PAD_UP | PAD_RIGHT | PAD_DOWN | PAD_LEFT);
    stick = fight_stick(data);
    memcpy(pressure, data + 10, sizeof(pressure));
    for (action = 0; action < FIGHT_COUNT; action++) {
        int from = fight_button(map, action);
        int down = from >= FIGHT_RS_UP ? from == stick : (buttons & kFightInput[from].bit) != 0;

        if (action < FIGHT_RS_UP) {
            int dest = kFightInput[action].pressure, source = kFightInput[from].pressure;
            if (down) {
                out |= kFightInput[action].bit;
            }
            if (dest) {
                data[dest] = source ? pressure[source - 10] : down ? 255 : 0;
            }
        } else if (down && (to < 0 || from == stick)) {
            /* The frame carries one stick vector. Give a real tilt priority if two inputs ask for it. */
            to = action;
            if (from == stick) {
                int value = data[kAxis[from - FIGHT_RS_UP]];
                strength = from == FIGHT_RS_UP || from == FIGHT_RS_LEFT ? 255 - value : value;
            }
        }
    }
    data[0] = (unsigned char)~out;
    data[1] = (unsigned char)~(out >> 8);
    if (to != stick) {
        data[2] = data[3] = 0x80;
        if (to >= 0) {
            data[kAxis[to - FIGHT_RS_UP]] = to == FIGHT_RS_UP || to == FIGHT_RS_LEFT ? 255 - strength : strength;
        }
    }
}

static void pad_idle(unsigned char *data) {
    memset(data, 0, 18);
    data[0] = 0xFF; data[1] = 0xFF;
    data[2] = data[3] = data[4] = data[5] = 0x80;
}

/* test_pads=1: a run with nobody at the controllers. Both are there and say what USRDIR/test_pads.txt has, a step a
   line: "first last port buttons sticks", from one blank of the game (gPortVBlanks) to another, the buttons as the
   PAD_ bits of include/sys/pad.h and the sticks as the frame's four bytes (80808080 at rest), both in hex. What the
   game asks of the motors goes to the log. */
#define STEPS_MAX 64
static struct { unsigned first, last, port, buttons, sticks; } sStep[STEPS_MAX];
static int sSteps = -1; /* -1 not read yet */
static int sScripted;

static int pads_scripted(void) {
    if (sSteps < 0) {
        FILE *f = Port_Setting("test_pads", 0) ? fopen(Port_GamePath("test_pads.txt"), "r") : NULL;
        sSteps = 0;
        if (f != NULL) {
            sScripted = 1;
            while (sSteps < STEPS_MAX && fscanf(f, "%u %u %u %x %x", &sStep[sSteps].first, &sStep[sSteps].last,
                                                &sStep[sSteps].port, &sStep[sSteps].buttons, &sStep[sSteps].sticks) == 5) {
                sSteps++;
            }
            fclose(f);
        }
    }
    return sScripted;
}

static void pad_script(unsigned port, unsigned char *data) {
    extern unsigned gPortVBlanks; /* plat_stub.c */
    int i, k;

    pad_idle(data);
    for (i = 0; i < sSteps; i++) {
        if (sStep[i].port == port && gPortVBlanks >= sStep[i].first && gPortVBlanks <= sStep[i].last) {
            data[0] &= (unsigned char)~sStep[i].buttons;
            data[1] &= (unsigned char)~(sStep[i].buttons >> 8);
            for (k = 0; k < 4; k++) {
                data[2 + k] = (unsigned char)(sStep[i].sticks >> (24 - 8 * k));
            }
        }
    }
}

void Port_PadVibrate(int socket, int small, int large);
static void motors_off(void) {
    int i;
    for (i = 0; i < PD_PORTS; i++) {
        Port_PadVibrate(i, 0, 0);
    }
}

static int pads_on(void) {
    if (sPadOn != 0) {
        return sPadOn > 0;
    }
    if (ioPadInit(PD_PORTS) != 0) {
        sPadOn = -1;
        return 0;
    }
    sPadOn = 1;
    atexit(motors_off);
    return 1;
}

/* Whether the port has a controller (scePad2GetState): without one the game says so, stops the fight it was in and
   does not offer "1P vs 2P". A run that presses the buttons itself (test_autopilot) needs none in the first port, and
   the fights that compare builds (test_bench) none at all. */
int Port_PadConnected(int socket) {
    padInfo2 info;

    if (pads_scripted() || (socket == 0 && Port_Setting("test_autopilot", 0)) || Port_Setting("test_bench", 0)) {
        return 1;
    }
    if (!pads_on() || socket < 0 || socket >= PD_PORTS) {
        return 0;
    }
    if (ioPadGetInfo2(&info) != 0 || (info.port_status[socket] & 1) == 0) {
        sKnown &= ~(1u << socket); /* (it is set up again when it comes back) */
        return 0;
    }
    return 1;
}

/* One pad's reading, as the 18-byte frame. Returns 0 when the pad is not attached. */
static int pad_read(int socket, unsigned char *data) {
    padInfo2 info;
    padData d;

    if (socket < 0 || socket >= PD_PORTS) {
        return 0;
    }
    if (pads_scripted()) {
        pad_script((unsigned)socket, data);
        return 18;
    }
    if (!pads_on()) {
        return 0;
    }
    if (ioPadGetInfo2(&info) != 0 || (info.port_status[socket] & 1) == 0) {
        sKnown &= ~(1u << socket);
        return 0; /* plat_stub.c marks the pad idle */
    }
    if (!(sKnown & (1u << socket))) {
        sKnown |= 1u << socket;
        Panel_PadReset(socket);
        ioPadClearBuf(socket);                 /* drop what was in the buffer before the pad connected */
        ioPadSetPortSetting(socket, PAD_SETTINGS_PRESS_ON); /* the frame has the pressure */
        sSmallMotor[socket] = sLargeMotor[socket] = 0; /* a new motor starts still */
        pad_idle(sLast[socket]);               /* until the pad reports its first real frame */
    }
    if (info.info & 1) {
        /* The console's own menu is up and takes the controllers: nothing of them is for the game, and what was held
           when it opened is not held any more. */
        pad_idle(sLast[socket]);
        memcpy(data, sLast[socket], 18);
        return 18;
    }
    memset(&d, 0, sizeof(d));
    if (ioPadGetData(socket, &d) != 0) {
        sKnown &= ~(1u << socket); /* gone or failing: idle again */
        return 0;
    }
    if (d.len == 0) {
        /* No new input: the frame is still the last one the pad reported. */
        memcpy(data, sLast[socket], 18);
        return 18;
    }
    {
        const unsigned char *in = (const unsigned char *)&d;
        int i;
        data[0] = (unsigned char)~in[9];
        data[1] = (unsigned char)~in[11];
        for (i = 0; i < 4; i++) {
            data[2 + i] = in[13 + i * 2];
        }
        for (i = 0; i < 12; i++) {
            data[6 + i] = in[21 + i * 2];
        }
    }
    memcpy(sLast[socket], data, 18);
    return 18;
}

/* The PC's round deadzone for each stick (gs_input.c). */
static void pad_sticks(int socket, unsigned char *data) {
    static const char *const kDead[PD_PORTS][2] = {{"deadzone_p1_rs", "deadzone_p1_ls"}, {"deadzone_p2_rs", "deadzone_p2_ls"}};
    int i;

    for (i = 0; i < 2; i++) { /* the right one's bytes are first */
        unsigned char *stick = data + 2 + 2 * i;
        int dead = range(Port_Setting(kDead[socket][i], -1), -1, 90);

        if (dead >= 0) {
            stick_bytes(dead, (stick[0] - 0x80) * 258, (stick[1] - 0x80) * 258, stick, stick + 1); /* 0x80 is the rest */
        }
    }
}

static void pad_clash(int socket, unsigned char *data) {
    unsigned buttons = pad_buttons(data), was = buttons;

    clash_square(socket, &buttons, data + 4, data + 5);
    if (buttons != was) {
        data[1] |= B_SQUARE >> 8;
        data[13] = 0; /* its pressure */
    }
}

int Port_PadRead(int socket, unsigned char *data) {
    int there = pad_read(socket, data);

    if (there) {
        Panel_Pad(socket, data);
        pad_sticks(socket, data);
        if (Pad_FightInput()) {
            fight_remap(socket, data);
            pad_clash(socket, data);
        }
    }
    return there;
}

/* The game's motor command (plat_stub.c's sceVibSetActParam): small = the small motor's on/off,
   large = the large motor's power, 0..127. The controls are sent as they change, not every frame. */
void Port_PadVibrate(int socket, int small, int large) {
    static const char *const kStrength[PD_PORTS] = {"vibration_p1_strength", "vibration_p2_strength"};
    padActParam act;
    int strength;

    if (socket < 0 || socket >= PD_PORTS || !(sScripted || (sKnown & (1u << socket)))) {
        return;
    }
    strength = range(Port_Setting(kStrength[socket], 100), 0, 100);
    small = strength != 0 && small != 0; /* that motor has no strengths */
    large = large * strength / 100;
    if ((small != 0) == (sSmallMotor[socket] != 0) && large == sLargeMotor[socket]) {
        return;
    }
    sSmallMotor[socket] = small;
    sLargeMotor[socket] = large;
    memset(&act, 0, sizeof(act));
    act.small_motor = (u8)(small != 0);
    act.large_motor = (u8)(large * 255 / 127);
    if (sScripted) {
        fprintf(stderr, "bt3: pad %d motors: small %d, large %d of 255\n", socket, act.small_motor, act.large_motor);
        return;
    }
    ioPadSetActDirect((u32)socket, &act);
}
