#include <iostream>
struct Line { int a, b; };
int main() {
    int v[5] = {1,2,3,4,5};
    for(auto &x : v){
        if (x == 2) continue;
        x *= 10;
    }
    int sum = 0;
    for (auto n : v) {
        if(n == 40) break;
        sum += n++;
    }
    Line lines[2] = {{1,2},{3,4}};
    for (Line &line : lines) line.a += line.b;
    for (Line copy : lines) sum += ++copy.a;
    std::cout << sum << "," << v[0] << "," << lines[0].a;
}
