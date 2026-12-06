#include "cursor_state.h"

#include <math.h>

static int32_t clamp_i32(double val, int32_t lo, int32_t hi) {
    if (val <= (double)lo) {
        return lo;
    }
    if (val >= (double)hi) {
        return hi;
    }
    return (int32_t)llround(val);
}

void vortex_cursor_init(vortex_cursor_t *cursor, int32_t width, int32_t height,
                        double sensitivity) {
    if (width < 1) {
        width = 1;
    }
    if (height < 1) {
        height = 1;
    }
    if (sensitivity <= 0.0 || isnan(sensitivity) || isinf(sensitivity)) {
        sensitivity = 1.0;
    }

    cursor->width = width;
    cursor->height = height;
    cursor->sensitivity = sensitivity;

    cursor->screen_x = width / 2;
    cursor->screen_y = height / 2;
    cursor->virtual_x = (double)cursor->screen_x;
    cursor->virtual_y = (double)cursor->screen_y;
}

bool vortex_cursor_is_out_of_bounds(const vortex_cursor_t *cursor) {
    double max_x = (double)(cursor->width - 1);
    double max_y = (double)(cursor->height - 1);
    return (cursor->virtual_x < 0.0 || cursor->virtual_x > max_x ||
            cursor->virtual_y < 0.0 || cursor->virtual_y > max_y);
}

vortex_move_result_t vortex_cursor_move(vortex_cursor_t *cursor, int32_t dx,
                                        int32_t dy) {
    int32_t prev_x = cursor->screen_x;
    int32_t prev_y = cursor->screen_y;

    /* Accumulate unbounded movement in infinite virtual space */
    cursor->virtual_x += (double)dx * cursor->sensitivity;
    cursor->virtual_y += (double)dy * cursor->sensitivity;

    /* Clamp visible coordinates to [0, width - 1] x [0, height - 1] */
    int32_t new_x = clamp_i32(cursor->virtual_x, 0, cursor->width - 1);
    int32_t new_y = clamp_i32(cursor->virtual_y, 0, cursor->height - 1);

    cursor->screen_x = new_x;
    cursor->screen_y = new_y;

    vortex_move_result_t res;
    res.screen_x = new_x;
    res.screen_y = new_y;
    res.delta_x = new_x - prev_x;
    res.delta_y = new_y - prev_y;
    res.screen_moved = (res.delta_x != 0 || res.delta_y != 0);
    res.out_of_bounds = vortex_cursor_is_out_of_bounds(cursor);
    return res;
}

vortex_move_result_t vortex_cursor_recalibrate(vortex_cursor_t *cursor) {
    int32_t prev_x = cursor->screen_x;
    int32_t prev_y = cursor->screen_y;

    int32_t cx = cursor->width / 2;
    int32_t cy = cursor->height / 2;

    cursor->virtual_x = (double)cx;
    cursor->virtual_y = (double)cy;
    cursor->screen_x = cx;
    cursor->screen_y = cy;

    vortex_move_result_t res;
    res.screen_x = cx;
    res.screen_y = cy;
    res.delta_x = cx - prev_x;
    res.delta_y = cy - prev_y;
    res.screen_moved = true;
    res.out_of_bounds = false;
    return res;
}

void vortex_cursor_resize(vortex_cursor_t *cursor, int32_t width,
                          int32_t height) {
    if (width < 1) {
        width = 1;
    }
    if (height < 1) {
        height = 1;
    }
    cursor->width = width;
    cursor->height = height;
    cursor->screen_x = clamp_i32(cursor->virtual_x, 0, cursor->width - 1);
    cursor->screen_y = clamp_i32(cursor->virtual_y, 0, cursor->height - 1);
}
