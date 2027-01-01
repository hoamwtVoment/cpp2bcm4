#include <iostream>
struct Point { int x; int y; };
void adjust(Point *p, int dx) {
    p->x += dx;
    p->y -= dx;
}
int main() {
    Point pts[2] = {{10, -5}, {7, 8}};
    adjust(&pts[0], 3);
    adjust(pts + 1, -2);
    std::cout << pts[0].x << "," << pts[0].y << "," << pts[1].x << "," << pts[1].y;
}
