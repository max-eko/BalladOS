#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "fb.h"
#include "font.h"
#include "tty.h"

static size_t row = 0;
static size_t col = 0;
static uint32_t fg = 0;
static uint32_t bg = 0;

void terminal_initialize(void) {
  row = 0;
  col = 0;
  fg = fb_pixel(framebuffer, 255, 255, 255); // White
  bg = fb_pixel(framebuffer, 0, 0, 0);       // Black
}

static void terminal_draw_char(uint8_t c, uint32_t fg, uint32_t bg) {
  volatile uint32_t *fb_ptr = framebuffer->address;
  size_t stride = framebuffer->pitch / sizeof(uint32_t);

  size_t cx = col * FONT_WIDTH;
  size_t cy = row * FONT_HEIGHT;

  for (size_t y = 0; y < FONT_HEIGHT; y++) {
    uint8_t bits = font[c][y];
    for (size_t x = 0; x < FONT_WIDTH; x++) {
      if (cx + x >= framebuffer->width || cy + y >= framebuffer->height) continue;
      bool lit = bits & (0x80u >> x);
      fb_ptr[(cy + y) * stride + cx + x] = lit ? fg : bg;
    }
  }
}

void terminal_putchar(char c) {
  if (c == '\n') {
    col = 0;
    row++;
    return;
  }

  if (col >= framebuffer->width / FONT_WIDTH) {
    col = 0;
    row++;
  }

  terminal_draw_char((uint8_t)c, fg, bg);
  col++;
}

void terminal_write(const char* data, size_t len) {
  for (size_t i = 0; i < len; i++) {
    terminal_putchar(data[i]);
  }
}

void terminal_writestring(const char* data) {
  terminal_write(data, strlen(data));
}
