#include <stdio.h>
int main(void) {
    int a[2][3] = {{1, 2, 3}, {4, 5, 6}};
    int sum = 0;
    for (int row = 0; row < 2; row++) {
        for (int col = 0; col < 3; col++) sum += a[row][col];
    }
    printf("%d", sum);
    return 0;
}
