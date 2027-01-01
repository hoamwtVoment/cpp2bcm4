#include <algorithm>
#include <cstdio>
#include <numeric>

int main() {
    int a[] = {6, 1, 8, -2, 6, 4};
    std::sort(a, a + 6);
    auto first = std::lower_bound(a, a + 6, 6);
    int total = std::accumulate(a, a + 6, 0);
    std::printf("%d,%d,%d,%d", a[0], a[5], (int)(first - a), total);
}
