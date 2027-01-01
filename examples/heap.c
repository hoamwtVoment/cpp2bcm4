#include <stdio.h>
#include <stdlib.h>

int main(void) {
    int *values = calloc(4, sizeof(int));
    int total = 0;
    if (values != NULL) {
        for (int i = 0; i < 4; ++i) values[i] += (i + 1) * 10;
        int *next = realloc(values, 8 * sizeof(int));
        if (next) {
            values = next;
            for (int i = 4; i < 8; ++i) *(values + i) = (i + 1) * 10;
            for (int *it = values; it != values + 8; ++it) total += *it;
        }
        free(values);
    }
    printf("heap sum = %d", total);
    return 0;
}
