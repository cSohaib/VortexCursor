#include "config.h"
#include "cursor_state.h"
#include "keynames.h"
#include "shortcut.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int g_failures = 0;

#define ASSERT_TRUE(cond)                                                     \
    do {                                                                      \
        if (!(cond)) {                                                        \
            fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);   \
            g_failures++;                                                     \
        }                                                                     \
    } while (0)

#define ASSERT_EQ_INT(a, b)                                                   \
    do {                                                                      \
        long long _a = (long long)(a);                                        \
        long long _b = (long long)(b);                                        \
        if (_a != _b) {                                                       \
            fprintf(stderr, "FAIL %s:%d: expected %lld, got %lld (%s)\n",     \
                    __FILE__, __LINE__, _b, _a, #a);                          \
            g_failures++;                                                     \
        }                                                                     \
    } while (0)

#define ASSERT_EQ_DBL(a, b, eps)                                              \
    do {                                                                      \
        double _a = (double)(a);                                              \
        double _b = (double)(b);                                              \
        if (fabs(_a - _b) > (eps)) {                                          \
            fprintf(stderr, "FAIL %s:%d: expected %.6f, got %.6f (%s)\n",     \
                    __FILE__, __LINE__, _b, _a, #a);                          \
            g_failures++;                                                     \
        }                                                                     \
    } while (0)

static void test_infinite_negative_space(void) {
    vortex_cursor_t c;
    vortex_cursor_init(&c, 1920, 1080, 1.0);

    ASSERT_EQ_INT(c.screen_x, 960);
    ASSERT_EQ_INT(c.screen_y, 540);
    ASSERT_TRUE(!vortex_cursor_is_out_of_bounds(&c));

    /* Move to top-left corner */
    vortex_move_result_t r = vortex_cursor_move(&c, -960, -540);
    ASSERT_EQ_INT(r.screen_x, 0);
    ASSERT_EQ_INT(r.screen_y, 0);
    ASSERT_TRUE(!r.out_of_bounds);

    /* Keep moving left by 50,000 counts (e.g. ~1 meter past the edge) */
    r = vortex_cursor_move(&c, -50000, -25000);
    ASSERT_EQ_INT(r.screen_x, 0);
    ASSERT_EQ_INT(r.screen_y, 0);
    ASSERT_TRUE(!r.screen_moved);
    ASSERT_TRUE(r.out_of_bounds);
    ASSERT_EQ_DBL(c.virtual_x, -50000.0, 1e-6);
    ASSERT_EQ_DBL(c.virtual_y, -25000.0, 1e-6);

    /* Move back halfway: cursor must STILL stay at (0, 0) */
    r = vortex_cursor_move(&c, 25000, 10000);
    ASSERT_EQ_INT(r.screen_x, 0);
    ASSERT_EQ_INT(r.screen_y, 0);
    ASSERT_TRUE(!r.screen_moved);
    ASSERT_TRUE(r.out_of_bounds);
    ASSERT_EQ_DBL(c.virtual_x, -25000.0, 1e-6);
    ASSERT_EQ_DBL(c.virtual_y, -15000.0, 1e-6);

    /* Move back to exactly (0, 0): still at edge, now in bounds */
    r = vortex_cursor_move(&c, 25000, 15000);
    ASSERT_EQ_INT(r.screen_x, 0);
    ASSERT_EQ_INT(r.screen_y, 0);
    ASSERT_TRUE(!r.out_of_bounds);

    /* Next move enters visible screen immediately */
    r = vortex_cursor_move(&c, 120, 80);
    ASSERT_EQ_INT(r.screen_x, 120);
    ASSERT_EQ_INT(r.screen_y, 80);
    ASSERT_EQ_INT(r.delta_x, 120);
    ASSERT_EQ_INT(r.delta_y, 80);
    ASSERT_TRUE(r.screen_moved);
    ASSERT_TRUE(!r.out_of_bounds);
}

static void test_infinite_positive_space_and_recalibrate(void) {
    vortex_cursor_t c;
    vortex_cursor_init(&c, 1280, 720, 1.0);

    /* Overshoot bottom-right corner by 100,000 counts */
    vortex_move_result_t r = vortex_cursor_move(&c, 100640, 100360);
    ASSERT_EQ_INT(r.screen_x, 1279);
    ASSERT_EQ_INT(r.screen_y, 719);
    ASSERT_TRUE(r.out_of_bounds);
    ASSERT_EQ_DBL(c.virtual_x, 101280.0, 1e-6);
    ASSERT_EQ_DBL(c.virtual_y, 100720.0, 1e-6);

    /* Recalibrate snaps back to exact center and clears out-of-bounds offset */
    r = vortex_cursor_recalibrate(&c);
    ASSERT_EQ_INT(r.screen_x, 640);
    ASSERT_EQ_INT(r.screen_y, 360);
    ASSERT_TRUE(!r.out_of_bounds);
    ASSERT_EQ_DBL(c.virtual_x, 640.0, 1e-6);
    ASSERT_EQ_DBL(c.virtual_y, 360.0, 1e-6);

    /* Moving immediately after recalibration works from center */
    r = vortex_cursor_move(&c, 10, -20);
    ASSERT_EQ_INT(r.screen_x, 650);
    ASSERT_EQ_INT(r.screen_y, 340);
}

static void test_sensitivity_and_resize(void) {
    vortex_cursor_t c;
    vortex_cursor_init(&c, 1000, 1000, 0.5);

    vortex_move_result_t r = vortex_cursor_move(&c, 10, -20);
    ASSERT_EQ_INT(r.screen_x, 505);
    ASSERT_EQ_INT(r.screen_y, 490);

    vortex_cursor_resize(&c, 400, 400);
    ASSERT_EQ_INT(c.screen_x, 399);
    ASSERT_EQ_INT(c.screen_y, 399);
    ASSERT_TRUE(vortex_cursor_is_out_of_bounds(&c));
}

static void test_shortcut_parsing_and_matching(void) {
    vortex_shortcut_t sc;
    char err[128] = {0};

    ASSERT_EQ_INT(vortex_shortcut_parse("CTRL+ALT+R", &sc, err, sizeof(err)), 0);
    ASSERT_EQ_INT(sc.modifiers, VORTEX_MOD_CTRL | VORTEX_MOD_ALT);
    ASSERT_EQ_INT(sc.key_count, 1);
    ASSERT_EQ_INT(sc.keys[0], KEY_R);
    ASSERT_TRUE(strcmp(sc.label, "CTRL+ALT+R") == 0);

    /* Test rising edge trigger with RIGHTCTRL + LEFTALT + R */
    vortex_keystate_t ks;
    vortex_keystate_init(&ks);

    ASSERT_TRUE(!vortex_keystate_update(&ks, &sc, KEY_RIGHTCTRL, 1));
    ASSERT_TRUE(!vortex_keystate_update(&ks, &sc, KEY_LEFTALT, 1));
    ASSERT_TRUE(vortex_keystate_update(&ks, &sc, KEY_R, 1));
    /* Autorepeat must not re-trigger */
    ASSERT_TRUE(!vortex_keystate_update(&ks, &sc, KEY_R, 2));
    /* Release R and press again -> triggers again */
    ASSERT_TRUE(!vortex_keystate_update(&ks, &sc, KEY_R, 0));
    ASSERT_TRUE(vortex_keystate_update(&ks, &sc, KEY_R, 1));

    /* Single mouse button shortcut */
    ASSERT_EQ_INT(vortex_shortcut_parse("BTN_SIDE", &sc, err, sizeof(err)), 0);
    ASSERT_EQ_INT(sc.modifiers, 0);
    ASSERT_EQ_INT(sc.key_count, 1);
    ASSERT_EQ_INT(sc.keys[0], BTN_SIDE);

    /* Case-insensitive with KEY_ prefix */
    ASSERT_EQ_INT(vortex_shortcut_parse("super + shift + key_home", &sc, err,
                                        sizeof(err)),
                  0);
    ASSERT_TRUE(strcmp(sc.label, "SHIFT+SUPER+HOME") == 0);

    /* KEY_COMPOSE (127) and raw numeric codes (CODE_*, bare >= 10) */
    ASSERT_EQ_INT(vortex_shortcut_parse("COMPOSE", &sc, err, sizeof(err)), 0);
    ASSERT_EQ_INT(sc.keys[0], KEY_COMPOSE);
    ASSERT_TRUE(strcmp(sc.label, "COMPOSE") == 0);

    ASSERT_EQ_INT(vortex_shortcut_parse("127", &sc, err, sizeof(err)), 0);
    ASSERT_EQ_INT(sc.keys[0], 127);

    ASSERT_EQ_INT(vortex_shortcut_parse("CTRL+CODE_240", &sc, err, sizeof(err)),
                  0);
    ASSERT_EQ_INT(sc.modifiers, VORTEX_MOD_CTRL);
    ASSERT_EQ_INT(sc.keys[0], 240);
    ASSERT_TRUE(strcmp(sc.label, "CTRL+CODE_240") == 0);

    /* Digit key '1' must still map to KEY_1 (code 2), not raw code 1 */
    ASSERT_EQ_INT(vortex_shortcut_parse("CTRL+1", &sc, err, sizeof(err)), 0);
    ASSERT_EQ_INT(sc.keys[0], KEY_1);

    /* Invalid shortcut must fail */
    ASSERT_EQ_INT(vortex_shortcut_parse("CTRL+NOT_A_KEY", &sc, err, sizeof(err)),
                  -1);
    ASSERT_EQ_INT(vortex_shortcut_parse("", &sc, err, sizeof(err)), -1);
}

static void test_config_parser(void) {
    vortex_config_t cfg;
    vortex_config_init_defaults(&cfg);

    const char *sample =
        "# Sample config\n"
        "recalibrate_shortcut = SUPER+F12\n"
        "screen_width = 1920\n"
        "screen_height = 1080\n"
        "sensitivity = 1.5\n"
        "mode = relative\n"
        "pass_buttons_offscreen = false\n"
        "mouse_device = /dev/input/event3\n"
        "verbose = true\n";

    char err[256] = {0};
    ASSERT_EQ_INT(vortex_config_parse_string(sample, &cfg, err, sizeof(err)), 0);
    ASSERT_TRUE(strcmp(cfg.recalibrate_shortcut.label, "SUPER+F12") == 0);
    ASSERT_EQ_INT(cfg.screen_width, 1920);
    ASSERT_EQ_INT(cfg.screen_height, 1080);
    ASSERT_EQ_DBL(cfg.sensitivity, 1.5, 1e-6);
    ASSERT_EQ_INT(cfg.mode, VORTEX_MODE_RELATIVE);
    ASSERT_TRUE(!cfg.pass_buttons_offscreen);
    ASSERT_TRUE(strcmp(cfg.mouse_device, "/dev/input/event3") == 0);
    ASSERT_TRUE(cfg.verbose);

    /* Invalid key must fail */
    ASSERT_EQ_INT(vortex_config_parse_string("unknown_opt = 1\n", &cfg,
                                             err, sizeof(err)),
                  -1);
}

int main(void) {
    test_infinite_negative_space();
    test_infinite_positive_space_and_recalibrate();
    test_sensitivity_and_resize();
    test_shortcut_parsing_and_matching();
    test_config_parser();

    if (g_failures > 0) {
        fprintf(stderr, "\n%d test assertion(s) failed.\n", g_failures);
        return 1;
    }

    printf("All VortexCursor unit tests passed!\n");
    return 0;
}
