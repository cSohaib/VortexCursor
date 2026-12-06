#ifndef VORTEX_CURSOR_STATE_H
#define VORTEX_CURSOR_STATE_H

#include <stdbool.h>
#include <stdint.h>

typedef struct {
    /* Screen bounds: visible area is [0, width - 1] x [0, height - 1] */
    int32_t width;
    int32_t height;

    /* Unbounded virtual coordinates (can be negative or exceed width/height) */
    double virtual_x;
    double virtual_y;

    /* Clamped on-screen coordinates derived from virtual coordinates */
    int32_t screen_x;
    int32_t screen_y;

    /* Multiplier applied to raw mouse deltas */
    double sensitivity;
} vortex_cursor_t;

typedef struct {
    /* New clamped on-screen coordinates (used in absolute mode) */
    int32_t screen_x;
    int32_t screen_y;

    /* Change in clamped on-screen coordinates (used in relative mode) */
    int32_t delta_x;
    int32_t delta_y;

    /* True if the visible on-screen position changed */
    bool screen_moved;

    /* True if virtual coordinates are currently outside visible screen bounds */
    bool out_of_bounds;
} vortex_move_result_t;

/* Initialize cursor state at the center of the screen. */
void vortex_cursor_init(vortex_cursor_t *cursor, int32_t width, int32_t height,
                        double sensitivity);

/*
 * Apply raw mouse movement (dx, dy) in infinite virtual space.
 * Virtual coordinates are never clamped; on-screen coordinates are clamped
 * to [0, width - 1] x [0, height - 1].
 */
vortex_move_result_t vortex_cursor_move(vortex_cursor_t *cursor, int32_t dx,
                                        int32_t dy);

/*
 * Recalibrate the cursor to the exact center of the screen, discarding any
 * accumulated out-of-bounds offset.
 */
vortex_move_result_t vortex_cursor_recalibrate(vortex_cursor_t *cursor);

/* Update screen dimensions (e.g., on config reload) without losing position. */
void vortex_cursor_resize(vortex_cursor_t *cursor, int32_t width,
                          int32_t height);

/* Returns true if the virtual cursor is outside [0, width - 1] x [0, height - 1]. */
bool vortex_cursor_is_out_of_bounds(const vortex_cursor_t *cursor);

#endif /* VORTEX_CURSOR_STATE_H */
