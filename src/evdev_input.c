#ifdef __linux__

#ifndef _POSIX_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#endif

#include "evdev_input.h"
#include "vortex.h"

#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <linux/input.h>
#include <stdio.h>
#include <string.h>
#include <sys/inotify.h>
#include <sys/ioctl.h>
#include <unistd.h>

#define BITS_PER_LONG (sizeof(unsigned long) * 8)
#define NBITS(x) ((((x) - 1) / BITS_PER_LONG) + 1)
#define TEST_BIT(bit, arr) \
    (((arr)[(bit) / BITS_PER_LONG] >> ((bit) % BITS_PER_LONG)) & 1UL)

static uint8_t classify_device(int fd, const char *name) {
    /* Never open our own virtual pointer (prevents infinite feedback loop) */
    if (strcmp(name, VORTEX_DEVICE_NAME) == 0) {
        return 0;
    }

    unsigned long evbits[NBITS(EV_MAX)] = {0};
    if (ioctl(fd, EVIOCGBIT(0, sizeof(evbits)), evbits) < 0) {
        return 0;
    }

    uint8_t roles = 0;

    /* Check for relative mouse capabilities: REL_X + REL_Y + BTN_LEFT */
    if (TEST_BIT(EV_REL, evbits) && TEST_BIT(EV_KEY, evbits)) {
        unsigned long relbits[NBITS(REL_MAX)] = {0};
        unsigned long keybits[NBITS(KEY_MAX)] = {0};
        if (ioctl(fd, EVIOCGBIT(EV_REL, sizeof(relbits)), relbits) >= 0 &&
            ioctl(fd, EVIOCGBIT(EV_KEY, sizeof(keybits)), keybits) >= 0) {
            if (TEST_BIT(REL_X, relbits) && TEST_BIT(REL_Y, relbits) &&
                TEST_BIT(BTN_LEFT, keybits)) {
                roles |= VORTEX_DEV_MOUSE;
            }
        }
    }

    /* Check for keyboard capabilities: has standard alphabet/control keys */
    if (TEST_BIT(EV_KEY, evbits)) {
        unsigned long keybits[NBITS(KEY_MAX)] = {0};
        if (ioctl(fd, EVIOCGBIT(EV_KEY, sizeof(keybits)), keybits) >= 0) {
            if (TEST_BIT(KEY_A, keybits) && TEST_BIT(KEY_ENTER, keybits) &&
                TEST_BIT(KEY_ESC, keybits)) {
                roles |= VORTEX_DEV_KEYBOARD;
            }
        }
    }

    return roles;
}

static bool is_already_open(const vortex_input_mgr_t *mgr, const char *path) {
    for (size_t i = 0; i < mgr->count; i++) {
        if (strcmp(mgr->devices[i].path, path) == 0) {
            return true;
        }
    }
    return false;
}

static void try_add_device(vortex_input_mgr_t *mgr, const char *path) {
    if (mgr->count >= VORTEX_MAX_DEVICES || is_already_open(mgr, path)) {
        return;
    }

    int fd = open(path, O_RDONLY | O_NONBLOCK);
    if (fd < 0) {
        return;
    }

    char name[256] = "Unknown Device";
    ioctl(fd, EVIOCGNAME(sizeof(name)), name);

    uint8_t roles = classify_device(fd, name);

    /* Apply explicit device filters if configured */
    if (mgr->explicit_mouse[0] != '\0') {
        if (strcmp(path, mgr->explicit_mouse) == 0) {
            roles |= VORTEX_DEV_MOUSE;
        } else {
            roles &= (uint8_t)~VORTEX_DEV_MOUSE;
        }
    }
    if (mgr->explicit_keyboard[0] != '\0') {
        if (strcmp(path, mgr->explicit_keyboard) == 0) {
            roles |= VORTEX_DEV_KEYBOARD;
        } else {
            roles &= (uint8_t)~VORTEX_DEV_KEYBOARD;
        }
    }

    if (roles == 0) {
        close(fd);
        return;
    }

    bool grabbed = false;
    if ((roles & VORTEX_DEV_MOUSE) && mgr->grab_mice) {
        if (ioctl(fd, EVIOCGRAB, 1) == 0) {
            grabbed = true;
        } else {
            fprintf(stderr,
                    "vortexcursor: warning: failed to grab %s (%s): %s\n",
                    path, name, strerror(errno));
        }
    }

    vortex_input_dev_t *dev = &mgr->devices[mgr->count++];
    memset(dev, 0, sizeof(*dev));
    dev->fd = fd;
    snprintf(dev->path, sizeof(dev->path), "%s", path);
    snprintf(dev->name, sizeof(dev->name), "%s", name);
    dev->roles = roles;
    dev->grabbed = grabbed;

    if (mgr->verbose) {
        printf("vortexcursor: attached %s '%s' [%s%s%s]%s\n",
               dev->path, dev->name,
               (roles & VORTEX_DEV_MOUSE) ? "mouse" : "",
               ((roles & VORTEX_DEV_MOUSE) && (roles & VORTEX_DEV_KEYBOARD))
                   ? "+" : "",
               (roles & VORTEX_DEV_KEYBOARD) ? "keyboard" : "",
               grabbed ? " (grabbed)" : "");
        fflush(stdout);
    }
}

