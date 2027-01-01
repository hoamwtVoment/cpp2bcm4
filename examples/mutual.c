#include <stdio.h>
int odd(int n);
int even(int n) {
    int keep = n;
    if (!n) return 1;
    int value = odd(n - 1);
    return keep == n && value;
}
int odd(int n) {
    if (!n) return 0;
    return even(n - 1);
}
int main(void) {
    printf("%d,%d", odd(9), even(9));
    return 0;
}
