#undef NDEBUG
#include <assert.h>
#include <stdio.h>
static_assert(sizeof(int) == 4, "32-bit int");
int calls;
int next(void) { return ++calls; }
void enabled(void) {
    assert(next() == 1 && calls > 0);
    assert(calls == 1 || next() > 1);
    printf("%d,", calls);
}
#define NDEBUG
#include <assert.h>
void disabled(void) {
    assert(next() == 2);
    printf("%d,", calls);
}
#undef NDEBUG
#include <assert.h>
int main(void) {
    enabled();
    disabled();
    assert(next() == 2);
    printf("%d", calls);
    return 0;
}
