#include <stdio.h>
#include <kernel/src/tty.h>

int putchar(int char) {
  terminal_putchar(char);
  return 0;
}
