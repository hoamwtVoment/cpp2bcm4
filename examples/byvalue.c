#include <stdio.h>
typedef struct { int a,b; } Pair;
Pair mirror(Pair p) {
    int t = p.a;
    p.a = p.b;
    p.b = t;
    return p;
}
int main(void) {
    Pair p = {4,9};
    Pair q = mirror(p);
    Pair r = q;
    q = mirror(q);
    printf("%d,%d,%d,%d", p.a, q.a, r.a, mirror(p).b);
    return 0;
}
