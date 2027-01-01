#include <stdint.h>
#include <stdio.h>
int main(void) {
    uint32_t a = 0xFACEB00CU, b = 0x13579BDFU;
    uint32_t x = (a & b) ^ (a | b);
    x ^= a;
    x |= 0x01010101U;
    x &= ~0x00000F00U;
    printf("%X/%x/%o", x, ~b, b & 255U);
    return 0;
}
