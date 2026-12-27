/*
* TODO: Implement NULL checking inside of fb_printf and fb_writef when converting to syscalls or libc functions
* TODO: Implement full printf functionality inside fb_printf
*/

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdnoreturn.h>
#include <limine.h>

#include "font.h"
#include "driver/keyboard.h"

// Set the base revision to 6, this is recommended as this is the latest base
// revision described by the Limine boot protocol specification. See
// specification for further info.
__attribute__((used, section(".limine_requests")))
static volatile uint64_t limine_base_revision[] = LIMINE_BASE_REVISION(6);

// The Limine requests can be placed anywhere, but it is important that the
// compiler does not optimise them away, so, usually, they should be made
// volatile or equivalent, _and_ they should be accessed at least once or
// marked as used with the "used" attribute as done here.
__attribute__((used, section(".limine_requests")))
static volatile struct limine_framebuffer_request framebuffer_request = {
    .id = LIMINE_FRAMEBUFFER_REQUEST_ID,
    .revision = 0
};

// Finally, define the start and end markers for the Limine requests. These can
// also be moved anywhere, to any .c file, as seen fit.

__attribute__((used, section(".limine_requests_start")))
static volatile uint64_t limine_requests_start_marker[] = LIMINE_REQUESTS_START_MARKER;

__attribute__((used, section(".limine_requests_end")))
static volatile uint64_t limine_requests_end_marker[] = LIMINE_REQUESTS_END_MARKER;

// Halt and catch fire function.
static noreturn void hcf(void) {
  for (;;) {
#if defined(__x86_64__)
    asm volatile ("hlt" ::: "memory");
#elif defined(__aarch64__) || defined(__riscv)
    asm volatile ("wfi" ::: "memory");
#elif defined(__loongarch64)
    asm volatile ("idle 0" ::: "memory");
#endif
  }
}

size_t row = 0;
size_t col = 0;

// Scale an 8-bit colour channel value to the size the framebuffer gives the
// channel and move it into place within a pixel.
static uint32_t fb_channel(uint8_t value, uint8_t mask_size, uint8_t mask_shift) {
  uint64_t max = ((uint64_t)1 << mask_size) - 1;
  return (uint32_t)((value * max / 255) << mask_shift);
}

// Build a pixel from 8-bit red, green, and blue values following the channel
// layout of the framebuffer.
static uint32_t fb_pixel(struct limine_framebuffer *fb, uint8_t red, uint8_t green, uint8_t blue) {
  return fb_channel(red, fb->red_mask_size, fb->red_mask_shift)
    | fb_channel(green, fb->green_mask_size, fb->green_mask_shift)
    | fb_channel(blue, fb->blue_mask_size, fb->blue_mask_shift);
}

// Print a nice pattern to a framebuffer as an example.
static void fb_pattern(struct limine_framebuffer *fb) {
  volatile uint32_t *fb_ptr = fb->address;
  for (size_t y = 0; y < fb->height; y++) {
    for (size_t x = 0; x < fb->width; x++) {
      uint8_t blue = x * 255 / fb->width;
      uint8_t green = y * 255 / fb->height;
      fb_ptr[y * (fb->pitch / 4) + x] = fb_pixel(fb, 0, green, blue);
    }
  }
}

// Draw a single character at the given pixel position.
static void fb_putchar(struct limine_framebuffer *fb, uint8_t c, size_t cx, size_t cy, uint32_t fg, uint32_t bg) {
  volatile uint32_t *fb_ptr = fb->address;
  size_t stride = fb->pitch / sizeof(uint32_t);

  for (size_t y = 0; y < FONT_HEIGHT; y++) {
    uint8_t bits = font[c][y];
    for (size_t x = 0; x < FONT_WIDTH; x++) {
      if (cx + x >= fb->width || cy + y >= fb->height) continue;
      bool lit = bits & (0x80u >> x);
      fb_ptr[(cy + y) * stride + cx + x] = lit ? fg : bg;
    }
  }
}

size_t strlen(const unsigned char* str) {
  size_t i = 0;
  while (str[i] != '\0') {
    i++;
  }
  return i;
}

static void fb_writef(struct limine_framebuffer *fb, const uint8_t* string, size_t sx, size_t sy, uint32_t fg, uint32_t bg) {
  size_t x = sx;
  size_t y = sy;
  size_t len = strlen(string);

  for (size_t i = 0; i < len; i++) {
    if (string[i] == '\n') {
      x = 0;
      y += FONT_HEIGHT;
      col = 0;
      row++;
    } else {
      if (col >= fb->width / FONT_WIDTH) {
        x = 0;
        y += FONT_HEIGHT;
        col = 0;
        row++;
      }
      fb_putchar(fb, string[i], x, y, fg, bg);
      x += FONT_WIDTH;
      col++;
    }
  }
}

static void fb_printf(struct limine_framebuffer *fb, const char* str) {
  uint32_t fg = fb_pixel(fb, 255, 255, 255);
  uint32_t bg = fb_pixel(fb, 0, 0, 0);
  fb_writef(fb, str, col * FONT_WIDTH, row * FONT_HEIGHT, fg, bg);
}

// The following will be our kernel's entry point. If renaming kmain() to
// something else, make sure to change the linker script accordingly.
void kmain(void) {
  // Ensure the bootloader actually understands our base revision (see spec).
  if (LIMINE_BASE_REVISION_SUPPORTED(limine_base_revision) == false) {
    hcf();
  }

  // Ensure we got a framebuffer.
  if (framebuffer_request.response == NULL
    || framebuffer_request.response->framebuffer_count < 1) {
      hcf();
    }

  // Print the pattern to every framebuffer.
  for (size_t i = 0; i < framebuffer_request.response->framebuffer_count; i++) {
    struct limine_framebuffer *framebuffer = framebuffer_request.response->framebuffers[i];

    // Ensure the framebuffer has 32-bit RGB pixels, the only kind we
    // handle.
    if (framebuffer->memory_model != LIMINE_FRAMEBUFFER_RGB || framebuffer->bpp != 32) {
      hcf();
    }

    fb_printf(framebuffer, "Hello, world! \n");
    fb_printf(framebuffer, "...and hello kernel too! \n");
  }

  // We're done, just hang...
  hcf();
}
