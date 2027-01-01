#include <cstdio>

template<class T, int N> struct Box {
    T data[N];
    T &operator[](int i) { return data[i]; }
    T sum() const {
        T result = 0;
        for (int i = 0; i < N; ++i)
            result += data[i];
        return result;
    }
};

int main() {
    Box<int, 3> a{{2, 3, 7}};
    Box<short, 2> b{{-5, 8}};
    int &ref = a[1];
    ref += b[0];
    b[1] *= 2;
    std::printf("%d,%d,%d,%d", a.sum(), b.sum(), a[1], b[1]);
}
