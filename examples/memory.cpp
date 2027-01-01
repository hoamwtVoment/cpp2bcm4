#include <cstring>
#include <iostream>
#include <cstdint>
int main() {
    int32_t n = 0x12345678;
    unsigned char *bytes = (unsigned char *)&n;
    bytes[1] = 0xAB;
    unsigned char data[5] = {1, 2, 3, 4, 5};
    std::memmove(data + 1, data, 4);
    unsigned char copy[5];
    std::memcpy(copy, data, sizeof(data));
    std::cout << n << "," << (int)copy[4] << "," << std::memcmp(data, copy, 5);
}
