#include <iostream>
struct Cell {
    int value;
};
Cell twice(Cell c) {
    c.value *= 2;
    return c;
}
Cell increment(Cell c) {
    ++c.value;
    return c;
}
using Transform = Cell (*)(Cell);
int &left(int &a, int &b) {
    return a;
}
int &right(int &a, int &b) {
    return b;
}
int main() {
    Transform f = &twice;
    Cell c{9};
    Cell d = f(c);
    f = increment;
    d = f(d);
    int &(*pick)(int &, int &) = right;
    pick(c.value, d.value) += 3;
    pick = left;
    std::cout << pick(c.value, d.value) << "," << d.value;
}
