#include <kitten.h>

int twice(int n) {
    return n * 2;
}

int main() {
    int sum = 0;
    for (int i = 1; i <= 5; ++i)
        sum += twice(i);
    kitten_say(sum);
    return 0;
}
