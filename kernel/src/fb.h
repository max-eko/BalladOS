#ifndef KERNEL_FB_H
#define KERNEL_FB_H

#include <stdint.h>
#include <limine.h>

extern struct limine_framebuffer *framebuffer;

// Build a pixel from 8-bit red, green, and blue values following the channel
// layout of the framebuffer.
uint32_t fb_pixel(struct limine_framebuffer *fb, uint8_t red, uint8_t green, uint8_t blue);

#endif
