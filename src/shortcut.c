#include "shortcut.h"
#include "keynames.h"

#include <ctype.h>
#include <stdio.h>
#include <string.h>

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

static void trim_token(char *s) {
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

static bool keystate_get(const vortex_keystate_t *ks, uint16_t code) {
    if (code > KEY_MAX) {
        return false;
    }
    return (ks->pressed[code / 8] & (uint8_t)(1u << (code % 8))) != 0;
}

static void keystate_set(vortex_keystate_t *ks, uint16_t code, bool down) {
    if (code > KEY_MAX) {
        return;
    }
    if (down) {
        ks->pressed[code / 8] |= (uint8_t)(1u << (code % 8));
    } else {
        ks->pressed[code / 8] &= (uint8_t)~(1u << (code % 8));
    }
}

int vortex_shortcut_parse(const char *spec, vortex_shortcut_t *out,
                          char *errbuf, size_t errbuf_len) {
    if (!spec || !out) {
        if (errbuf && errbuf_len > 0) {
            snprintf(errbuf, errbuf_len, "Invalid NULL shortcut argument");
        }
        return -1;
    }

    memset(out, 0, sizeof(*out));

    char buf[256];
    if (strlen(spec) >= sizeof(buf)) {
        if (errbuf && errbuf_len > 0) {
            snprintf(errbuf, errbuf_len, "Shortcut specification too long");
        }
        return -1;
    }
    snprintf(buf, sizeof(buf), "%s", spec);

    char *saveptr = NULL;
    char *tok = strtok_r(buf, "+", &saveptr);
    size_t token_count = 0;

    while (tok != NULL) {
        trim_token(tok);
        if (*tok == '\0') {
            if (errbuf && errbuf_len > 0) {
                snprintf(errbuf, errbuf_len,
                         "Empty key token in shortcut '%s'", spec);
            }
            return -1;
        }
        token_count++;

        if (str_eq_ci(tok, "CTRL") || str_eq_ci(tok, "CONTROL")) {
            out->modifiers |= VORTEX_MOD_CTRL;
        } else if (str_eq_ci(tok, "ALT")) {
            out->modifiers |= VORTEX_MOD_ALT;
        } else if (str_eq_ci(tok, "SHIFT")) {
            out->modifiers |= VORTEX_MOD_SHIFT;
        } else if (str_eq_ci(tok, "SUPER") || str_eq_ci(tok, "META") ||
                   str_eq_ci(tok, "WIN") || str_eq_ci(tok, "GUI")) {
            out->modifiers |= VORTEX_MOD_SUPER;
        } else {
            int code = vortex_key_from_name(tok);
            if (code < 0) {
                if (errbuf && errbuf_len > 0) {
                    snprintf(errbuf, errbuf_len,
                             "Unknown key/button '%s' in shortcut '%s'",
                             tok, spec);
                }
                return -1;
            }
            /* Avoid duplicates */
            bool dup = false;
            for (size_t i = 0; i < out->key_count; i++) {
                if (out->keys[i] == (uint16_t)code) {
                    dup = true;
                    break;
                }
            }
            if (!dup) {
                if (out->key_count >= VORTEX_MAX_SHORTCUT_KEYS) {
                    if (errbuf && errbuf_len > 0) {
                        snprintf(errbuf, errbuf_len,
                                 "Too many keys in shortcut '%s' (max %d)",
                                 spec, VORTEX_MAX_SHORTCUT_KEYS);
                    }
                    return -1;
                }
                out->keys[out->key_count++] = (uint16_t)code;
            }
        }

        tok = strtok_r(NULL, "+", &saveptr);
    }

    if (token_count == 0 || (out->modifiers == 0 && out->key_count == 0)) {
        if (errbuf && errbuf_len > 0) {
            snprintf(errbuf, errbuf_len, "Shortcut specification is empty");
        }
        return -1;
    }

    /* Build canonical label */
    char label[128] = {0};
    size_t pos = 0;
    const struct { uint8_t bit; const char *name; } mods[] = {
        {VORTEX_MOD_CTRL, "CTRL"},
        {VORTEX_MOD_ALT, "ALT"},
        {VORTEX_MOD_SHIFT, "SHIFT"},
        {VORTEX_MOD_SUPER, "SUPER"}
    };
    for (size_t i = 0; i < sizeof(mods) / sizeof(mods[0]); i++) {
        if (out->modifiers & mods[i].bit) {
            int written = snprintf(label + pos, sizeof(label) - pos, "%s%s",
                                   pos > 0 ? "+" : "", mods[i].name);
            if (written > 0 && (size_t)written < sizeof(label) - pos) {
                pos += (size_t)written;
            }
        }
    }
    for (size_t i = 0; i < out->key_count; i++) {
        const char *kname = vortex_key_to_name(out->keys[i]);
        char fallback[24];
        if (!kname) {
            snprintf(fallback, sizeof(fallback), "CODE_%u",
                     (unsigned)out->keys[i]);
            kname = fallback;
        }
        int written = snprintf(label + pos, sizeof(label) - pos, "%s%s",
                               pos > 0 ? "+" : "", kname);
        if (written > 0 && (size_t)written < sizeof(label) - pos) {
            pos += (size_t)written;
        }
    }
    snprintf(out->label, sizeof(out->label), "%s", label);
    return 0;
}

void vortex_keystate_init(vortex_keystate_t *ks) {
    memset(ks, 0, sizeof(*ks));
}

bool vortex_shortcut_is_active(const vortex_keystate_t *ks,
                               const vortex_shortcut_t *shortcut) {
    if (!ks || !shortcut) {
        return false;
    }
    if (shortcut->modifiers == 0 && shortcut->key_count == 0) {
        return false;
    }

    if ((shortcut->modifiers & VORTEX_MOD_CTRL) &&
        !(keystate_get(ks, KEY_LEFTCTRL) || keystate_get(ks, KEY_RIGHTCTRL))) {
        return false;
    }
    if ((shortcut->modifiers & VORTEX_MOD_ALT) &&
        !(keystate_get(ks, KEY_LEFTALT) || keystate_get(ks, KEY_RIGHTALT))) {
        return false;
    }
    if ((shortcut->modifiers & VORTEX_MOD_SHIFT) &&
        !(keystate_get(ks, KEY_LEFTSHIFT) || keystate_get(ks, KEY_RIGHTSHIFT))) {
        return false;
    }
    if ((shortcut->modifiers & VORTEX_MOD_SUPER) &&
        !(keystate_get(ks, KEY_LEFTMETA) || keystate_get(ks, KEY_RIGHTMETA))) {
        return false;
    }

    for (size_t i = 0; i < shortcut->key_count; i++) {
        if (!keystate_get(ks, shortcut->keys[i])) {
            return false;
        }
    }

    return true;
}

bool vortex_keystate_update(vortex_keystate_t *ks,
                            const vortex_shortcut_t *shortcut,
                            uint16_t code, int32_t value) {
    if (!ks) {
        return false;
    }

    /* value: 0 = release, 1 = press, 2 = autorepeat */
    if (value == 0) {
        keystate_set(ks, code, false);
    } else if (value == 1) {
        keystate_set(ks, code, true);
    } else {
        /* Ignore autorepeat (value == 2) */
        return false;
    }

    bool active = vortex_shortcut_is_active(ks, shortcut);
    if (active && !ks->triggered) {
        ks->triggered = true;
        return true;
    }
    if (!active) {
        ks->triggered = false;
    }
    return false;
}