static void scan_dev_input(vortex_input_mgr_t *mgr) {
    DIR *dir = opendir("/dev/input");
    if (!dir) {
        fprintf(stderr, "vortexcursor: cannot open /dev/input: %s\n",
                strerror(errno));
        return;
    }

    struct dirent *ent;
    while ((ent = readdir(dir)) != NULL) {
        if (strncmp(ent->d_name, "event", 5) != 0) {
            continue;
        }
        char fullpath[512];
        snprintf(fullpath, sizeof(fullpath), "/dev/input/%s", ent->d_name);
        try_add_device(mgr, fullpath);
    }

    closedir(dir);
}

int vortex_input_init(vortex_input_mgr_t *mgr, const char *explicit_mouse,
                      const char *explicit_keyboard, bool grab_mice,
                      bool verbose) {
    memset(mgr, 0, sizeof(*mgr));
    mgr->inotify_fd = -1;
    mgr->inotify_wd = -1;
    mgr->grab_mice = grab_mice;
    mgr->verbose = verbose;

    if (explicit_mouse && explicit_mouse[0] != '\0') {
        snprintf(mgr->explicit_mouse, sizeof(mgr->explicit_mouse), "%s",
                 explicit_mouse);
    }
    if (explicit_keyboard && explicit_keyboard[0] != '\0') {
        snprintf(mgr->explicit_keyboard, sizeof(mgr->explicit_keyboard), "%s",
                 explicit_keyboard);
    }

    /* Watch /dev/input for hotplugged USB/Bluetooth mice and keyboards */
    mgr->inotify_fd = inotify_init1(IN_NONBLOCK | IN_CLOEXEC);
    if (mgr->inotify_fd >= 0) {
        mgr->inotify_wd = inotify_add_watch(mgr->inotify_fd, "/dev/input",
                                            IN_CREATE | IN_ATTRIB);
    }

    scan_dev_input(mgr);
    return 0;
}

void vortex_input_remove_at(vortex_input_mgr_t *mgr, size_t index) {
    if (!mgr || index >= mgr->count) {
        return;
    }

    vortex_input_dev_t *dev = &mgr->devices[index];
    if (mgr->verbose) {
        printf("vortexcursor: detached %s '%s'\n", dev->path, dev->name);
        fflush(stdout);
    }
    if (dev->grabbed && dev->fd >= 0) {
        ioctl(dev->fd, EVIOCGRAB, 0);
    }
    if (dev->fd >= 0) {
        close(dev->fd);
    }

    if (index + 1 < mgr->count) {
        memmove(&mgr->devices[index], &mgr->devices[index + 1],
                (mgr->count - index - 1) * sizeof(vortex_input_dev_t));
    }
    mgr->count--;
}

void vortex_input_handle_hotplug(vortex_input_mgr_t *mgr) {
    if (!mgr || mgr->inotify_fd < 0) {
        return;
    }

    char buf[4096] __attribute__((aligned(__alignof__(struct inotify_event))));
    while (read(mgr->inotify_fd, buf, sizeof(buf)) > 0) {
        /* Drain pending inotify events */
    }

    scan_dev_input(mgr);
}

void vortex_input_destroy(vortex_input_mgr_t *mgr) {
    if (!mgr) {
        return;
    }
    while (mgr->count > 0) {
        vortex_input_remove_at(mgr, mgr->count - 1);
    }
    if (mgr->inotify_fd >= 0) {
        close(mgr->inotify_fd);
        mgr->inotify_fd = -1;
        mgr->inotify_wd = -1;
    }
}

int vortex_input_list_devices(void) {
    DIR *dir = opendir("/dev/input");
    if (!dir) {
        fprintf(stderr, "vortexcursor: cannot open /dev/input: %s\n",
                strerror(errno));
        return -1;
    }

    printf("%-22s %-18s %s\n", "DEVICE", "ROLE", "NAME");
    printf("%-22s %-18s %s\n", "------", "----", "----");

    struct dirent *ent;
    int found = 0;
    while ((ent = readdir(dir)) != NULL) {
        if (strncmp(ent->d_name, "event", 5) != 0) {
            continue;
        }
        char fullpath[512];
        snprintf(fullpath, sizeof(fullpath), "/dev/input/%s", ent->d_name);

        int fd = open(fullpath, O_RDONLY | O_NONBLOCK);
        if (fd < 0) {
            continue;
        }

        char name[256] = "Unknown";
        ioctl(fd, EVIOCGNAME(sizeof(name)), name);
        uint8_t roles = classify_device(fd, name);
        close(fd);

        if (roles == 0) {
            continue;
        }

        const char *role_str = "other";
        if ((roles & VORTEX_DEV_MOUSE) && (roles & VORTEX_DEV_KEYBOARD)) {
            role_str = "mouse+keyboard";
        } else if (roles & VORTEX_DEV_MOUSE) {
            role_str = "mouse";
        } else if (roles & VORTEX_DEV_KEYBOARD) {
            role_str = "keyboard";
        }

        printf("%-22s %-18s %s\n", fullpath, role_str, name);
        found++;
    }

    closedir(dir);

    if (found == 0) {
        printf("(no mouse or keyboard devices found; try running with sudo)\n");
    }
    return 0;
}

#endif /* __linux__ */
