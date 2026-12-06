#ifndef VORTEX_UINPUT_OUTPUT_H
#define VORTEX_UINPUT_OUTPUT_H

#include "vortex.h"
#include <stdint.h>

typedef struct {
    int fd;
    vortex_mode_t mode;
    int32_t width;
    int32_t height;
} vortex_uinput_t;

/* Create and register the virtual pointer device via /dev/uinput. */
int vortex_uinput_init(vortex_uinput_t *ui, vortex_mode_t mode,
                       int32_t width, int32_t height);

/* Destroy and close the virtual pointer device. */
void vortex_uinput_destroy(vortex_uinput_t *ui);

/* Emit absolute pointer coordinates (in VORTEX_MODE_ABSOLUTE). */
int vortex_uinput_emit_abs(vortex_uinput_t *ui, int32_t x, int32_t y);

/* Emit relative pointer motion (in VORTEX_MODE_RELATIVE). */
int vortex_uinput_emit_rel(vortex_uinput_t *ui, int32_t dx, int32_t dy);

/* Recalibrate visible cursor to center (handles both absolute and relative modes). */
int vortex_uinput_recalibrate(vortex_uinput_t *ui, int32_t center_x,
                              int32_t center_y);

/* Forward a mouse button press/release (BTN_LEFT, BTN_RIGHT, etc.). */
int vortex_uinput_emit_button(vortex_uinput_t *ui, uint16_t code,
                              int32_t value);

/* Forward scroll wheel events (REL_WHEEL, REL_HWHEEL, etc.). */
int vortex_uinput_emit_wheel(vortex_uinput_t *ui, uint16_t code,
                             int32_t value);

#endif /* VORTEX_UINPUT_OUTPUT_H */
