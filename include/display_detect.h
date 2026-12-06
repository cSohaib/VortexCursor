#ifndef VORTEX_DISPLAY_DETECT_H
#define VORTEX_DISPLAY_DETECT_H

#include <stdint.h>

/*
 * Auto-detect primary display resolution on Linux/Raspberry Pi via DRM
 * (/sys/class/drm) or framebuffer (/sys/class/graphics/fb0/virtual_size).
 * Returns 0 on success, -1 if detection fails.
 */
int vortex_detect_display_resolution(int32_t *out_width, int32_t *out_height);

#endif /* VORTEX_DISPLAY_DETECT_H */
