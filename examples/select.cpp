#include <iostream>
int calls;
int take() { ++calls; return 3; }

int main() {
    int result = 0;
    switch (int x = take(); x) {
        case 1: result = 8; break;
        case 3: result = x;
        case 4: result *= 10; break;
        default: result = 7;
    }
    if (int bonus = result / 3; bonus > 0) result += bonus;
    switch (++calls; result) {
        case 40: break;
        default: result = -1;
    }
    std::cout << result << "," << calls;
}
