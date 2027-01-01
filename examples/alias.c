#include <stdio.h>
void swap(int *a, int *b) {
    int temp = *a;
    *a = *b;
    *b = temp;
}
int main(void) {
    int x = -37, y = 1245;
    swap(&x, &y);
    int *alias = &x;
    *alias += 7;
    printf("%d,%d", x, y);
    return 0;
}
