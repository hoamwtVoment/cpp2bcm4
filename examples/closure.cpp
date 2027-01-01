#include <cstdio>

int main() {
    int total = 0, step = 2;
    auto add = [step, &total](int n) mutable {
        total += n * step;
        return ++step;
    };
    auto copy = add;
    int first = add(3);
    int second = add(4);
    int third = copy(5);
    std::printf("%d,%d,%d,%d,%d", first, second, third, total, step);
}
