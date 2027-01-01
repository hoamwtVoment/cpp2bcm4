#include <stdio.h>
int inc(int n) {
    n += 5;
    return ++n;
}
int sum(int *a, int n) {
    int total = 0;
    while (n-- > 0) total += *a++;
    return total;
}
int main(void) {
    int arr[] = {4,5,6};
    int value = 1;
    printf("%d,%d,%d", inc(value), value, sum(arr, 3));
    return 0;
}
