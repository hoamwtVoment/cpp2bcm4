#include <cstdlib>
#include <cstdio>
struct Rec {
    unsigned char k, v, p;
};
int cmp(const void *a, const void *b) {
    return static_cast<const Rec *>(a)->k - static_cast<const Rec *>(b)->k;
}
int main() {
    Rec data[4] = {{31, 11, 21}, {8, 12, 22}, {7, 13, 23}, {6, 14, 24}};
    auto sort_fn = &std::qsort;
    auto find_fn = &std::bsearch;
    sort_fn(data, 4, sizeof(Rec), cmp);
    Rec key{31, 0, 0};
    auto last = static_cast<const Rec *>(find_fn(&key, data, 4, sizeof(Rec), cmp));
    key.k = 6;
    auto first = static_cast<const Rec *>(find_fn(&key, data, 4, sizeof(Rec), cmp));
    std::printf("%d,%d,%d,%d,%d,%d", first == data, first->v, first->p, last == data + 3, last->v,
                last->p);
}
