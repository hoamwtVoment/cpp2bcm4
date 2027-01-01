#include <algorithm>
#include <cstdio>

int main() {
    int errors = 0;
    // All 40 ternary words up to length three, including duplicates and negatives.
    for (int n = 0, cases = 1; n <= 3; ++n, cases *= 3) {
        for (int k = 0; k < cases; ++k) {
            short a[3] = {};
            int freq[3] = {};
            int word = k;
            for (int i = 0; i < n; ++i) {
                int digit = word % 3;
                word /= 3;
                a[i] = (short)(digit - 1);
                ++freq[digit];
            }
            std::sort(a, a + n);
            int index = 0;
            for (int v = 0; v < 3; ++v)
                for (int j = 0; j < freq[v]; ++j)
                    if (a[index++] != v - 1)
                        ++errors;
        }
    }
    std::printf("%d", errors);
}
