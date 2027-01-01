#include <iostream>
int main() {
    int i = 0, sum = 0;
    while (i < 20) {
        i++;
        if (i == 3) continue;
        if (i == 8) break;
        sum += i;
    }
    std::cout << "sum = " << sum << std::endl;
}
