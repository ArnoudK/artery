// The window and what the player does in it. Whatever takes SDL's place fills in these four.
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <webgpu.h>

bool window_open(const char *title, uint32_t width, uint32_t height, const char **error);
WGPUSurface window_surface(WGPUInstance instance);
// Writes the events of `artery.app.Input.read` since the last call, and answers how many words they
// are, or 0 once the player closes the window.
size_t window_poll(uint32_t *words, size_t room);
void window_close(void);
