#include <array>
#include <cstdio>

int main() {
    std::array<int, 4> values{2, 3, 5, 7};
    for (int &x : values)
        x *= 2;
    auto copy = values;
    copy.fill(1);
    copy[2] = values.back();
    const auto &view = copy;
    int sum = 0;
    for (int x : view)
        sum += x;
    std::printf("%d,%d,%d,%d", (int)view.size(), values.front(), view[2], sum);
}
