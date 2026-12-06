#include "config.h"

#include <ctype.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void trim_inplace(char *s) {
    char *start = s;
    while (*start && isspace((unsigned char)*start)) {
        start++;
    }
    if (start != s) {
        memmove(s, start, strlen(start) + 1);
    }
    size_t len = strlen(s);
    while (len > 0 && isspace((unsigned char)s[len - 1])) {
        s[--len] = '\0';
    }
}

static int str_eq_ci(const char *a, const char *b) {
    while (*a && *b) {
        if (toupper((unsigned char)*a) != toupper((unsigned char)*b)) {
            return 0;
        }
        a++;
        b++;
    }
    return (*a == '\0' && *b == '\0');
}

static int parse_bool(const char *val, bool *out) {
    if (str_eq_ci(val, "true") || str_eq_ci(val, "1") ||
        str_eq_ci(val, "yes") || str_eq_ci(val, "on")) {
        *out = true;
        return 0;
    }
    if (str_eq_ci(val, "false") || str_eq_ci(val, "0") ||
        str_eq_ci(val, "no") || str_eq_ci(val, "off")) {
        *out = false;
        return 0;
    }
    return -1;
}

static int parse_int32(const char *val, int32_t *out) {
    if (str_eq_ci(val, "auto")) {
        *out = 0;
        return 0;
    }
    char *end = NULL;
    errno = 0;
    long v = strtol(val, &end, 10);
    if (errno != 0 || end == val || *end != '\0' || v < 0 || v > 65535) {
        return -1;
    }
    *out = (int32_t)v;
    return 0;
}

static int parse_double(const char *val, double *out) {
    char *end = NULL;
    errno = 0;
    double v = strtod(val, &end);
    if (errno != 0 || end == val || *end != '\0' || v <= 0.0 || v > 100.0) {
        return -1;
    }
    *out = v;
    return 0;
}

void vortex_config_init_defaults(vortex_config_t *cfg) {
    memset(cfg, 0, sizeof(*cfg));
    cfg->screen_width = 0;  /* auto-detect */
    cfg->screen_height = 0; /* auto-detect */
    cfg->sensitivity = 1.0;
    cfg->mode = VORTEX_MODE_ABSOLUTE;
    cfg->pass_buttons_offscreen = true;
    cfg->verbose = false;
    vortex_shortcut_parse("CTRL+ALT+R", &cfg->recalibrate_shortcut, NULL, 0);
}

