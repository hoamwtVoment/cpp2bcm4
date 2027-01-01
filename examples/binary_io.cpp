#include <cstdio>
#include <iostream>
int main(){
    int src[4] = {-300, 200000, 77, 9};
    int dst[5] = {};
    std::FILE *f = std::fopen("slot.dat", "w+b");
    if (f) {
        int wrote = std::fwrite(src, sizeof(int), 4, f);
        std::rewind(f);
        int read = std::fread(dst, sizeof(int), 5, f);
        std::cout << wrote << "/" << read << ":" << dst[0] << "," << dst[1] << "," << dst[2] << "," << dst[3];
        std::fclose(f);
    }
}
