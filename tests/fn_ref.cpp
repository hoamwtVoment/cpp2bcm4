#include <cstdio>
using Fn = int(int);
int inc(int n) { return n + 1; }
int triple(int n) { return n * 3; }
Fn &choose(int x) { return x ? inc : triple; }
int apply(Fn &f, int n) { return f(n); }
int count;
void tick() { ++count; }
void forward(void (*f)()) { return f(); }
int main() {
    Fn &ref = choose(1);
    forward(tick), forward(tick);
    std::printf("%d,%d,%d,%d", ref(9), apply(triple, 7), choose(0)(4), count);
}
