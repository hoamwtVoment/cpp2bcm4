#include <cstdio>
struct Pair { int a, b; };
int sum(int n) {
    if (n == 0) return 0;
    int data[] = {n, 2};
    auto add = [&data, n]() {
        int rest = sum(n - 1);
        return rest + data[0];
    };
    return add();
}
int main() {
    Pair p{4, 5};
    int a[] = {1, 2, 3}, total = 0;
    auto advance = [p, a, &total]() mutable {
        for (int &x : a) total += ++x;
        return ++p.a;
    };
    auto copy = advance;
    a[0] = 10;
    int n = advance();
    int m = advance();
    int k = copy();
    auto count = [&]() {
        for (int v : a) total += v;
    };
    count();
    std::printf("%d,%d,%d,%d,%d,%d,%d", n, m, k, total, p.a, a[0], sum(5));
}
