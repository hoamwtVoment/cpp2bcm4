#include <stdio.h>
#include <stdlib.h>
struct Row {
    int id, score;
};
int compare(const void *a, const void *b) {
    const struct Row *x = (const struct Row *)a;
    const struct Row *y = (const struct Row *)b;
    return (x->id > y->id) - (x->id < y->id);
}
int main(void) {
    struct Row rows[5] = {{5, 3}, {-8, 7}, {7, 6}, {4, 9}, {1, 8}};
    qsort(rows, 5, sizeof(rows[0]), compare);
    struct Row key = {4, 0};
    struct Row *hit = (struct Row *)bsearch(&key, rows, 5, sizeof(rows[0]), compare);
    key.id = 2;
    void *miss = bsearch(&key, rows, 5, sizeof(rows[0]), compare);
    printf("%d,%d,%d,%d,%d", rows[0].id, rows[4].id, hit->score, (int)(hit - rows), miss == NULL);
    return 0;
}
