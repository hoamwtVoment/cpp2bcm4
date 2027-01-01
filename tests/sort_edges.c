#include <stdlib.h>
#include <stdio.h>
int count = 0;
int cmp(const void *a, const void *b) {
    ++count;
    return *(const unsigned char *)a - *(const unsigned char *)b;
}
int main(void) {
    unsigned char data[9] = {254, 0, 2, 1, 255, 2, 127, 1, 199};
    unsigned char key = 254;
    qsort(data, 0, sizeof *data, cmp);
    int x = bsearch(&key, data, 0, sizeof *data, cmp) == NULL;
    qsort(data, 1, sizeof *data, cmp);
    int y = count;
    int z = bsearch(&key, data, 1, sizeof *data, cmp) == data;
    qsort(data, 9, sizeof *data, cmp);
    printf("%d,%d,%d;", x, y, z);
    for (int i = 0; i < 9; i++)
        printf("%d,", data[i]);
    key = 1;
    unsigned char *hit = (unsigned char *)bsearch(&key, data, 9, sizeof *data, cmp);
    key = 248;
    void *miss = bsearch(&key, data, 9, sizeof *data, cmp);
    printf("%d,%d", hit != NULL && *hit == 1, miss == NULL);
    return 0;
}
