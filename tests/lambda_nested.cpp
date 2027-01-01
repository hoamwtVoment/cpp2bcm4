int main() {
    auto f = [](int n) { return [n]() { return n; }(); };
    return f(2);
}
