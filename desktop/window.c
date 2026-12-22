#include "window.h"
#include <SDL3/SDL.h>

static SDL_Window *window;
static Input state;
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

bool window_poll(Input *input) {
    state.moved_x = state.moved_y = state.wheel = 0;
    float dense = SDL_GetWindowPixelDensity(window);
    SDL_Event e;
    while (SDL_PollEvent(&e)) {
        switch (e.type) {
        case SDL_EVENT_QUIT: return false;
        case SDL_EVENT_MOUSE_MOTION:
            state.x = e.motion.x * dense;
            state.y = e.motion.y * dense;
            state.moved_x += e.motion.xrel * dense;
            state.moved_y += e.motion.yrel * dense;
            break;
        case SDL_EVENT_MOUSE_WHEEL: state.wheel += e.wheel.y; break;
        case SDL_EVENT_MOUSE_BUTTON_DOWN: case SDL_EVENT_MOUSE_BUTTON_UP:
            // SDL counts left, middle and right from 1.
            if (e.button.button <= 3) {
                uint32_t bit = 1u << (e.button.button - 1);
                state.buttons = e.button.down ? state.buttons | bit : state.buttons & ~bit;
            }
            break;
        case SDL_EVENT_KEY_DOWN: case SDL_EVENT_KEY_UP:
            // SDL's scancodes are USB HID usages.
            if (e.key.scancode < 256) {
                uint32_t bit = 1u << (e.key.scancode % 32), *word = &state.keys[e.key.scancode / 32];
                *word = e.key.down ? *word | bit : *word & ~bit;
            }
            break;
        case SDL_EVENT_WINDOW_FOCUS_LOST:
            // Nobody tells us of a release while another window has the keys.
            state.buttons = 0;
            SDL_memset(state.keys, 0, sizeof state.keys);
            break;
        }
    }
    int w = 0, h = 0;
    SDL_GetWindowSizeInPixels(window, &w, &h);
    state.width = w > 0 ? (uint32_t)w : 1;
    state.height = h > 0 ? (uint32_t)h : 1;
    uint64_t now = SDL_GetTicksNS();
    // A stall, such as a dragged window, does not throw the world forward.
    state.seconds = SDL_min((float)((double)(now - last) * 1e-9), 0.1f);
    last = now;
    *input = state;
    return true;
}

void window_close(void) {
    SDL_DestroyWindow(window);
    SDL_Quit();
}
