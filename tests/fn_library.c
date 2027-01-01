#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <string.h>

int main(void) {
    double (*rounding[])(double) = {sqrt, ceil, floor, fabs};
    double (*power)(double, double) = pow;
    int (*positive)(int) = abs;
    void *(*allocate)(size_t) = malloc;
    void *(*grow)(void *, size_t) = realloc;
    void (*release)(void *) = free;
    void *(*copy)(void *, const void *, size_t) = memcpy;
    size_t (*length)(const char *) = strlen;
    int (*compare)(const char *, const char *) = strcmp;
    char *s = (char *)allocate(2);
    if (!s) return 1;
    s[0] = 'K';
    char *p = (char *)grow(s, 8);
    if (!p) {
        release(s);
        return 2;
    }
    copy(p + 1, "itten", 6);
    printf("%d,%d,%d,%d,%d,%s,%d,%d", positive(-42), (int)rounding[0](25),
           (int)rounding[1](0.5), (int)rounding[2](rounding[3](-3.5)), (int)power(3, 2),
           p, (int)length(p), compare(p, "Kitten") == 0);
    release(p);
    return 0;
}
