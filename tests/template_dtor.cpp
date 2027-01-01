template<class T> struct Holder { T t; Holder(T n): t(n) {} ~Holder() { t=0; } };
int main() { Holder<int> a(3); }
