#include "display_detect.h"

#include <dirent.h>
#include <stdio.h>
#include <string.h>

static int detect_via_drm(int32_t *out_w, int32_t *out_h) {
    DIR *dir = opendir("/sys/class/drm");
    if (!dir) {
        return -1;
    }

    struct dirent *ent;
    int found = -1;

    while ((ent = readdir(dir)) != NULL) {
        if (strncmp(ent->d_name, "card", 4) != 0 ||
            strchr(ent->d_name, '-') == NULL) {
            continue;
        }

        char status_path[512];
        snprintf(status_path, sizeof(status_path), "/sys/class/drm/%s/status",
                 ent->d_name);
        FILE *sf = fopen(status_path, "r");
        if (!sf) {
            continue;
        }
        char status[32] = {0};
        if (!fgets(status, sizeof(status), sf)) {
            fclose(sf);
            continue;
        }
        fclose(sf);

        if (strncmp(status, "connected", 9) != 0) {
            continue;
        }

        char modes_path[512];
        snprintf(modes_path, sizeof(modes_path), "/sys/class/drm/%s/modes",
                 ent->d_name);
        FILE *mf = fopen(modes_path, "r");
        if (!mf) {
            continue;
        }
        char mode[64] = {0};
        if (fgets(mode, sizeof(mode), mf)) {
            int w = 0, h = 0;
            if (sscanf(mode, "%dx%d", &w, &h) == 2 && w > 0 && h > 0) {
                *out_w = (int32_t)w;
                *out_h = (int32_t)h;
                found = 0;
            }
        }
        fclose(mf);

        if (found == 0) {
            break;
        }
    }

    closedir(dir);
    return found;
}

static int detect_via_fbdev(int32_t *out_w, int32_t *out_h) {
    FILE *f = fopen("/sys/class/graphics/fb0/virtual_size", "r");
    if (!f) {
        return -1;
    }
    int w = 0, h = 0;
    int rc = -1;
    if (fscanf(f, "%d,%d", &w, &h) == 2 && w > 0 && h > 0) {
        *out_w = (int32_t)w;
        *out_h = (int32_t)h;
        rc = 0;
    }
    fclose(f);
    return rc;
}

int vortex_detect_display_resolution(int32_t *out_width, int32_t *out_height) {
    if (!out_width || !out_height) {
        return -1;
    }
    if (detect_via_drm(out_width, out_height) == 0) {
        return 0;
    }
    if (detect_via_fbdev(out_width, out_height) == 0) {
        return 0;
    }
    return -1;
}
