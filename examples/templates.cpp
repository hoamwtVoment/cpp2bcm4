#include <cstdio>

template<class T> T scale(T x) { return x + x; }
template<> int scale(int x) { return x * 3; }

template<int N, class T> T repeat(T x) {
    if constexpr (N == 0)
        return 0;
    else
        return x + repeat<N - 1>(x);
}

int main() {
    int (*callback)(int) = scale<int>;
    int x = 4;
    std::printf("%d,%g,%d,%d", scale(3), scale(2.5), repeat<3>(x), callback(x));
}
