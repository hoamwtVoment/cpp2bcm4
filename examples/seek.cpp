#include <cstdio>
#include <iostream>

int main() {
    std::FILE *f = std::fopen("demo.txt", "w+");
    if (f) {
        std::fputs("ABC", f);
        std::fseek(f, -1, SEEK_END);
        std::fputc('Z', f);
        std::rewind(f);
        int a = std::fgetc(f);
        int b = std::fgetc(f);
        int c = std::fgetc(f);
        std::cout << a << "," << b << "," << c;
        std::fclose(f);
    }
}
