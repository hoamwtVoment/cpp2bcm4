#include <stdio.h>
int next(void) {
    static int value = 1;
    value *= 2;
    return value;
}
int main(void) {
    int total = 0;
    for (int i = 0; i < 6; ++i) total += next();
    printf("%d", total);
    return 0;
}
