#include <string>
#include <cstdio>
int main() {
    int sum = 0;
    for (int i=0; i<10; ++i) {
        std::string large(7, 'K');
        large.reserve(700);
        if (i % 2 == 0) continue;
        sum += (int)large.size();
    }
    std::string s("a\0x", 3);
    s += 'y';
    std::printf("%d,%d,%d,%c,%c", sum, (int)s.size(), (int)s[1], s[2], s.back());
}
