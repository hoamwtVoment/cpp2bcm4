#include <ctype.h>
#include <stdio.h>

int main(void) {
    const int samples[] = {
        EOF, 0, 8, '\t', '\n', '\v', '\f', '\r', 14, 31, ' ', '!', '/', '0', '9', ':',
        '@', 'A', 'F', 'G', 'Z', '[', '`', 'a', 'f', 'g', 'z', '{', '~', 127, 128, 255
    };
    int alnum = 0, alpha = 0, blank = 0, control = 0, digit = 0, graph = 0;
    int lower = 0, printable = 0, punct = 0, space = 0, upper = 0, hex = 0;
    for (int i = 0; i < (int)(sizeof samples / sizeof samples[0]); ++i) {
        int c = samples[i];
        alnum += !!isalnum(c);
        alpha += !!isalpha(c);
        blank += !!isblank(c);
        control += !!iscntrl(c);
        digit += !!isdigit(c);
        graph += !!isgraph(c);
        lower += !!islower(c);
        printable += !!isprint(c);
        punct += !!ispunct(c);
        space += !!isspace(c);
        upper += !!isupper(c);
        hex += !!isxdigit(c);
    }
    printf("%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d", alnum, alpha, blank, control,
           digit, graph, lower, printable, punct, space, upper, hex);
    return 0;
}
