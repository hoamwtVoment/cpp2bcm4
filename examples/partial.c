#include <stdio.h>
int main(void) {
    int n = 0, i = 0;
    for (; i < 5; i++) {
        if (i == 2) continue;
        n += i;
    }
    for (int j = 3; j > 0;) n += j--;
    for (;; ++i) {
        if (i == 8) break;
        ++n;
    }
    for (; i < 10;) ++i;
    printf("%d,%d", n, i);
    return 0;
}
