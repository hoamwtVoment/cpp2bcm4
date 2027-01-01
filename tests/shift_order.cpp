#include <cstdio>
int order;
int left() { order = order * 10 + 1; return 1; }
int right() { order = order * 10 + 2; return 31; }
int main() {
    int value = left() << right();
    int n = 1;
    int other = n << ++n;
    unsigned word = 0xffffffffu;
    word <<= n;
    std::printf("%d,%d,%d,%d,%u", value, order, n, other, word);
}
