#include <cstdio>
int seq;
int take(int x) { seq = seq * 10 + x; return x; }
class Value {
    int a;
    int b = take(2);
    int c;
public:
    Value(int n = 1): c(take(3) + a + b), a{take(n)} { c += 4; }
    Value(int x, int y): a(x), b(y), c(x*y) {}
    int value() const { return c; }
};
int main() {
    Value v;
    Value w(3, 7);
    std::printf("%d,%d,%d", seq, v.value(), w.value());
}
