#include <iostream>
struct Point {
    int x, y;
    void shift(int dx, int dy = 1) { x += dx; this->y += dy; }
    int dot(const Point &b) const { return x * b.x + y * b.y; }
    int total() const;
};
int Point::total() const { return x + y; }
int main() {
    Point a{2, 3}, b{4,5};
    Point *p = &a;
    p->shift(1);
    b.shift(2,3);
    std::cout << a.dot(b) << "," << p->total() << "," << b.total();
}
