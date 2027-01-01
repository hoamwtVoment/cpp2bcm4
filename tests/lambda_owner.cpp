#include <cstdio>
#include <string>

int main() {
    std::string text("A");
    int step = 1;
    auto add = [&text, step](char ch) mutable {
        text.push_back(ch);
        return (int)text.size() + step++;
    };
    auto copy = add;
    int a = add('B');
    int b = add('C');
    int c = copy('D');
    std::printf("%s,%d,%d,%d,%d", text.c_str(), a, b, c, step);
}
