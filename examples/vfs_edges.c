#include <stdio.h>

// End result: 1 if all checks pass. All paths are virtual.
int main(void) {
    FILE *missing = fopen("missing.dat", "r");
    int ok = !missing;
    FILE *a = fopen("slot", "w+");
    fputc(7, a);
    fflush(a);
    FILE *b = fopen("slot", "a+");
    fseek(b, 0, SEEK_SET);
    fputc(8, b);
    fflush(b);
    ok = ok && ftell(b) == 2 && ftell(a) == 1;
    rewind(a);
    ok = ok && fgetc(a) == 7 && fgetc(a) == 8;
    ok = ok && fgetc(a) == EOF && feof(a);
    clearerr(a);
    ok = ok && !feof(a);
    fclose(a);
    fclose(b);
    FILE *r = fopen("slot", "r");
    ok = ok && fputc(7, r) == EOF && ferror(r);
    fclose(r);
    ok = ok && remove("slot") == 0 && !fopen("slot", "r");
    printf("%d", ok);
    return 0;
}
