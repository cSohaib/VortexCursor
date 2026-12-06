#ifndef VORTEX_SHORTCUT_H
#define VORTEX_SHORTCUT_H

#include "vortex.h"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define VORTEX_MAX_SHORTCUT_KEYS 8

typedef enum {
    VORTEX_MOD_NONE  = 0,
    VORTEX_MOD_CTRL  = 1 << 0,
    VORTEX_MOD_ALT   = 1 << 1,
    VORTEX_MOD_SHIFT = 1 << 2,
    VORTEX_MOD_SUPER = 1 << 3
} vortex_mod_mask_t;

typedef struct {
    /* Generic modifiers (matches either left or right key) */
    uint8_t modifiers;

    /* Exact key/button codes required (in addition to generic modifiers) */
    uint16_t keys[VORTEX_MAX_SHORTCUT_KEYS];
    size_t key_count;

    /* Original normalized string representation */
    char label[128];
} vortex_shortcut_t;

typedef struct {
    /* Bitset of currently pressed EV_KEY codes across all input devices */
    uint8_t pressed[(KEY_MAX + 7) / 8 + 1];

    /* Latched to avoid repeat-firing while the shortcut is held down */
    bool triggered;
} vortex_keystate_t;

/*
 * Parse a shortcut specification like "CTRL+ALT+R", "SUPER+SHIFT+HOME",
 * "F12", or "CTRL+BTN_MIDDLE".
 * Returns 0 on success, -1 on error (with reason written to errbuf if non-NULL).
 */
int vortex_shortcut_parse(const char *spec, vortex_shortcut_t *out,
                          char *errbuf, size_t errbuf_len);

/* Initialize keystate tracker. */
void vortex_keystate_init(vortex_keystate_t *ks);

/*
 * Update keystate with an EV_KEY event (value: 0 = release, 1 = press, 2 = repeat).
 * Returns true on the rising edge when the configured shortcut becomes active.
 */
bool vortex_keystate_update(vortex_keystate_t *ks,
                            const vortex_shortcut_t *shortcut,
                            uint16_t code, int32_t value);

/* Check if the shortcut is currently held. */
bool vortex_shortcut_is_active(const vortex_keystate_t *ks,
                               const vortex_shortcut_t *shortcut);

#endif /* VORTEX_SHORTCUT_H */
