#include <stdio.h>
int main(void) {
    int sum = 0, hits = 0;
    for (int i = 0; i < 7; ++i) {
        switch (i) {
            case 0: case 1: sum += 3; break;
            default: sum += 10;
            case 5: sum += 2; break;
            case 2: continue;
            case 3:
                switch (sum) {
                    case 6: sum += 100; continue;
                    default: break;
                }
                sum += 99;
                break;
        }
        ++hits;
    }
    printf("%d,%d", sum, hits);
    return 0;
}
