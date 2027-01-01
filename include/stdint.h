#pragma once
typedef signed char int8_t;
typedef unsigned char uint8_t;
typedef short int16_t;
typedef unsigned short uint16_t;
typedef int int32_t;
typedef unsigned int uint32_t;
typedef long long int64_t;
typedef unsigned long long uint64_t;
#define INT8_MAX 127
#define INT8_MIN (-127-1)
#define UINT8_MAX 255
#define INT16_MAX 32767
#define INT16_MIN (-32767-1)
#define UINT16_MAX 65535
#define INT32_MAX 2147483647
#define INT32_MIN (-2147483647-1)
#define UINT32_MAX 4294967295U
#define INT32_C(x) x
#define UINT32_C(x) x##U
