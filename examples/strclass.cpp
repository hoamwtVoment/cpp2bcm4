#include <cstdio>
#include <string>
int main() {
    std::string a = "cat";
    std::string b = a;
    b[0] = 'B';
    a += "!";
    std::printf("%s,%s,%d", a.c_str(), b.c_str(), (int)a.size());
}
