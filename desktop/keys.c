// What keys mean under the player's layout, by libxkbcommon. Keys are the kernel's codes.
#define _GNU_SOURCE
#include "window.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>

enum { OFFSET = 8, UP = 0, DOWN = 1, TEXT_V1 = 1, MODS_DEPRESSED = 1, MODS_LATCHED = 2, MODS_LOCKED = 4, MODS_EFFECTIVE = 8, LAYOUT_EFFECTIVE = 128,
    COMPOSING = 1, COMPOSED = 2, CANCELLED = 3 };

static struct {
    void *(*context_new)(int);
    void *(*keymap_from_buffer)(void *, const char *, size_t, int, int);
    void (*keymap_unref)(void *), (*state_unref)(void *);
    void *(*state_new)(void *);
    int (*update_mask)(void *, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t);
    uint32_t (*get_sym)(void *, uint32_t);
    int (*get_utf8)(void *, uint32_t, char *, size_t);
    int (*key_repeats)(void *, uint32_t);
    int (*syms_by_level)(void *, uint32_t, uint32_t, uint32_t, const uint32_t **);
    uint32_t (*key_layout)(void *, uint32_t);
    int (*sym_to_utf8)(uint32_t, char *, size_t);
    int (*mod_active)(void *, const char *, int);
    void *(*table_from_locale)(void *, const char *, int);
    void *(*compose_new)(void *, int);
    int (*compose_feed)(void *, uint32_t), (*compose_status)(void *), (*compose_utf8)(void *, char *, size_t);
    void (*compose_reset)(void *);
    int (*x11_setup)(void *, uint16_t, uint16_t, int, void *, void *, void *, void *);
    int32_t (*x11_device)(void *);
    void *(*x11_keymap)(void *, void *, int32_t, int), *(*x11_state)(void *, void *, int32_t);
} xkb;
static void *context, *keymap, *state, *compose;

static bool load(void) {
    if (context) return true;
    void *l = library("libxkbcommon.so.0");
    bool ok = l != NULL;
    xkb.context_new = symbol(l, "xkb_context_new", &ok);
    xkb.keymap_from_buffer = symbol(l, "xkb_keymap_new_from_buffer", &ok);
    xkb.keymap_unref = symbol(l, "xkb_keymap_unref", &ok);
    xkb.state_unref = symbol(l, "xkb_state_unref", &ok);
    xkb.state_new = symbol(l, "xkb_state_new", &ok);
    xkb.update_mask = symbol(l, "xkb_state_update_mask", &ok);
    xkb.get_sym = symbol(l, "xkb_state_key_get_one_sym", &ok);
    xkb.get_utf8 = symbol(l, "xkb_state_key_get_utf8", &ok);
    xkb.key_repeats = symbol(l, "xkb_keymap_key_repeats", &ok);
    xkb.syms_by_level = symbol(l, "xkb_keymap_key_get_syms_by_level", &ok);
    xkb.key_layout = symbol(l, "xkb_state_key_get_layout", &ok);
    xkb.sym_to_utf8 = symbol(l, "xkb_keysym_to_utf8", &ok);
    xkb.mod_active = symbol(l, "xkb_state_mod_name_is_active", &ok);
    xkb.table_from_locale = symbol(l, "xkb_compose_table_new_from_locale", &ok);
    xkb.compose_new = symbol(l, "xkb_compose_state_new", &ok);
    xkb.compose_feed = symbol(l, "xkb_compose_state_feed", &ok);
    xkb.compose_status = symbol(l, "xkb_compose_state_get_status", &ok);
    xkb.compose_utf8 = symbol(l, "xkb_compose_state_get_utf8", &ok);
    xkb.compose_reset = symbol(l, "xkb_compose_state_reset", &ok);
    if (!ok || !(context = xkb.context_new(0))) return window_fail("libxkbcommon is missing, which reads keyboard layouts");
    const char *locale = NULL;
    for (int i = 0; i < 3 && (!locale || !locale[0]); i++) locale = getenv((const char *[]){"LC_ALL", "LC_CTYPE", "LANG"}[i]);
    void *made = xkb.table_from_locale(context, locale && locale[0] ? locale : "C", 0);
    compose = made ? xkb.compose_new(made, 0) : NULL;
    return true;
}

