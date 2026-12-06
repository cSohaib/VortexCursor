#ifdef __linux__

#ifndef _POSIX_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#endif

#include "config.h"
#include "cursor_state.h"
#include "display_detect.h"
#include "evdev_input.h"
#include "keynames.h"
#include "shortcut.h"
#include "uinput_output.h"
#include "vortex.h"

#include <errno.h>
#include <getopt.h>
#include <linux/input.h>
#include <poll.h>
#include <signal.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static volatile sig_atomic_t g_running = 1;
static volatile sig_atomic_t g_reload_requested = 0;
static volatile sig_atomic_t g_recalibrate_requested = 0;

static void handle_signal(int sig) {
    if (sig == SIGINT || sig == SIGTERM) {
        g_running = 0;
    } else if (sig == SIGHUP) {
        g_reload_requested = 1;
    } else if (sig == SIGUSR1) {
        g_recalibrate_requested = 1;
    }
}

static void print_usage(const char *prog) {
    printf(
        "VortexCursor %s - Infinite Virtual Space Cursor Daemon for Linux / Raspberry Pi\n"
        "\n"
        "Usage: %s [OPTIONS]\n"
        "\n"
        "Options:\n"
        "  -c, --config <path>   Path to configuration file\n"
        "                        (default: %s)\n"
        "  -v, --verbose         Enable verbose logging (coordinates & events)\n"
        "      --check-config    Validate configuration file and exit\n"
        "      --list-devices    List detected mouse/keyboard devices and exit\n"
        "      --show-keys       Interactively print key/button names as you press them\n"
        "      --version         Print version and exit\n"
        "  -h, --help            Show this help message and exit\n"
        "\n"
        "Signals:\n"
        "  SIGHUP   Reload configuration file live\n"
        "  SIGUSR1  Recalibrate cursor to center of screen immediately\n",
        VORTEX_VERSION, prog, VORTEX_DEFAULT_SYSTEM_CONFIG);
}

static int run_show_keys(void) {
    vortex_input_mgr_t mgr;
    if (vortex_input_init(&mgr, NULL, NULL, false, false) != 0) {
        return 1;
    }

    printf("VortexCursor key inspector — press any key or mouse button "
           "(Ctrl+C to quit):\n");
    fflush(stdout);

    struct pollfd fds[VORTEX_MAX_DEVICES + 1];

    while (g_running) {
        nfds_t nfds = 0;
        for (size_t i = 0; i < mgr.count; i++) {
            fds[nfds].fd = mgr.devices[i].fd;
            fds[nfds].events = POLLIN;
            fds[nfds].revents = 0;
            nfds++;
        }
        int inotify_idx = -1;
        if (mgr.inotify_fd >= 0) {
            inotify_idx = (int)nfds;
            fds[nfds].fd = mgr.inotify_fd;
            fds[nfds].events = POLLIN;
            fds[nfds].revents = 0;
            nfds++;
        }

        int ready = poll(fds, nfds, 250);
        if (ready <= 0) {
            continue;
        }

        if (inotify_idx >= 0 && (fds[inotify_idx].revents & POLLIN)) {
            vortex_input_handle_hotplug(&mgr);
            continue;
        }

        for (size_t i = 0; i < mgr.count; i++) {
            if (fds[i].revents & (POLLERR | POLLHUP | POLLNVAL)) {
                vortex_input_remove_at(&mgr, i);
                break;
            }
            if (!(fds[i].revents & POLLIN)) {
                continue;
            }

            struct input_event ev;
            while (read(mgr.devices[i].fd, &ev, sizeof(ev)) ==
                   (ssize_t)sizeof(ev)) {
                if (ev.type == EV_KEY && ev.value == 1) {
                    const char *name = vortex_key_to_name(ev.code);
                    char fallback[24];
                    if (!name) {
                        snprintf(fallback, sizeof(fallback), "CODE_%u",
                                 (unsigned)ev.code);
                        name = fallback;
                    }
                    printf("  code=%-4u  name=%-12s  (device: %s)\n",
                           ev.code, name, mgr.devices[i].name);
                    fflush(stdout);
                }
            }
        }
    }

    vortex_input_destroy(&mgr);
    return 0;
}

