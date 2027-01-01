#include <stdio.h>
#include <stdint.h>
int main(void) {
    uint32_t x = UINT32_MAX, y = 0xfffffffdu;
    uint8_t a = 250;
    a += 11;
    uint16_t b = 0;
    --b;
    int8_t s = (int8_t)b;
    uint32_t before = x++;
    printf("%u,%u,%d,%d,%d,%u", before, x, a, b, s, before * y);
    return 0;
}
