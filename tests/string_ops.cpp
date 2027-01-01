#include <string>
#include <cstdio>
int main() {
    std::string a("abc");
    a.append(a);
    a += a.c_str() + 2;
    std::string b;
    b = a;
    b = b;
    b = b.c_str() + 5;
    b.push_back('z');
    b.pop_back();
    const std::string &c = b;
    std::printf("%s,%s,%c,%c,%d,", a.c_str(), c.c_str(), c.front(), c.back(), (int)c.length());
    a.resize(2);
    a.resize(5,'x');
    a.reserve(75);
    b.clear();
    std::printf("%s,%d,%d", a.c_str(), (int)b.empty(), (int)(a.capacity() >= 75));
}
