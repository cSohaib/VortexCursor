#ifdef __linux__

#ifndef _POSIX_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#endif

#include "uinput_output.h"

#include <errno.h>
#include <fcntl.h>
#include <linux/input.h>
#include <linux/uinput.h>
#include <stdio.h>
#include <string.h>
#include <sys/ioctl.h>
#include <time.h>
#include <unistd.h>

static int emit_event(int fd, uint16_t type, uint16_t code, int32_t value) {
    struct input_event ev;
    memset(&ev, 0, sizeof(ev));
    ev.type = type;
    ev.code = code;
    ev.value = value;

    ssize_t n = write(fd, &ev, sizeof(ev));
    if (n != (ssize_t)sizeof(ev)) {
        return -1;
    }
    return 0;
}

static int emit_sync(int fd) {
    return emit_event(fd, EV_SYN, SYN_REPORT, 0);
}

int vortex_uinput_init(vortex_uinput_t *ui, vortex_mode_t mode,
                       int32_t width, int32_t height) {
    if (!ui || width < 1 || height < 1) {
        return -1;
    }

    memset(ui, 0, sizeof(*ui));
    ui->fd = -1;
    ui->mode = mode;
    ui->width = width;
    ui->height = height;

    int fd = open("/dev/uinput", O_WRONLY | O_NONBLOCK);
    if (fd < 0) {
        fprintf(stderr, "vortexcursor: failed to open /dev/uinput: %s\n",
                strerror(errno));
        fprintf(stderr,
                "Hint: ensure the uinput kernel module is loaded "
                "('sudo modprobe uinput') and run with root or uinput permissions.\n");
        return -1;
    }

    /* Enable mouse buttons */
    if (ioctl(fd, UI_SET_EVBIT, EV_KEY) < 0 ||
        ioctl(fd, UI_SET_KEYBIT, BTN_LEFT) < 0 ||
        ioctl(fd, UI_SET_KEYBIT, BTN_RIGHT) < 0 ||
        ioctl(fd, UI_SET_KEYBIT, BTN_MIDDLE) < 0 ||
        ioctl(fd, UI_SET_KEYBIT, BTN_SIDE) < 0 ||
        ioctl(fd, UI_SET_KEYBIT, BTN_EXTRA) < 0 ||
        ioctl(fd, UI_SET_KEYBIT, BTN_FORWARD) < 0 ||
        ioctl(fd, UI_SET_KEYBIT, BTN_BACK) < 0) {
        fprintf(stderr, "vortexcursor: failed to configure uinput buttons: %s\n",
                strerror(errno));
        close(fd);
        return -1;
    }

    /* Enable scroll wheels */
    if (ioctl(fd, UI_SET_EVBIT, EV_REL) < 0 ||
        ioctl(fd, UI_SET_RELBIT, REL_WHEEL) < 0 ||
        ioctl(fd, UI_SET_RELBIT, REL_HWHEEL) < 0) {
        fprintf(stderr, "vortexcursor: failed to configure uinput scroll: %s\n",
                strerror(errno));
        close(fd);
        return -1;
    }
#ifdef REL_WHEEL_HI_RES
    ioctl(fd, UI_SET_RELBIT, REL_WHEEL_HI_RES);
#endif
#ifdef REL_HWHEEL_HI_RES
    ioctl(fd, UI_SET_RELBIT, REL_HWHEEL_HI_RES);
#endif

    if (mode == VORTEX_MODE_ABSOLUTE) {
        /*
         * Absolute pointer (like QEMU USB tablet): zero pointer-acceleration
         * drift and instant exact center recalibration on both Wayland and X11.
         */
        if (ioctl(fd, UI_SET_EVBIT, EV_ABS) < 0 ||
            ioctl(fd, UI_SET_ABSBIT, ABS_X) < 0 ||
            ioctl(fd, UI_SET_ABSBIT, ABS_Y) < 0) {
            fprintf(stderr, "vortexcursor: failed to configure uinput EV_ABS: %s\n",
                    strerror(errno));
            close(fd);
            return -1;
        }

        struct uinput_abs_setup abs_x;
        memset(&abs_x, 0, sizeof(abs_x));
        abs_x.code = ABS_X;
        abs_x.absinfo.minimum = 0;
        abs_x.absinfo.maximum = width - 1;
        if (ioctl(fd, UI_ABS_SETUP, &abs_x) < 0) {
            fprintf(stderr, "vortexcursor: UI_ABS_SETUP ABS_X failed: %s\n",
                    strerror(errno));
            close(fd);
            return -1;
        }

        struct uinput_abs_setup abs_y;
        memset(&abs_y, 0, sizeof(abs_y));
        abs_y.code = ABS_Y;
        abs_y.absinfo.minimum = 0;
        abs_y.absinfo.maximum = height - 1;
        if (ioctl(fd, UI_ABS_SETUP, &abs_y) < 0) {
            fprintf(stderr, "vortexcursor: UI_ABS_SETUP ABS_Y failed: %s\n",
                    strerror(errno));
            close(fd);
            return -1;
        }
    } else {
        /* Relative mouse mode */
        if (ioctl(fd, UI_SET_RELBIT, REL_X) < 0 ||
            ioctl(fd, UI_SET_RELBIT, REL_Y) < 0) {
            fprintf(stderr, "vortexcursor: failed to configure uinput REL_X/Y: %s\n",
                    strerror(errno));
            close(fd);
            return -1;
        }
    }

    struct uinput_setup usetup;
    memset(&usetup, 0, sizeof(usetup));
    usetup.id.bustype = BUS_USB;
    usetup.id.vendor = 0x1d6b;  /* Linux Foundation virtual */
    usetup.id.product = 0x5643; /* "VC" - VortexCursor */
    usetup.id.version = 1;
    snprintf(usetup.name, sizeof(usetup.name), "%s", VORTEX_DEVICE_NAME);

    if (ioctl(fd, UI_DEV_SETUP, &usetup) < 0) {
        fprintf(stderr, "vortexcursor: UI_DEV_SETUP failed: %s\n",
                strerror(errno));
        close(fd);
        return -1;
    }

    if (ioctl(fd, UI_DEV_CREATE) < 0) {
        fprintf(stderr, "vortexcursor: UI_DEV_CREATE failed: %s\n",
                strerror(errno));
        close(fd);
        return -1;
    }

    /* Give udev / libinput a brief moment to register the new virtual device */
    struct timespec ts = {.tv_sec = 0, .tv_nsec = 150000000L};
    nanosleep(&ts, NULL);

    ui->fd = fd;
    return 0;
}

