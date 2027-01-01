struct Dynamic { virtual int value() { return 7; } };
int main() { Dynamic d; return d.value(); }
