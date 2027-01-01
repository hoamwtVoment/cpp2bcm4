#include <stdio.h>
int main(void) {
    int a[5] = {2, 5, 7, 8, 10};
    int sum = 0;
    for (int i = 0; i < 5; ++i) {
        if (a[i] % 2 == 0) sum += a[i];
    }
    printf("even sum = %d\n", sum);
    return 0;
}
