#include <cstdio>
int events;
struct Guard { int x; ~Guard() { events = events * 10 + x; } };
struct Plain { int a=2; int b=a+1; ~Plain(){ events=events*10+b; } };
struct Value { int n; Value(int k) : n(k) {} };
int main() {
    {
        Guard x{4};
        Plain y;
        Value p(12), q=p;
        p.n++;
        Value r(2);
        r = q;
        std::printf("%d,%d,%d,", p.n, q.n, r.n);
    }
    std::printf("%d", events);
}
