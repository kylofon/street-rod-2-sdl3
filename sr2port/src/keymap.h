#pragma once
/* PORT: key bindings (keymap.c; the launcher's Game settings > Key bindings). Not in the original, which
 * has fixed keys.
 * A key is an XT set-1 make code as host.c sends it, KEYMAP_GREY = sent after an E0 prefix. The game
 * reads no Shift / Ctrl / Alt combinations, so a key is a single physical key (Ctrl and the Shift and
 * Alt keys can be keys of their own). */
#include "types.h"

#define KEYMAP_GREY 0x0100

/* main.c --keys "name=code,...": the actions not on their default keys (code 0 = no key). False if the
 * list can't be read. Without --keys every key reaches the game as it is. */
bool keymap_parse(const char *spec);
/* Gives action `name` the key `code` (0 = none); false for an unknown name or a bad code. */
bool keymap_bind(const char *name, u16 code);
/* host.c key_event: key x went down / up. Returns -1 to send x as it is, or the number of keys put in
 * out[] (at most 2; 0x80 = break, KEYMAP_GREY = E0 prefix) to send instead. */
int keymap_map(u16 x, bool down, u16 *out);
void keymap_focus_lost(void);          /* host.c: every key counts as up */
void keymap_driving(bool on);          /* timer.c race_isr_enter / race_isr_leave: the car is driven */
void keymap_typing(bool on);           /* kbd.c text mode on / off: a name is typed */
