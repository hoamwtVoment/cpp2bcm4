#include <iostream>
void step(int (&items)[4], int &n) {
    if (n < 4) {
        items[n] = n*n;
        ++n;
        step(items, n);
    }
}
int main() {
    int data[4] = {};
    int i = 0;
    step(data, i);
    int &v = data[2];
    ++v;
    std::cout << i << "," << v << "," << data[3];
}
