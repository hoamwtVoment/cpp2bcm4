#include <cstdio>
struct Counter {
    int n;
    void add(int delta) { n += delta; }
    int run(int step) {
        auto byPointer = [this, step]() { add(step); return this->n; };
        auto byCopy = [*this, step]() mutable { this->add(step); return ++n; };
        auto clone = byCopy;
        auto implicit = [=]() { return n; };
        int a = byPointer();
        int b = byCopy();
        int c = byCopy();
        int d = clone();
        std::printf("%d,%d,%d,%d,%d,", a, b, c, d, implicit());
        return n;
    }
};
int main() {
    Counter c{3};
    int value = c.run(2);
    std::printf("%d", value);
}
