#include <cstdint>
#include <iostream>
int main() {
    uint32_t mask = 0x80000005U;
    int n = 31, negative = -43;
    unsigned high = mask >> n;
    mask <<= 4;
    unsigned flag = 1u << n;
    negative >>= 2;
    std::cout << high << "," << mask << "," << flag << "," << negative;
}
