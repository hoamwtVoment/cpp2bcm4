#include <stdio.h>
typedef int (*Operation)(int);
int odd(int n);
int even(int n);
Operation calls[2] = {even, odd};
int odd(int n) {
    int saved = n;
    if (!n)
        return 0;
    int v = calls[0](n - 1);
    return saved + v;
}
int even(int n) {
    int saved = n;
    if (!n)
        return 0;
    int v = calls[1](n - 1);
    return saved * 2 + v;
}
int main(void) {
    printf("%d,%d", calls[0](6), calls[1](6));
    return 0;
}
