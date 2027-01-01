#include <stdio.h>
#include <string.h>
int main(void) {
    char data[] = "kitten";
    char *p = data + 2;
    int n = strlen(p);
    *p = 0;
    int m = strlen(data);
    printf("%d,%d", n, m);
    return 0;
}
