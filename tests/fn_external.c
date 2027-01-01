extern int foreign(int);
int main(void) {
    int (*fn)(int) = foreign;
    return fn(7);
}
