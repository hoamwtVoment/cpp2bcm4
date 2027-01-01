#include <stdio.h>
using Op = int (*)(int);
int n, x;
int increment(int v) {
    return v + 1;
}
int decrement(int v) {
    return v - 1;
}
Op choose(int flag) {
    return flag ? increment : decrement;
}
int add(int v) {
    return n += v;
}
int &slot(int v) {
    n = n * 10 + v;
    return x;
}
int rhs() {
    n = n * 10 + 2;
    return 3;
}
int noisy(int v) {
    printf("A");
    return v;
}
const char *word(int b) {
    if (b)
        return "hi";
    return b ? "x" : "end";
}
int main() {
    printf("%d,", choose(0)(9));
    Op cb = add;
    cb(1), cb(2);
    printf("%d,", n);
    n = 0;
    int &(*lhs)(int) = slot;
    int (*r)() = rhs;
    lhs(1) = r();
    printf("%d,%d,", n, x);
    Op keyPressed = increment;
    printf("%d,", keyPressed(9));
    int (*mouseDown)() = rhs;
    printf("%d,", mouseDown());
    Op print = noisy;
    printf("X%dY,", print(9));
    auto text = word;
    printf("%s,%s", text(1), text(0));
}
