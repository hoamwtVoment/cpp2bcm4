#include <iostream>
using Action = void (*)(int &, int);
struct Change {
    Action action;
    int value;
    static void scale(int &x, int m) { x *= m; }
};
void increase(int &x, int y) {
    x += y;
}
void run(Change change, int &v) {
    change.action(v, change.value);
}
int main() {
    Change steps[3] = {{increase, 3}, {&Change::scale, 5}, {increase, -8}};
    int x = 2;
    for (const Change &s : steps)
        run(s, x);
    std::cout << x << "," << (steps[1].action == Change::scale);
}
