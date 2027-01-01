#include <kitten.h>
int combine(int a, int b) { return a * 10 + b; }
int main() {
    int x = 0;
    do {
        ++x;
    } while (x < 4);
    kitten_say(combine(x, 2));
}
