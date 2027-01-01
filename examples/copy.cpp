#include <iostream>
struct Data { int n[2]; int tag; };
Data edit(Data d, int delta) {
    d.n[1] += delta;
    return d;
}
int main(){
    Data x{{10,20},1};
    Data y=x, z{};
    y.n[0]++;
    z = edit(y,5);
    y = x;
    std::cout << x.n[0] << "," << y.n[1] << "," << z.n[0] << "," << z.n[1];
}
