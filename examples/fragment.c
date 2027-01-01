#include <stdio.h>
#include <stdlib.h>
int main(void) {
    int *a = malloc(1024);
    int *b = malloc(1024);
    int *c = malloc(2048);
    *c = -1234;
    free(a);
    free(b);
    int *d = malloc(2048);
    int *other = realloc(c, 5000);
    int ok = d != NULL && other == NULL && *c == -1234;
    free(c);
    free(d);
    int *whole = malloc(4096);
    printf("%d", ok && whole != NULL);
    free(whole);
    return 0;
}
