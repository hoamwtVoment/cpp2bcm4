// Compile to Kitten with --check-ub only. Do not run this as native code.
// Pick 0 for a defined path, 1..13 for diagnostic examples.
#include <stdio.h>
#include <limits.h>
#include <stdlib.h>
int main(void) {
    int mode = 0;
    scanf("%d", &mode);
    int i = 2, a[2] = {3,5};
    int zero = 0, big = INT_MAX, low = INT_MIN, minus = -1;
    int *p = (int*)malloc(2 * sizeof(int));
    if (!p) return 1;
    p[0] = 20;
    p[1] = 22;
    switch(mode) {
        case 1: printf("%d", 123 / zero); break;
        case 2: printf("%d", a[i]); break;
        case 3: ++big; break;
        case 4: { int *q = NULL; *q = 12; break; }
        case 5: p[i] = 17; break;
        case 6: free(p); printf("%d", p[0]); return 0;
        case 7: free(p); free(p); return 0;
        case 8: printf("%d", low % minus); break;
        case 9: printf("%d", i >> minus); break;
        case 10: printf("%d", minus << i); break;
        case 11: printf("%d", big << 1); break;
        case 12: printf("%d", abs(low)); break;
        case 13: { int (*fn)(int) = abs; printf("%d", fn(low)); break; }
        default: printf("%d", p[0]+p[1]);
    }
    free(p);
    return 0;
}
