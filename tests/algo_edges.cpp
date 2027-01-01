#include <algorithm>
#include <array>
#include <cstdio>
#include <numeric>

int combine(int a, int b) { return a * 10 + b; }

int main() {
    std::array<int, 7> a{9, 4, 1, 4, -3, 4, 8};
    auto p = a.begin();
    auto q = a.end();
    std::sort(p, p);
    std::sort(q - 1, q);
    std::sort(p + 1, q - 1);
    const int *c = a.data() + 1;
    const int *e = c + 5;
    std::printf("%d,%d,%d,%d,%d,%d,%d,%d,%d;", a.front(), a.back(),
                (int)(std::lower_bound(c, e, 4) - c),
                (int)(std::upper_bound(c, e, 4) - c),
                (int)(std::lower_bound(c, e, -9) - c),
                (int)(std::lower_bound(c, e, 8) - c),
                (int)std::binary_search(c, e, 4),
                (int)std::binary_search(c, e, 5),
                (int)std::binary_search(e, e, 4));
    std::fill(p, q, 7);
    std::iota(p + 1, q - 1, 1);
    std::reverse(p + 1, q - 1);
    std::reverse(p, p);
    std::printf("%d,%d,%d,%d,%d", std::accumulate(p, q, -1),
                std::accumulate(p + 1, q - 1, 0, combine),
                (int)(std::find(p, q, 2) - p), (int)(std::find(p, q, 0) - p),
                std::accumulate(q, q, 17));
}
