#include "keynames.h"
#include "vortex.h"

#include <ctype.h>
#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

typedef struct {
    const char *name;
    uint16_t code;
} key_entry_t;

static const key_entry_t k_key_table[] = {
    /* Letters */
    {"A", KEY_A}, {"B", KEY_B}, {"C", KEY_C}, {"D", KEY_D}, {"E", KEY_E},
    {"F", KEY_F}, {"G", KEY_G}, {"H", KEY_H}, {"I", KEY_I}, {"J", KEY_J},
    {"K", KEY_K}, {"L", KEY_L}, {"M", KEY_M}, {"N", KEY_N}, {"O", KEY_O},
    {"P", KEY_P}, {"Q", KEY_Q}, {"R", KEY_R}, {"S", KEY_S}, {"T", KEY_T},
    {"U", KEY_U}, {"V", KEY_V}, {"W", KEY_W}, {"X", KEY_X}, {"Y", KEY_Y},
    {"Z", KEY_Z},

    /* Digits */
    {"0", KEY_0}, {"1", KEY_1}, {"2", KEY_2}, {"3", KEY_3}, {"4", KEY_4},
    {"5", KEY_5}, {"6", KEY_6}, {"7", KEY_7}, {"8", KEY_8}, {"9", KEY_9},

    /* Function keys */
    {"F1", KEY_F1},   {"F2", KEY_F2},   {"F3", KEY_F3},   {"F4", KEY_F4},
    {"F5", KEY_F5},   {"F6", KEY_F6},   {"F7", KEY_F7},   {"F8", KEY_F8},
    {"F9", KEY_F9},   {"F10", KEY_F10}, {"F11", KEY_F11}, {"F12", KEY_F12},
    {"F13", KEY_F13}, {"F14", KEY_F14}, {"F15", KEY_F15}, {"F16", KEY_F16},
    {"F17", KEY_F17}, {"F18", KEY_F18}, {"F19", KEY_F19}, {"F20", KEY_F20},
    {"F21", KEY_F21}, {"F22", KEY_F22}, {"F23", KEY_F23}, {"F24", KEY_F24},

    /* Modifiers */
    {"LEFTCTRL", KEY_LEFTCTRL},   {"RIGHTCTRL", KEY_RIGHTCTRL},
    {"LEFTALT", KEY_LEFTALT},     {"RIGHTALT", KEY_RIGHTALT},
    {"LEFTSHIFT", KEY_LEFTSHIFT}, {"RIGHTSHIFT", KEY_RIGHTSHIFT},
    {"LEFTMETA", KEY_LEFTMETA},   {"RIGHTMETA", KEY_RIGHTMETA},

    /* Navigation & Editing */
    {"ESC", KEY_ESC},               {"ESCAPE", KEY_ESC},
    {"TAB", KEY_TAB},               {"ENTER", KEY_ENTER},
    {"RETURN", KEY_ENTER},          {"SPACE", KEY_SPACE},
    {"BACKSPACE", KEY_BACKSPACE},   {"CAPSLOCK", KEY_CAPSLOCK},
    {"INSERT", KEY_INSERT},         {"DELETE", KEY_DELETE},
    {"HOME", KEY_HOME},             {"END", KEY_END},
    {"PAGEUP", KEY_PAGEUP},         {"PAGEDOWN", KEY_PAGEDOWN},
    {"UP", KEY_UP},                 {"DOWN", KEY_DOWN},
    {"LEFT", KEY_LEFT},             {"RIGHT", KEY_RIGHT},
    {"SYSRQ", KEY_SYSRQ},           {"PRINTSCREEN", KEY_SYSRQ},
    {"SCROLLLOCK", KEY_SCROLLLOCK}, {"PAUSE", KEY_PAUSE},
    {"NUMLOCK", KEY_NUMLOCK},       {"COMPOSE", KEY_COMPOSE},
    {"MENU", KEY_MENU},

    /* Punctuation */
    {"MINUS", KEY_MINUS},           {"EQUAL", KEY_EQUAL},
    {"LEFTBRACE", KEY_LEFTBRACE},   {"RIGHTBRACE", KEY_RIGHTBRACE},
    {"SEMICOLON", KEY_SEMICOLON},   {"APOSTROPHE", KEY_APOSTROPHE},
    {"GRAVE", KEY_GRAVE},           {"BACKSLASH", KEY_BACKSLASH},
    {"COMMA", KEY_COMMA},           {"DOT", KEY_DOT},
    {"SLASH", KEY_SLASH},

    /* Numpad */
    {"KP0", KEY_KP0}, {"KP1", KEY_KP1}, {"KP2", KEY_KP2}, {"KP3", KEY_KP3},
    {"KP4", KEY_KP4}, {"KP5", KEY_KP5}, {"KP6", KEY_KP6}, {"KP7", KEY_KP7},
    {"KP8", KEY_KP8}, {"KP9", KEY_KP9},
    {"KPPLUS", KEY_KPPLUS},       {"KPMINUS", KEY_KPMINUS},
    {"KPASTERISK", KEY_KPASTERISK}, {"KPSLASH", KEY_KPSLASH},
    {"KPDOT", KEY_KPDOT},         {"KPENTER", KEY_KPENTER},

    /* Mouse buttons */
    {"BTN_LEFT", BTN_LEFT},       {"BTN_RIGHT", BTN_RIGHT},
    {"BTN_MIDDLE", BTN_MIDDLE},   {"BTN_SIDE", BTN_SIDE},
    {"BTN_EXTRA", BTN_EXTRA},     {"BTN_FORWARD", BTN_FORWARD},
    {"BTN_BACK", BTN_BACK}
};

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

int vortex_key_from_name(const char *name) {
    if (!name || *name == '\0') {
        return -1;
    }

    /* Strip optional "KEY_" prefix (keep "BTN_" intact) */
    const char *lookup = name;
    if (strncasecmp(name, "KEY_", 4) == 0) {
        lookup = name + 4;
    }

    size_t n = sizeof(k_key_table) / sizeof(k_key_table[0]);
    for (size_t i = 0; i < n; i++) {
        if (str_eq_ci(lookup, k_key_table[i].name)) {
            return (int)k_key_table[i].code;
        }
    }

    /* Support raw Linux EV_KEY codes: "CODE_127", "KEYCODE_127", or bare >= 10 */
    const char *num_str = NULL;
    bool explicit_prefix = false;
    if (strncasecmp(name, "CODE_", 5) == 0) {
        num_str = name + 5;
        explicit_prefix = true;
    } else if (strncasecmp(name, "KEYCODE_", 8) == 0) {
        num_str = name + 8;
        explicit_prefix = true;
    } else if (isdigit((unsigned char)name[0])) {
        num_str = name;
    }

    if (num_str && *num_str != '\0') {
        char *end = NULL;
        errno = 0;
        long val = strtol(num_str, &end, 10);
        if (errno == 0 && end != num_str && *end == '\0' &&
            val >= (explicit_prefix ? 1 : 10) && val <= KEY_MAX) {
            return (int)val;
        }
    }

    return -1;
}

const char *vortex_key_to_name(uint16_t code) {
    size_t n = sizeof(k_key_table) / sizeof(k_key_table[0]);
    for (size_t i = 0; i < n; i++) {
        if (k_key_table[i].code == code) {
            return k_key_table[i].name;
        }
    }
    return NULL;
}
