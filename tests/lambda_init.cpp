int main() {
    int n = 2;
    auto f = [x = ++n]() { return x; };
    return f();
}
