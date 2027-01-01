#include <iostream>
int fib(int n) {
    if (n < 2) return n;
    int left = fib(n - 1);
    int right = fib(n - 2);
    return left + right;
}
int factorial(int n) {
    int local = n;
    int *saved = &local;
    if (n <= 1) return 1;
    int smaller = factorial(n - 1);
    return *saved * smaller;
}
int main() {
    std::cout << fib(8) << "," << factorial(7);
}