void vortex_uinput_destroy(vortex_uinput_t *ui) {
    if (!ui || ui->fd < 0) {
        return;
    }
    ioctl(ui->fd, UI_DEV_DESTROY);
    close(ui->fd);
    ui->fd = -1;
}

int vortex_uinput_emit_abs(vortex_uinput_t *ui, int32_t x, int32_t y) {
    if (!ui || ui->fd < 0) {
        return -1;
    }
    if (emit_event(ui->fd, EV_ABS, ABS_X, x) < 0 ||
        emit_event(ui->fd, EV_ABS, ABS_Y, y) < 0 ||
        emit_sync(ui->fd) < 0) {
        return -1;
    }
    return 0;
}

int vortex_uinput_emit_rel(vortex_uinput_t *ui, int32_t dx, int32_t dy) {
    if (!ui || ui->fd < 0) {
        return -1;
    }
    if (dx != 0 && emit_event(ui->fd, EV_REL, REL_X, dx) < 0) {
        return -1;
    }
    if (dy != 0 && emit_event(ui->fd, EV_REL, REL_Y, dy) < 0) {
        return -1;
    }
    return emit_sync(ui->fd);
}

int vortex_uinput_recalibrate(vortex_uinput_t *ui, int32_t center_x,
                              int32_t center_y) {
    if (!ui || ui->fd < 0) {
        return -1;
    }
    if (ui->mode == VORTEX_MODE_ABSOLUTE) {
        return vortex_uinput_emit_abs(ui, center_x, center_y);
    }

    /*
     * Relative mode recalibration: slam to top-left corner, then move to center.
     * Note: OS pointer acceleration may affect precision in relative mode;
     * absolute mode is recommended for exact center recalibration.
     */
    if (vortex_uinput_emit_rel(ui, -(ui->width * 2), -(ui->height * 2)) < 0) {
        return -1;
    }
    return vortex_uinput_emit_rel(ui, center_x, center_y);
}

int vortex_uinput_emit_button(vortex_uinput_t *ui, uint16_t code,
                              int32_t value) {
    if (!ui || ui->fd < 0) {
        return -1;
    }
    if (emit_event(ui->fd, EV_KEY, code, value) < 0 || emit_sync(ui->fd) < 0) {
        return -1;
    }
    return 0;
}

int vortex_uinput_emit_wheel(vortex_uinput_t *ui, uint16_t code,
                             int32_t value) {
    if (!ui || ui->fd < 0) {
        return -1;
    }
    if (emit_event(ui->fd, EV_REL, code, value) < 0 || emit_sync(ui->fd) < 0) {
        return -1;
    }
    return 0;
}

#endif /* __linux__ */