static bool take(void *map, void *with) {
    if (!map) return window_fail("the keyboard's layout cannot be read");
    if (state) xkb.state_unref(state);
    if (keymap) xkb.keymap_unref(keymap);
    keymap = map;
    state = with ? with : xkb.state_new(map);
    return state != NULL;
}

// Takes the layout in a file from the compositor, and closes the file.
uint32_t artery_keys_from_file(int32_t fd, uint32_t size) {
    char *text = mmap(NULL, size, PROT_READ, MAP_PRIVATE, fd, 0);
    close(fd);
    if (text == MAP_FAILED) return window_fail("the keyboard's layout cannot be read");
    bool good = load() && take(xkb.keymap_from_buffer(context, text, strnlen(text, size), TEXT_V1, 0), NULL);
    munmap(text, size);
    return good;
}

// Takes the layout and the state of the X server's keyboard.
uint32_t artery_keys_from_x11(void) {
    void *connection = x11_connection(), *l = library("libxkbcommon-x11.so.0");
    bool ok = l != NULL;
    xkb.x11_setup = symbol(l, "xkb_x11_setup_xkb_extension", &ok);
    xkb.x11_device = symbol(l, "xkb_x11_get_core_keyboard_device_id", &ok);
    xkb.x11_keymap = symbol(l, "xkb_x11_keymap_new_from_device", &ok);
    xkb.x11_state = symbol(l, "xkb_x11_state_new_from_device", &ok);
    if (!ok) return window_fail("libxkbcommon-x11 is missing, which reads keyboard layouts");
    if (!load() || !xkb.x11_setup(connection, 1, 0, 0, NULL, NULL, NULL, NULL)) return window_fail("the X server has no XKEYBOARD");
    int32_t device = xkb.x11_device(connection);
    void *map = xkb.x11_keymap(context, connection, device, 0);
    return take(map, map ? xkb.x11_state(map, connection, device) : NULL);
}

void artery_keys_modifiers(uint32_t depressed, uint32_t latched, uint32_t locked, uint32_t group) {
    if (state) xkb.update_mask(state, depressed, latched, locked, 0, 0, group);
}

uint32_t artery_keys_repeats(uint32_t key) { return keymap && xkb.key_repeats(keymap, key + OFFSET); }

// Whether control is held without the key that types more characters: such keys are shortcuts.
uint32_t artery_keys_shortcut(void) {
    return state && xkb.mod_active(state, "Control", MODS_EFFECTIVE) > 0 && xkb.mod_active(state, "Mod5", MODS_EFFECTIVE) <= 0;
}

// The text that pressing a key types, after compose keys. Answers its length in bytes.
uint32_t artery_keys_text(uint32_t key, uint8_t *out, size_t n) {
    if (!state || n < 16) return 0;
    char text[64] = "";
    uint32_t sym = xkb.get_sym(state, key + OFFSET);
    int len = 0;
    if (compose && sym && xkb.compose_feed(compose, sym) && xkb.compose_status(compose) != 0) {
        int status = xkb.compose_status(compose);
        if (status == COMPOSED) len = xkb.compose_utf8(compose, text, sizeof text);
        if (status == COMPOSED || status == CANCELLED) xkb.compose_reset(compose);
        if (status != COMPOSED) return 0;
    } else {
        len = xkb.get_utf8(state, key + OFFSET, text, sizeof text);
    }
    // Enter, Tab and the like are keys, not text.
    if (len <= 0 || len >= (int)sizeof text || (size_t)len > n || (uint8_t)text[0] < 32 || text[0] == 127) return 0;
    memcpy(out, text, (size_t)len);
    return (uint32_t)len;
}

void artery_keys_forget_composing(void) { if (compose) xkb.compose_reset(compose); }

// What a key has printed on it under the layout in use. Answers its length in bytes.
uint32_t artery_keys_label(uint32_t key, uint8_t *out, size_t n) {
    const uint32_t *syms;
    if (!state || n < 16) return 0;
    uint32_t layout = xkb.key_layout(state, key + OFFSET);
    if (layout == 0xFFFFFFFFu || xkb.syms_by_level(keymap, key + OFFSET, layout, 0, &syms) != 1) return 0;
    char text[16];
    int len = xkb.sym_to_utf8(syms[0], text, sizeof text);
    // The length counts the zero at the end.
    if (len <= 1 || (uint8_t)text[0] <= 32 || text[0] == 127) return 0;
    memcpy(out, text, (size_t)len - 1);
    return (uint32_t)len - 1;
}
