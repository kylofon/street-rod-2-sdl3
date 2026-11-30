/* PORT: key bindings (the launcher's Game settings > Key bindings); not in the original, which has fixed
 * keys.
 *
 * Keys are XT set-1 make codes as host.c sends them (KEYMAP_GREY = sent after an E0 prefix). A key bound
 * to an action is sent to the game as the action's own key, so the original code sees its original
 * keys. A key the game takes for the default key of an action bound elsewhere is dropped: the game
 * ignores the E0 prefix, so Up and keypad 8, or the two Ctrl keys, are one key to it. Every other key
 * goes through as it is.
 *
 * The driving keys are remapped only while the car is driven (race_isr is the tick handler: races, the
 * drive through town); in the garage and the menus the arrows and Space move the pointer and click as
 * always. The music and sound keys are remapped everywhere but while a name is typed. Without --keys
 * nothing is remapped. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "keymap.h"

#define GREY KEYMAP_GREY

enum { DRIVING, GAME };

/* The launcher's list (launcher/keys.cpp): the same names and defaults. */
typedef struct {
    const char *name;
    u16 def;          /* the key it has by default, also what the game is sent */
    u8 scope;         /* DRIVING, GAME */
    u16 key;          /* the key it has now (0 = none) */
} Action;

static Action actions[] = {
    { "gas",         GREY | 0x48, DRIVING, 0 },
    { "brake",       GREY | 0x50, DRIVING, 0 },
    { "steer_left",  GREY | 0x4B, DRIVING, 0 },
    { "steer_right", GREY | 0x4D, DRIVING, 0 },
    { "shift",       0x39,        DRIVING, 0 },     /* Space: the click, a shift in a race */
    { "shift_up",    0x1E,        DRIVING, 0 },     /* A: the port's shift up (kbd.c) */
    { "shift_down",  0x2C,        DRIVING, 0 },     /* Z: the port's shift down */
    { "music",       0x32,        GAME,    0 },     /* M: the juke box */
    { "sound",       0x1D,        GAME,    0 },     /* Ctrl */
};
#define NACTIONS ((int)(sizeof actions / sizeof actions[0]))

static bool active;            /* --keys given */
static bool driving, typing;
/* per physical key (x & 0x1FF) while it is down: the game key sent for it, PASS = the key itself,
 * DROP = nothing; NONE = up */
#define NONE 0xFFFF
#define PASS 0xFFFE
#define DROP 0
static u16 sent[0x200];

static void init_once(void)
{
    static bool done;
    if (done) return;
    done = true;
    for (int i = 0; i < NACTIONS; i++) actions[i].key = actions[i].def;
    for (int i = 0; i < 0x200; i++) sent[i] = NONE;
}

bool keymap_bind(const char *name, u16 code)
{
    init_once();
    if (code & ~(u16)(GREY | 0x7F)) return false;
    for (int i = 0; i < NACTIONS; i++)
        if (!strcmp(actions[i].name, name)) {
            actions[i].key = code;
            active = true;
            return true;
        }
    return false;
}

bool keymap_parse(const char *spec)
{
    char buf[1024];
    snprintf(buf, sizeof buf, "%s", spec);
    for (char *item = strtok(buf, ","); item; item = strtok(NULL, ",")) {
        char *eq = strchr(item, '=');
        if (!eq) return false;
        *eq = 0;
        char *end;
        unsigned long code = strtoul(eq + 1, &end, 0);
        if (end == eq + 1 || *end || code > 0xFFFF || !keymap_bind(item, (u16)code)) return false;
    }
    return true;
}

static bool in_scope(const Action *a)
{
    return !typing && (a->scope == GAME || driving);
}

int keymap_map(u16 x, bool down, u16 *out)
{
    if (!active) return -1;
    u16 *s = &sent[x & 0x1FF];
    if (!down) {                                   /* the key goes up: as it went down */
        u16 was = *s;
        *s = NONE;
        if (was == NONE || was == PASS) return -1;
        if (was == DROP) return 0;
        out[0] = (u16)(was | 0x80);
        return 1;
    }
    if (*s == PASS) return -1;                     /* typematic repeat */
    if (*s == DROP) return 0;
    if (*s != NONE) { out[0] = *s; return 1; }
    for (int i = 0; i < NACTIONS; i++)
        if (actions[i].key == x && in_scope(&actions[i])) {
            *s = actions[i].def;
            out[0] = *s;
            return 1;
        }
    for (int i = 0; i < NACTIONS; i++)
        if ((actions[i].def & 0x7F) == (x & 0x7F) && actions[i].key != actions[i].def && in_scope(&actions[i])) {
            *s = DROP;                             /* its action moved to another key */
            return 0;
        }
    *s = PASS;
    return -1;
}

void keymap_focus_lost(void)
{
    for (int i = 0; i < 0x200; i++) sent[i] = NONE;
}

void keymap_driving(bool on) { driving = on; }
void keymap_typing(bool on) { typing = on; }
