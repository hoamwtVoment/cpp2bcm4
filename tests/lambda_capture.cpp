#include <cstdio>
int main() {
    int x = 3, y = 4;
    auto mixed = [&x, y](int n) mutable { x += n; return ++y + x; };
    auto snapshot = [=](int n) { return x + y + n; };
    auto live = [&](int n) { return x += n; };
    auto copy = mixed;
    auto &alias = mixed;
    int a = mixed(5);
    int b = copy(2);
    int c = alias.operator()(1);
    int d = live([](int n) { return n + 1; }(9));
    auto ref = [&]() -> int & { return x; };
    ref() += 2;
    std::printf("%d,%d,%d,%d,%d,%d,%d", a, b, c, d, snapshot(2), x, y);
}
