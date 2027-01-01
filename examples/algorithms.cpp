#include <iostream>
#include <cstdlib>
#include "score_ops.hpp"
int main() {
    int a[6] = {4, -2, 9, 4, 7, 1};
    std::qsort(a, 6, sizeof(int), score::desc);
    int key = 7;
    auto p = static_cast<const int *>(std::bsearch(&key, a, 6, sizeof(int), score::desc));
    std::cout << a[0] << "," << a[1] << "," << a[5] << "," << (p - a) << "," << score::sum(a, 6);
}
