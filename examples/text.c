#include <stdio.h>
#include <string.h>

int main(void) {
    char buf[32], head[6];
    strcpy(buf, "Hello");
    strcat(buf, " World");
    strncpy(head, buf, 5);
    head[5] = '\0';
    char *space = strchr(buf, ' ');
    int ok = !strcmp(head, "Hello") && !strncmp(head, buf, 3);
    printf("%s:%s:%c:%d", head, space + 1, buf[1], ok);
    return 0;
}