int vortex_config_parse_string(const char *content, vortex_config_t *cfg,
                               char *errbuf, size_t errbuf_len) {
    if (!content || !cfg) {
        if (errbuf && errbuf_len > 0) {
            snprintf(errbuf, errbuf_len, "Invalid NULL config argument");
        }
        return -1;
    }

    const char *p = content;
    int line_num = 0;

    while (*p != '\0') {
        line_num++;
        const char *nl = strchr(p, '\n');
        size_t len = nl ? (size_t)(nl - p) : strlen(p);

        char line[512];
        if (len >= sizeof(line)) {
            if (errbuf && errbuf_len > 0) {
                snprintf(errbuf, errbuf_len, "Line %d exceeds max length",
                         line_num);
            }
            return -1;
        }
        memcpy(line, p, len);
        line[len] = '\0';
        p = nl ? (nl + 1) : (p + len);

        /* Strip inline comments starting with '#' or ';' */
        for (char *c = line; *c != '\0'; c++) {
            if (*c == '#' || *c == ';') {
                *c = '\0';
                break;
            }
        }

        trim_inplace(line);
        if (line[0] == '\0' || line[0] == '[') {
            continue; /* Skip blank lines, comments, and [section] headers */
        }

        char *eq = strchr(line, '=');
        if (!eq) {
            if (errbuf && errbuf_len > 0) {
                snprintf(errbuf, errbuf_len,
                         "Line %d: expected 'key = value'", line_num);
            }
            return -1;
        }

        *eq = '\0';
        char *key = line;
        char *val = eq + 1;
        trim_inplace(key);
        trim_inplace(val);

        /* Strip optional surrounding quotes on value */
        size_t vlen = strlen(val);
        if (vlen >= 2 && ((val[0] == '"' && val[vlen - 1] == '"') ||
                          (val[0] == '\'' && val[vlen - 1] == '\''))) {
            val[vlen - 1] = '\0';
            val++;
        }

        if (str_eq_ci(key, "recalibrate_shortcut")) {
            char serr[128] = {0};
            if (vortex_shortcut_parse(val, &cfg->recalibrate_shortcut,
                                      serr, sizeof(serr)) != 0) {
                if (errbuf && errbuf_len > 0) {
                    snprintf(errbuf, errbuf_len, "Line %d: %s", line_num, serr);
                }
                return -1;
            }
        } else if (str_eq_ci(key, "screen_width")) {
            if (parse_int32(val, &cfg->screen_width) != 0) {
                if (errbuf && errbuf_len > 0) {
                    snprintf(errbuf, errbuf_len,
                             "Line %d: invalid screen_width '%s'",
                             line_num, val);
                }
                return -1;
            }
        } else if (str_eq_ci(key, "screen_height")) {
            if (parse_int32(val, &cfg->screen_height) != 0) {
                if (errbuf && errbuf_len > 0) {
                    snprintf(errbuf, errbuf_len,
                             "Line %d: invalid screen_height '%s'",
                             line_num, val);
                }
                return -1;
            }
        } else if (str_eq_ci(key, "sensitivity")) {
            if (parse_double(val, &cfg->sensitivity) != 0) {
                if (errbuf && errbuf_len > 0) {
                    snprintf(errbuf, errbuf_len,
                             "Line %d: invalid sensitivity '%s' (must be 0 < s <= 100)",
                             line_num, val);
                }
                return -1;
            }
        } else if (str_eq_ci(key, "mode")) {
            if (str_eq_ci(val, "absolute") || str_eq_ci(val, "abs")) {
                cfg->mode = VORTEX_MODE_ABSOLUTE;
            } else if (str_eq_ci(val, "relative") || str_eq_ci(val, "rel")) {
                cfg->mode = VORTEX_MODE_RELATIVE;
            } else {
                if (errbuf && errbuf_len > 0) {
                    snprintf(errbuf, errbuf_len,
                             "Line %d: invalid mode '%s' (use 'absolute' or 'relative')",
                             line_num, val);
                }
                return -1;
            }
        } else if (str_eq_ci(key, "pass_buttons_offscreen")) {
            if (parse_bool(val, &cfg->pass_buttons_offscreen) != 0) {
                if (errbuf && errbuf_len > 0) {
                    snprintf(errbuf, errbuf_len,
                             "Line %d: invalid boolean '%s'", line_num, val);
                }
                return -1;
            }
        } else if (str_eq_ci(key, "mouse_device")) {
            if (str_eq_ci(val, "auto")) {
                cfg->mouse_device[0] = '\0';
            } else {
                snprintf(cfg->mouse_device, sizeof(cfg->mouse_device), "%s",
                         val);
            }
        } else if (str_eq_ci(key, "keyboard_device")) {
            if (str_eq_ci(val, "auto")) {
                cfg->keyboard_device[0] = '\0';
            } else {
                snprintf(cfg->keyboard_device, sizeof(cfg->keyboard_device),
                         "%s", val);
            }
        } else if (str_eq_ci(key, "verbose")) {
            if (parse_bool(val, &cfg->verbose) != 0) {
                if (errbuf && errbuf_len > 0) {
                    snprintf(errbuf, errbuf_len,
                             "Line %d: invalid boolean '%s'", line_num, val);
                }
                return -1;
            }
        } else {
            if (errbuf && errbuf_len > 0) {
                snprintf(errbuf, errbuf_len,
                         "Line %d: unknown configuration key '%s'",
                         line_num, key);
            }
            return -1;
        }
    }

    return 0;
}

int vortex_config_load(const char *path, vortex_config_t *cfg,
                       char *errbuf, size_t errbuf_len) {
    if (!path || !cfg) {
        if (errbuf && errbuf_len > 0) {
            snprintf(errbuf, errbuf_len, "Invalid NULL path or config");
        }
        return -1;
    }

    FILE *f = fopen(path, "rb");
    if (!f) {
        if (errbuf && errbuf_len > 0) {
            snprintf(errbuf, errbuf_len, "Cannot open '%s': %s", path,
                     strerror(errno));
        }
        return -1;
    }

    if (fseek(f, 0, SEEK_END) != 0) {
        fclose(f);
        if (errbuf && errbuf_len > 0) {
            snprintf(errbuf, errbuf_len, "Failed to seek '%s'", path);
        }
        return -1;
    }

    long sz = ftell(f);
    if (sz < 0 || sz > 1024 * 1024) {
        fclose(f);
        if (errbuf && errbuf_len > 0) {
            snprintf(errbuf, errbuf_len, "Invalid file size for '%s'", path);
        }
        return -1;
    }
    rewind(f);

    char *buf = malloc((size_t)sz + 1);
    if (!buf) {
        fclose(f);
        if (errbuf && errbuf_len > 0) {
            snprintf(errbuf, errbuf_len, "Out of memory reading '%s'", path);
        }
        return -1;
    }

    size_t nread = fread(buf, 1, (size_t)sz, f);
    fclose(f);
    buf[nread] = '\0';

    int rc = vortex_config_parse_string(buf, cfg, errbuf, errbuf_len);
    free(buf);
    return rc;
}
