#include <stdio.h>
int count;
int tick(int v) {
    count += 1;
    return v + 1;
}
int main(void) {
    int x = -7;
    int y = 3;
    int a = 0;
    if (a && tick(1))
        a = 100;
    if (!a || tick(0))
        a += tick(3);
    printf("%d,%d,%d,%d", x / y, x % y, a, count);
    return 0;
}
