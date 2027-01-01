// Kitten-only diagnostic fixture. Never execute the invalid calls natively.
#include <stdio.h>
#include <string.h>
int twice(int n) { return n * 2; }
int different(void) { return 7; }
int main(void) {
    int mode = 0;
    scanf("%d", &mode);
    int (*f)(int) = twice;
    int (*other)(void) = different;
    if (mode == 1) f = NULL;
    if (mode == 2) memcpy(&f, &other, sizeof f);
    // Only mode 0 should reach the final print.
    int result = f(21);
    printf("%d", result);
    return 0;
}
