#ifndef VORTEX_KEYNAMES_H
#define VORTEX_KEYNAMES_H

#include <stddef.h>
#include <stdint.h>

/*
 * Convert a human-readable key/button name (e.g. "R", "KEY_R", "F12",
 * "LEFTCTRL", "BTN_MIDDLE", "HOME") to its Linux EV_KEY code.
 * Case-insensitive. Returns -1 if unknown.
 */
int vortex_key_from_name(const char *name);

/*
 * Convert a Linux EV_KEY code to a canonical human-readable name.
 * Returns NULL if unknown.
 */
const char *vortex_key_to_name(uint16_t code);

#endif /* VORTEX_KEYNAMES_H */
