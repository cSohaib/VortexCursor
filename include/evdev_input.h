#ifndef VORTEX_EVDEV_INPUT_H
#define VORTEX_EVDEV_INPUT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define VORTEX_MAX_DEVICES 64

typedef enum {
    VORTEX_DEV_MOUSE    = 1 << 0,
    VORTEX_DEV_KEYBOARD = 1 << 1
} vortex_dev_role_t;

typedef struct {
    int fd;
    char path[256];
    char name[256];
    uint8_t roles; /* Bitmask of vortex_dev_role_t */
    bool grabbed;
} vortex_input_dev_t;

typedef struct {
    vortex_input_dev_t devices[VORTEX_MAX_DEVICES];
    size_t count;
    int inotify_fd;
    int inotify_wd;
    char explicit_mouse[256];
    char explicit_keyboard[256];
    bool grab_mice;
    bool verbose;
} vortex_input_mgr_t;

/* Initialize input manager, scan /dev/input/event*, and set up hotplug watch. */
int vortex_input_init(vortex_input_mgr_t *mgr, const char *explicit_mouse,
                      const char *explicit_keyboard, bool grab_mice,
                      bool verbose);

/* Ungrab all devices and close all file descriptors. */
void vortex_input_destroy(vortex_input_mgr_t *mgr);

/* Rescan /dev/input for newly connected devices (called on inotify events). */
void vortex_input_handle_hotplug(vortex_input_mgr_t *mgr);

/* Remove and close a disconnected device by index. */
void vortex_input_remove_at(vortex_input_mgr_t *mgr, size_t index);

/* Print all detected input devices to stdout (for --list-devices). */
int vortex_input_list_devices(void);

#endif /* VORTEX_EVDEV_INPUT_H */
