#include <cstdio>
int f(int n) { return n + 3; }
int RAM_read_i32(int n) { return n + 7; }
int RAM_write_32(int n) { return n * 2 + 1; }
int mouseDown() { return 1; }
int keyPressed(int n) { return n + 5; }
int main() {
    int (*fn)(int) = f;
    int n = 3;
    int *p = &n;
    std::printf("%d,%d,%d,%d,%d", fn(*p), RAM_read_i32(*p), RAM_write_32(*p),
                mouseDown(), keyPressed(*p));
}
