#include <kitten.h>
int main() {
    int x = 0, y = -180, vy = 0;
    setSize(70);
    for (;;) {
        if (keyPressed(KEY_A) || keyPressed(KEY_LEFT)) x -= 8;
        if (keyPressed(KEY_D) || keyPressed(KEY_RIGHT)) x += 8;
        if (x < -400) x = -400;
        if (x > 400) x = 400;
        if (keyPressed(KEY_SPACE) && y == -180) vy = 18;
        vy -= 1;
        y += vy;
        if (y < -180) {
            y = -180;
            vy = 0;
        }
        setXY(x, y);
        waitSeconds(0.03);
    }
}
