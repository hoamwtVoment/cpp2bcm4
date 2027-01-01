#include <iostream>
void exchange(int &left, int &right) {
    int t = left;
    left = right;
    right = t;
}
int &pick(bool first, int &a, int &b) {
    return first ? a : b;
}
int sum(const int &a, const int &b) { return a+b; }
int main() {
    int a = 3, b = 8;
    int &alias = a;
    exchange(alias,b);
    pick(false,a,b) += 6;
    int &saved = pick(true,a,b);
    saved *= 2;
    std::cout << a << "," << b << "," << sum(a, b+1);
}
