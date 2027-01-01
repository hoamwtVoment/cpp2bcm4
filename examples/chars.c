#include <ctype.h>
#include <stdio.h>

int main(void) {
    char input[] = "a7 Z3!";
    int letters = 0, digits = 0, spaces = 0;
    for (int i = 0; input[i]; ++i) {
        unsigned char c = input[i];
        if (isalpha(c)) {
            input[i] = (char)toupper(c);
            ++letters;
        } else if (isdigit(c)) {
            digits += c - '0';
        } else if (isspace(c)) {
            ++spaces;
        }
    }
    printf("%s:%d,%d,%d", input, letters, digits, spaces);
    return 0;
}
