#include <cassert>
#include <cstdio>
#include <cstdlib>

int divide(int value, int divisor) {
    assert(divisor != 0);
    return value / divisor;
}
int main() {
    int mode = 0;
    std::scanf("%d", &mode);
    if (mode == 2) std::abort();
    std::printf("%d", divide(84, mode == 1 ? 0 : 2));
}
