#include <cstdio>
template<class T> struct Pair {
    T a; T b;
    Pair(T &x, T y) : b(y), a(++x) {}
    T sum() const {return a+b;}
};
struct Record {
    int z;
    Record(int n);
    ~Record();
};
Record::Record(int n) : z(n) { std::printf("C%d,",z); }
Record::~Record() { std::printf(",D%d",z); }
Record global(5);
int main() {
    int n = 3;
    Pair<int> x(n, 7);
    short s = 9;
    Pair<short> y(s, 5);
    Record local(8);
    std::printf("%d,%d,%d,%d", n, x.sum(), s, y.sum());
}
