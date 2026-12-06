#ifndef VORTEX_CONFIG_H
#define VORTEX_CONFIG_H

#include "shortcut.h"
#include "vortex.h"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct {
    /* Screen dimensions in pixels; 0 means auto-detect via DRM/fbdev */
    int32_t screen_width;
    int32_t screen_height;

    /* Pointer movement multiplier (default 1.0) */
    double sensitivity;

    /* Output mode: absolute (default, drift-free) or relative */
    vortex_mode_t mode;

    /* Shortcut that resets virtual cursor to center of screen */
    vortex_shortcut_t recalibrate_shortcut;

    /* Whether mouse clicks/scrolls are forwarded while virtual cursor is off-screen */
    bool pass_buttons_offscreen;

    /* Optional explicit device paths (empty string = auto-detect all) */
    char mouse_device[256];
    char keyboard_device[256];

    /* Verbose logging */
    bool verbose;
} vortex_config_t;

/* Populate config with sensible defaults. */
void vortex_config_init_defaults(vortex_config_t *cfg);

/*
 * Load configuration from an INI-style file.
 * Missing keys keep their default values.
 * Returns 0 on success, -1 on error (with message in errbuf if non-NULL).
 */
int vortex_config_load(const char *path, vortex_config_t *cfg,
                       char *errbuf, size_t errbuf_len);

/*
 * Parse configuration from an in-memory string (used by loader and unit tests).
 */
int vortex_config_parse_string(const char *content, vortex_config_t *cfg,
                               char *errbuf, size_t errbuf_len);

#endif /* VORTEX_CONFIG_H */
