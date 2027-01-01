#include <iostream>
#include <string>
int main() {
    std::string s = "bc";
    s.push_back('d');
    for (char &c : s) --c;
    const std::string &r = s;
    int sum = 0;
    for (char c : r) sum += c;
    std::cout << r << "," << sum;
}