static void resolve_screen_size(const vortex_config_t *cfg,
                                int32_t *out_w, int32_t *out_h) {
    if (cfg->screen_width > 0 && cfg->screen_height > 0) {
        *out_w = cfg->screen_width;
        *out_h = cfg->screen_height;
        return;
    }

    int32_t det_w = 0, det_h = 0;
    if (vortex_detect_display_resolution(&det_w, &det_h) == 0) {
        *out_w = (cfg->screen_width > 0) ? cfg->screen_width : det_w;
        *out_h = (cfg->screen_height > 0) ? cfg->screen_height : det_h;
        printf("vortexcursor: auto-detected display resolution %dx%d\n",
               *out_w, *out_h);
    } else {
        *out_w = (cfg->screen_width > 0) ? cfg->screen_width : 1920;
        *out_h = (cfg->screen_height > 0) ? cfg->screen_height : 1080;
        fprintf(stderr,
                "vortexcursor: could not auto-detect display resolution; "
                "defaulting to %dx%d (set screen_width/screen_height in config)\n",
                *out_w, *out_h);
    }
}

static bool is_mouse_button(uint16_t code) {
    return (code >= BTN_MOUSE && code <= BTN_TASK);
}

static bool is_shortcut_key(const vortex_shortcut_t *sc, uint16_t code) {
    for (size_t i = 0; i < sc->key_count; i++) {
        if (sc->keys[i] == code) {
            return true;
        }
    }
    return false;
}

static void do_recalibrate(vortex_cursor_t *cursor, vortex_uinput_t *ui,
                           bool verbose, const char *reason) {
    vortex_move_result_t res = vortex_cursor_recalibrate(cursor);
    vortex_uinput_recalibrate(ui, res.screen_x, res.screen_y);
    printf("vortexcursor: recalibrated to center (%d, %d) [%s]\n",
           res.screen_x, res.screen_y, reason);
    if (verbose) {
        fflush(stdout);
    }
}

