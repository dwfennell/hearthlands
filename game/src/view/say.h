// Writes words into a line of the screen, and counts those too long for it, so
// that the tests can tell. No N64 calls here.
#ifndef SAY_H
#define SAY_H

#include <stdarg.h>
#include <stddef.h>

typedef struct { int count; char last[96]; } Cut;
extern Cut say_cut;                 // how many were cut short, and the last of them in full

void say_list(char *out, size_t size, const char *format, va_list args);
void say_words(char *out, size_t size, const char *format, ...) __attribute__((format(printf, 3, 4)));
#define SAY(where, ...) say_words(where, sizeof (where), __VA_ARGS__)

#endif
