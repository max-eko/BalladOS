#include <string.h>
#include <stddef.h>
#include <stdint.h>

#ifdef memcpy
#  undef memcpy
#endif
void *memcpy(void *restrict dest, const void *restrict src, size_t n) {
  uint8_t *pdest = dest;
  const uint8_t *psrc = src;

  for (size_t i = 0; i < n; i++) {
    pdest[i] = psrc[i];
  }

  return dest;
}
