#pragma once
#include <stddef.h>
void *malloc(size_t);
void *calloc(size_t, size_t);
void *realloc(void*, size_t);
void free(void*);
int abs(int);
void abort(void) __attribute__((noreturn));

// These definitions are compiled into ordinary Kitten procedures on demand.
// Move the complete object representation (including padding) in virtual RAM.
static inline void __bcm_swap_bytes(unsigned char *__a, unsigned char *__b, size_t __size) {
    for (size_t __i = 0; __i < __size; ++__i) {
        unsigned char __tmp = __a[__i];
        __a[__i] = __b[__i];
        __b[__i] = __tmp;
    }
}

// In-place heapsort avoids both recursion and a scratch allocation on the
// small virtual heap. Comparators receive addresses in the original array.
static inline void qsort(void *__base, size_t __count, size_t __size,
                         int (*__cmp)(const void *, const void *)) {
    unsigned char *__data = (unsigned char *)__base;
    size_t __start = __count / 2;
    while (__count > 1) {
        if (__start > 0) {
            --__start;  // Build the heap, starting at the last parent.
        } else {
            --__count;  // Extract the maximum into the sorted suffix.
            __bcm_swap_bytes(__data, __data + __count * __size, __size);
        }
        size_t __root = __start;
        while (__root * 2 + 1 < __count) {
            size_t __child = __root * 2 + 1;
            unsigned char *__next = __data + __child * __size;
            if (__child + 1 < __count && __cmp(__next, __next + __size) < 0) {
                ++__child;
                __next += __size;
            }
            unsigned char *__parent = __data + __root * __size;
            if (__cmp(__parent, __next) >= 0)
                break;
            __bcm_swap_bytes(__parent, __next, __size);
            __root = __child;
        }
    }
}

static inline void *bsearch(const void *__key, const void *__base, size_t __count,
                            size_t __size, int (*__cmp)(const void *, const void *)) {
    const unsigned char *__data = (const unsigned char *)__base;
    size_t __lo = 0, __hi = __count;
    while (__lo < __hi) {
        size_t __mid = __lo + (__hi - __lo) / 2;
        const unsigned char *__entry = __data + __mid * __size;
        int __order = __cmp(__key, __entry);
        if (__order == 0)
            return (void *)__entry;
        if (__order < 0)
            __hi = __mid;
        else
            __lo = __mid + 1;
    }
    return NULL;
}
