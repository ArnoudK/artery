// The window and what the player does in it. Whatever takes SDL's place fills in these four.
#pragma once
#include <stdbool.h>
#include <stdint.h>
#include <webgpu.h>

// The words of `artery.app.Input`.
typedef struct {
    uint32_t width, height;
    float seconds, x, y, moved_x, moved_y, wheel;
    uint32_t buttons, keys[8];
} Input;
_Static_assert(sizeof(Input) == 17 * 4, "Input is 17 words");

bool window_open(const char *title, uint32_t width, uint32_t height, const char **error);
WGPUSurface window_surface(WGPUInstance instance);
// False once the player closes the window. `keys` and `buttons` hold on between calls.
bool window_poll(Input *input);
void window_close(void);
