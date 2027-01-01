#include <stdio.h>

int main(void) {
    FILE *f = fopen("save.bin", "wb");
    if (f) {
        for (int n = 1; n <= 5; ++n)
            fputc(n * n, f);
        fclose(f);
    }
    FILE *in = fopen("save.bin", "rb");
    int sum = 0;
    if (in) {
        int x;
        while ((x = fgetc(in)) != EOF)
            sum += x;
        fclose(in);
    }
    printf("sum = %d", sum);
    return 0;
}
