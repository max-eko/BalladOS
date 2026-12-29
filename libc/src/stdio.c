#include <stdio.h>
#include <kernel/src/tty.h>

int printf(const char* __restrict__, ...) {
  // TODO: Implement proper printf
  return 0;
}

int putchar(int char) {
  terminal_putchar(char);
  return 0;
}

int puts(const char* str) {
  terminal_putchar(str);
  return 0;
}
