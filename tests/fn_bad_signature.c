typedef int (*Op)(int);
int other(void) { return 3; }
int main(void) {
    Op f = (Op)other;
    return f(2);
}
