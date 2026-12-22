#include "window.h"
#include <SDL3/SDL.h>

static SDL_Window *window;
static bool closed;
static uint64_t last;

bool window_open(const char *title, uint32_t width, uint32_t height, const char **error) {
    if (!SDL_Init(SDL_INIT_VIDEO) ||
        !(window = SDL_CreateWindow(title, (int)width, (int)height, SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY))) {
        *error = SDL_GetError();
        return false;
    }
    last = SDL_GetTicksNS();
    return true;
}

WGPUSurface window_surface(WGPUInstance instance) {
    SDL_PropertiesID p = SDL_GetWindowProperties(window);
    WGPUSurfaceDescriptor d = WGPU_SURFACE_DESCRIPTOR_INIT;
    WGPUSurfaceSourceWaylandSurface wayland = WGPU_SURFACE_SOURCE_WAYLAND_SURFACE_INIT;
    WGPUSurfaceSourceXlibWindow x11 = WGPU_SURFACE_SOURCE_XLIB_WINDOW_INIT;
    wayland.display = SDL_GetPointerProperty(p, SDL_PROP_WINDOW_WAYLAND_DISPLAY_POINTER, NULL);
    wayland.surface = SDL_GetPointerProperty(p, SDL_PROP_WINDOW_WAYLAND_SURFACE_POINTER, NULL);
    x11.display = SDL_GetPointerProperty(p, SDL_PROP_WINDOW_X11_DISPLAY_POINTER, NULL);
    x11.window = (uint64_t)SDL_GetNumberProperty(p, SDL_PROP_WINDOW_X11_WINDOW_NUMBER, 0);
    d.nextInChain = wayland.surface ? &wayland.chain : &x11.chain;
    return wayland.surface || x11.window ? wgpuInstanceCreateSurface(instance, &d) : NULL;
}

static struct { uint32_t *words; size_t room, len; } out;

static uint32_t bits(float f) {
    uint32_t word;
    SDL_memcpy(&word, &f, 4);
    return word;
}

// Leaves out what there is no room for: only a flood of events within one frame gets there.
static void put(uint32_t kind, uint32_t n, const uint32_t *words) {
    if (out.len + 2 + n > out.room) return;
    out.words[out.len] = kind;
    out.words[out.len + 1] = n;
    SDL_memcpy(out.words + out.len + 2, words, n * 4);
    out.len += 2 + n;
}

static void event(const SDL_Event *e, float dense) {
    switch (e->type) {
    case SDL_EVENT_QUIT: closed = true; break;
    // SDL's scancodes are USB HID usages.
    case SDL_EVENT_KEY_DOWN: case SDL_EVENT_KEY_UP:
        if (e->key.scancode < 256 && !e->key.repeat) put(2, 2, (uint32_t[]){e->key.scancode, e->key.down});
        break;
    case SDL_EVENT_MOUSE_BUTTON_DOWN: case SDL_EVENT_MOUSE_BUTTON_UP:
        if (e->button.button <= 5) put(3, 2, (uint32_t[]){e->button.button - 1u, e->button.down});
        break;
    case SDL_EVENT_MOUSE_MOTION:
        put(4, 4, (uint32_t[]){bits(e->motion.x * dense), bits(e->motion.y * dense), bits(e->motion.xrel * dense), bits(e->motion.yrel * dense)});
        break;
    case SDL_EVENT_MOUSE_WHEEL: put(5, 2, (uint32_t[]){bits(e->wheel.x), bits(e->wheel.y)}); break;
    case SDL_EVENT_WINDOW_FOCUS_GAINED: put(10, 1, (uint32_t[]){1}); break;
    case SDL_EVENT_WINDOW_FOCUS_LOST: put(10, 1, (uint32_t[]){0}); break;
    }
}

size_t window_poll(uint32_t *words, size_t room) {
    out.words = words;
    out.room = room;
    out.len = 0;
    int w = 0, h = 0;
    SDL_GetWindowSizeInPixels(window, &w, &h);
    uint64_t now = SDL_GetTicksNS();
    float dense = SDL_GetWindowPixelDensity(window);
    // A stall, such as a dragged window, does not throw the world forward.
    float seconds = SDL_min((float)((double)(now - last) * 1e-9), 0.1f);
    last = now;
    put(1, 4, (uint32_t[]){w > 0 ? (uint32_t)w : 1, h > 0 ? (uint32_t)h : 1, bits(seconds), bits(SDL_GetWindowDisplayScale(window))});
    SDL_Event e;
    while (SDL_PollEvent(&e)) event(&e, dense);
    return closed ? 0 : out.len;
}

void window_close(void) {
    SDL_DestroyWindow(window);
    SDL_Quit();
}
