#include <stdlib.h>
#include <stdio.h>
int cmp(const void *a, const void *b) {
    int x = *(const int *)a;
    int y = *(const int *)b;
    return (x > y) - (x < y);
}
int nested = 0;
int cmpnested(const void *a, const void *b) {
    int t[3] = {7, 12, -9};
    int k = 12;
    qsort(t, 3, sizeof(int), cmp);
    if (bsearch(&k, t, 3, sizeof(int), cmp) == &t[2])
        nested = 1;
    return cmp(b, a);
}
int main(void) {
    int a[5] = {-12, 2, 8, 8, 6};
    qsort(a, 5, sizeof(int), cmpnested);
    int key = 2;
    int *found = (int *)bsearch(&key, a, 5, sizeof(int), cmpnested);
    printf("%d,%d,%d,%d,%d,%d,%d", nested, a[0], a[1], a[2], a[3], a[4], (int)(found - a));
}
