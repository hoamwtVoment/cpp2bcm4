#include <stdio.h>
typedef int (*Op)(int, int);
int add(int a, int b) {
    return a + b;
}
int sub(int a, int b) {
    return a - b;
}
int mul(int a, int b) {
    return a * b;
}
Op select_op(int flag) {
    return flag ? add : &sub;
}
int apply(Op f, int x, int y) {
    return (*f)(x, y);
}
int main(void) {
    Op table[3] = {add, &sub, mul};
    int x = 7;
    for (int i = 0; i < 3; i++)
        x = table[i](x, i + 2);
    Op f = select_op(1);
    int y = apply(f, x, 5);
    f = select_op(0);
    printf("%d,%d,%d,%d", x, y, f(y, 4), f == sub);
    return 0;
}
