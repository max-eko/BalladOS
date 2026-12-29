#include <stdio.h>
#include <../../../kernel/src/tty.h>

int puts(const char* str) {
  terminal_writestring(str);
  return 0;
}
