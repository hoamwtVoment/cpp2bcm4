#pragma once
#include <stddef.h>
typedef struct _KittenFile FILE;
#define EOF (-1)
#define NULL 0
#define SEEK_SET 0
#define SEEK_CUR 1
#define SEEK_END 2
FILE *fopen(const char*, const char*);
int fclose(FILE*);
int fgetc(FILE*);
int fputc(int,FILE*);
int fputs(const char*,FILE*);
size_t fread(void*,size_t,size_t,FILE*);
size_t fwrite(const void*,size_t,size_t,FILE*);
int fseek(FILE*,long,int);
long ftell(FILE*);
void rewind(FILE*);
int feof(FILE*);
int ferror(FILE*);
void clearerr(FILE*);
int fflush(FILE*);
int remove(const char*);
#define putc(c,f) fputc(c,f)
#define getc(f) fgetc(f)
int printf(const char*, ...);
int puts(const char*);
int scanf(const char*, ...);
