#include <cstdio>
#include <cstdlib>
using Op = int (*)(int);

int apply(Op op, int v) { return op(v); }

int main() {
    Op triple = [](int x) { return x * 3; };
    auto add = [](int x) -> int { return x + 2; };
    auto copy = add;
    Op table[] = {add, [](int x) { return x - 3; }, +[](int x) { return x * 4; }};
    int a[] = {5, -2, 1};
    std::qsort(a, 3, sizeof(int), [](const void *x, const void *y) {
        return *(const int *)x - *(const int *)y;
    });
    std::printf("%d,%d,%d,%d,%d,%d,%d,%d,%d,%d", triple(4),
                apply([](int x) { return x + 1; }, 5), add(8), table[0](10), table[1](9),
                table[2](2), table[0] == copy, a[0], a[1], a[2]);
}
