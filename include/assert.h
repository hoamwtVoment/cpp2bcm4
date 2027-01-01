// The active macro depends on NDEBUG at *each* inclusion of <assert.h>.
#ifndef __BCM_ASSERT_DECLARED
#define __BCM_ASSERT_DECLARED
void __bcm_assert(int, const char *);
#ifndef __cplusplus
#define static_assert _Static_assert
#endif
#endif
#undef assert
#ifdef NDEBUG
#define assert(condition) ((void)0)
#elif defined(__cplusplus)
#define assert(condition) __bcm_assert(static_cast<bool>(condition), #condition)
#else
#define assert(condition) __bcm_assert(!!(condition), #condition)
#endif
