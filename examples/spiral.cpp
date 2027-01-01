#include <kitten.h>
int main() {
    clearPen();
    penSize(3);
    setXY(0, 0);
    penDown();
    for (int step = 1; step <= 80; step++) {
        move(4 * step);
        turn(91);
        waitSeconds(0.025);
    }
    penUp();
    return 0;
}