int main(int argc, char **argv) {
    const char *config_path = NULL;
    bool cli_verbose = false;
    bool check_config = false;
    bool list_devices = false;
    bool show_keys = false;

    static const struct option long_opts[] = {
        {"config",       required_argument, NULL, 'c'},
        {"verbose",      no_argument,       NULL, 'v'},
        {"check-config", no_argument,       NULL, 1001},
        {"list-devices", no_argument,       NULL, 1002},
        {"show-keys",    no_argument,       NULL, 1003},
        {"version",      no_argument,       NULL, 1004},
        {"help",         no_argument,       NULL, 'h'},
        {NULL, 0, NULL, 0}
    };

    int opt;
    while ((opt = getopt_long(argc, argv, "c:vh", long_opts, NULL)) != -1) {
        switch (opt) {
            case 'c':
                config_path = optarg;
                break;
            case 'v':
                cli_verbose = true;
                break;
            case 1001:
                check_config = true;
                break;
            case 1002:
                list_devices = true;
                break;
            case 1003:
                show_keys = true;
                break;
            case 1004:
                printf("VortexCursor %s\n", VORTEX_VERSION);
                return 0;
            case 'h':
                print_usage(argv[0]);
                return 0;
            default:
                print_usage(argv[0]);
                return 2;
        }
    }

    struct sigaction sa;
    memset(&sa, 0, sizeof(sa));
    sa.sa_handler = handle_signal;
    sigaction(SIGINT, &sa, NULL);
    sigaction(SIGTERM, &sa, NULL);
    sigaction(SIGHUP, &sa, NULL);
    sigaction(SIGUSR1, &sa, NULL);

    if (list_devices) {
        return vortex_input_list_devices() == 0 ? 0 : 1;
    }
    if (show_keys) {
        return run_show_keys();
    }

    /* Resolve default config path */
    char default_path_buf[512] = {0};
    if (!config_path) {
        if (access(VORTEX_DEFAULT_SYSTEM_CONFIG, R_OK) == 0) {
            config_path = VORTEX_DEFAULT_SYSTEM_CONFIG;
        } else {
            const char *home = getenv("HOME");
            if (home) {
                snprintf(default_path_buf, sizeof(default_path_buf),
                         "%s/.config/vortexcursor/vortexcursor.conf", home);
                if (access(default_path_buf, R_OK) == 0) {
                    config_path = default_path_buf;
                }
            }
        }
    }

    vortex_config_t cfg;
    vortex_config_init_defaults(&cfg);

    if (config_path) {
        char errbuf[256] = {0};
        if (vortex_config_load(config_path, &cfg, errbuf, sizeof(errbuf)) != 0) {
            fprintf(stderr, "vortexcursor: config error (%s): %s\n",
                    config_path, errbuf);
            return 1;
        }
        printf("vortexcursor: loaded config from %s\n", config_path);
    } else if (check_config) {
        fprintf(stderr,
                "vortexcursor: no config file found (checked %s)\n",
                VORTEX_DEFAULT_SYSTEM_CONFIG);
        return 1;
    } else {
        printf("vortexcursor: no config file found, using built-in defaults\n");
    }

    if (cli_verbose) {
        cfg.verbose = true;
    }

    if (check_config) {
        printf("Config OK:\n"
               "  recalibrate_shortcut   = %s\n"
               "  mode                   = %s\n"
               "  sensitivity            = %.2f\n"
               "  screen_width           = %d%s\n"
               "  screen_height          = %d%s\n"
               "  pass_buttons_offscreen = %s\n",
               cfg.recalibrate_shortcut.label,
               cfg.mode == VORTEX_MODE_ABSOLUTE ? "absolute" : "relative",
               cfg.sensitivity,
               cfg.screen_width, cfg.screen_width == 0 ? " (auto)" : "",
               cfg.screen_height, cfg.screen_height == 0 ? " (auto)" : "",
               cfg.pass_buttons_offscreen ? "true" : "false");
        return 0;
    }

    int32_t width = 1920, height = 1080;
    resolve_screen_size(&cfg, &width, &height);

    vortex_cursor_t cursor;
    vortex_cursor_init(&cursor, width, height, cfg.sensitivity);

    vortex_uinput_t ui;
    if (vortex_uinput_init(&ui, cfg.mode, width, height) != 0) {
        return 1;
    }

    vortex_input_mgr_t input_mgr;
    if (vortex_input_init(&input_mgr, cfg.mouse_device, cfg.keyboard_device,
                          true, cfg.verbose) != 0) {
        vortex_uinput_destroy(&ui);
        return 1;
    }

    vortex_keystate_t keystate;
    vortex_keystate_init(&keystate);

    /* Center the cursor on startup */
    vortex_uinput_recalibrate(&ui, cursor.screen_x, cursor.screen_y);

    printf("vortexcursor %s started (%dx%d, mode=%s, sensitivity=%.2f, shortcut=%s)\n",
           VORTEX_VERSION, width, height,
           cfg.mode == VORTEX_MODE_ABSOLUTE ? "absolute" : "relative",
           cfg.sensitivity, cfg.recalibrate_shortcut.label);
    fflush(stdout);

    struct pollfd fds[VORTEX_MAX_DEVICES + 1];

    while (g_running) {
        if (g_recalibrate_requested) {
            g_recalibrate_requested = 0;
            do_recalibrate(&cursor, &ui, cfg.verbose, "SIGUSR1");
        }

        if (g_reload_requested) {
            g_reload_requested = 0;
            if (config_path) {
                vortex_config_t new_cfg;
                vortex_config_init_defaults(&new_cfg);
                char errbuf[256] = {0};
                if (vortex_config_load(config_path, &new_cfg,
                                       errbuf, sizeof(errbuf)) == 0) {
                    if (cli_verbose) {
                        new_cfg.verbose = true;
                    }
                    cfg.recalibrate_shortcut = new_cfg.recalibrate_shortcut;
                    cfg.sensitivity = new_cfg.sensitivity;
                    cfg.pass_buttons_offscreen = new_cfg.pass_buttons_offscreen;
                    cfg.verbose = new_cfg.verbose;
                    cursor.sensitivity = cfg.sensitivity;
                    input_mgr.verbose = cfg.verbose;
                    printf("vortexcursor: reloaded config (shortcut=%s, sensitivity=%.2f)\n",
                           cfg.recalibrate_shortcut.label, cfg.sensitivity);
                    fflush(stdout);
                } else {
                    fprintf(stderr, "vortexcursor: config reload failed: %s\n",
                            errbuf);
                }
            }
        }

        nfds_t nfds = 0;
        for (size_t i = 0; i < input_mgr.count; i++) {
            fds[nfds].fd = input_mgr.devices[i].fd;
            fds[nfds].events = POLLIN;
            fds[nfds].revents = 0;
            nfds++;
        }
        int inotify_idx = -1;
        if (input_mgr.inotify_fd >= 0) {
            inotify_idx = (int)nfds;
            fds[nfds].fd = input_mgr.inotify_fd;
            fds[nfds].events = POLLIN;
            fds[nfds].revents = 0;
            nfds++;
        }

        int ready = poll(fds, nfds, 250);
        if (ready < 0) {
            if (errno == EINTR) {
                continue;
            }
            fprintf(stderr, "vortexcursor: poll failed: %s\n", strerror(errno));
            break;
        }
        if (ready == 0) {
            continue;
        }

        if (inotify_idx >= 0 && (fds[inotify_idx].revents & POLLIN)) {
            vortex_input_handle_hotplug(&input_mgr);
            continue;
        }

        for (size_t i = 0; i < input_mgr.count; i++) {
            if (fds[i].revents & (POLLERR | POLLHUP | POLLNVAL)) {
                vortex_input_remove_at(&input_mgr, i);
                break;
            }
            if (!(fds[i].revents & POLLIN)) {
                continue;
            }

            vortex_input_dev_t *dev = &input_mgr.devices[i];
            int32_t acc_dx = 0;
            int32_t acc_dy = 0;
            bool had_rel = false;
            bool disconnected = false;

            struct input_event ev;
            for (;;) {
                ssize_t n = read(dev->fd, &ev, sizeof(ev));
                if (n < 0) {
                    if (errno == EAGAIN || errno == EWOULDBLOCK) {
                        break;
                    }
                    disconnected = true;
                    break;
                }
                if (n != (ssize_t)sizeof(ev)) {
                    break;
                }

                if (ev.type == EV_REL && (dev->roles & VORTEX_DEV_MOUSE)) {
                    if (ev.code == REL_X) {
                        acc_dx += ev.value;
                        had_rel = true;
                    } else if (ev.code == REL_Y) {
                        acc_dy += ev.value;
                        had_rel = true;
                    } else if (ev.code == REL_WHEEL || ev.code == REL_HWHEEL
#ifdef REL_WHEEL_HI_RES
                               || ev.code == REL_WHEEL_HI_RES
#endif
#ifdef REL_HWHEEL_HI_RES
                               || ev.code == REL_HWHEEL_HI_RES
#endif
                    ) {
                        if (cfg.pass_buttons_offscreen ||
                            !vortex_cursor_is_out_of_bounds(&cursor)) {
                            vortex_uinput_emit_wheel(&ui, ev.code, ev.value);
                        }
                    }
                } else if (ev.type == EV_KEY) {
                    bool triggered = vortex_keystate_update(
                        &keystate, &cfg.recalibrate_shortcut,
                        ev.code, ev.value);

                    if (triggered) {
                        do_recalibrate(&cursor, &ui, cfg.verbose,
                                       cfg.recalibrate_shortcut.label);
                    }

                    /* Forward mouse button events from grabbed mouse devices */
                    if ((dev->roles & VORTEX_DEV_MOUSE) &&
                        is_mouse_button(ev.code)) {
                        bool swallow = triggered &&
                                       is_shortcut_key(&cfg.recalibrate_shortcut,
                                                       ev.code);
                        if (!swallow &&
                            (cfg.pass_buttons_offscreen ||
                             !vortex_cursor_is_out_of_bounds(&cursor))) {
                            vortex_uinput_emit_button(&ui, ev.code, ev.value);
                        }
                    }
                } else if (ev.type == EV_SYN && ev.code == SYN_REPORT &&
                           had_rel) {
                    vortex_move_result_t res =
                        vortex_cursor_move(&cursor, acc_dx, acc_dy);

                    if (res.screen_moved) {
                        if (cfg.mode == VORTEX_MODE_ABSOLUTE) {
                            vortex_uinput_emit_abs(&ui, res.screen_x,
                                                   res.screen_y);
                        } else {
                            vortex_uinput_emit_rel(&ui, res.delta_x,
                                                   res.delta_y);
                        }
                    }

                    if (cfg.verbose) {
                        printf("vortexcursor: virtual=(%.1f, %.1f) screen=(%d, %d)%s\n",
                               cursor.virtual_x, cursor.virtual_y,
                               res.screen_x, res.screen_y,
                               res.out_of_bounds ? " [OFF-SCREEN]" : "");
                        fflush(stdout);
                    }

                    acc_dx = 0;
                    acc_dy = 0;
                    had_rel = false;
                }
            }

            if (disconnected) {
                vortex_input_remove_at(&input_mgr, i);
                break;
            }
        }
    }

    printf("vortexcursor: shutting down cleanly...\n");
    vortex_input_destroy(&input_mgr);
    vortex_uinput_destroy(&ui);
    return 0;
}

#endif /* __linux__ */
