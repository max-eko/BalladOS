#include <stdio.h>

#if defined(__is_libk)
#include <kernel/src/tty.h>
#endif

int putchar(int char) {
#if defined(__is_libk)
  terminal_putchar(char);
#else 
  // TODO: Implement stdio and the write syscall
#endif
  return 0;

}
