#include <cstdio>
int logbook;
struct Guard {
    int id;
    Guard(int x) : id(x) {}
    ~Guard() { logbook = logbook * 10 + id; }
};
int run() {
    Guard a(1);
    { Guard b(2); Guard c(3); }
    for (int i = 4; i < 7; ++i) {
        Guard d(i);
        if (i == 4) continue;
        Guard e(7);
        if (i == 5) break;
    }
    return logbook;
}
int main() {
    int before = run();
    std::printf("%d,%d", before, logbook);
}
