#include <iostream>
namespace shapes {
    int area(int side) { return side * side; }
    int area(int w, int h) { return w * h; }
    int scale(int x, int by = 3) { return x * by; }
}
namespace other {
    int area(int x) { return x + 1; }
}
int main() {
    using shapes::area;
    std::cout << area(5) << "," << area(3,4) << "," << shapes::scale(7) << "," << other::area(3);
}
