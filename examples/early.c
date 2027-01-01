#include <stdio.h>
int main(void) {
    for (int i = 0; i < 5; i++) {
        if (i == 3) {
            printf("exit %d", i);
            return 0;
        }
    }
    printf("wrong branch");
    return 1;
}
