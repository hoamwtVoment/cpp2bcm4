int value(int x) { return x; }
int main(void) {
    void *p = (void *)value;
    return p != 0;
}
