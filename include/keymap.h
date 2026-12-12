#pragma once

#include <stdbool.h>
#include <stdint.h>

/* Internal input events, outside printable ASCII and the editing keys. */
#define KEYMAP_UP     '\x11'
#define KEYMAP_DOWN   '\x12'
#define KEYMAP_LEFT   '\x13'
#define KEYMAP_RIGHT  '\x14'
#define KEYMAP_HOME   '\x15'
#define KEYMAP_END    '\x16'
#define KEYMAP_DELETE '\x17'

/* Per-keyboard modifier state for PS/2 scancode set 1. */
struct keymap_state {
    bool left_shift;
    bool right_shift;
    bool caps_lock;
    bool extended_scancode;
};

/* Translate a scancode into an ASCII character, a KEYMAP event, or zero for a modifier,
 * release, or unsupported extended key event. No hardware I/O is performed. */
char keymap_decode(struct keymap_state *state, uint8_t scancode);
