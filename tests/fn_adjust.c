#include <stdio.h>
typedef int (*Op)(int);
int inc(int x) { return x + 1; }
int triple(int x) { return x * 3; }
int use(int op(int), int x) { return op(x); }
int apply(Op ops[], int a[2]) { return ops[1](ops[0](a[0])) + a[1]; }
int main(void) {
    Op table[2] = {inc, triple};
    int a[2] = {4, 7};
    int (*call)(Op *, int *) = apply;
    printf("%d,%d", call(table, a), use(triple, 5));
    return 0;
}
