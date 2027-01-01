#include <iostream>
namespace test {
    int value = 5;
    int &next(int &n = value) { ++n; return n; }
}
int main() {
    int a = 2, b = 8;
    const int &live = a < b ? a : b;
    const int &snapshot = a + 1;
    int &r = test::next();
    a = 42;
    ++r;
    std::cout << live << "," << snapshot << "," << test::value;
}
