#undef NDEBUG
#include <cassert>
#include <cstdio>
int checked() {
    static_assert(sizeof(unsigned) == 4, "32-bit unsigned");
    int n = 1;
    auto bump = [&n]() { return ++n; };
    assert(bump() == 2);
    int *ptr = &n;
    assert(ptr != nullptr && *ptr % 2 == 0);
    return n;
}
#define NDEBUG
#include <cassert>
int main() {
    int n = checked();
    std::printf("%d,", n);
    assert(++n == 3);
    std::printf("%d", n);
}
