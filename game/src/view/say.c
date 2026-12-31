#include <stdio.h>
#include "say.h"

Cut say_cut;

void say_list(char *out, size_t size, const char *format, va_list args)
{
    va_list again;
    va_copy(again, args);
    if (vsnprintf(out, size, format, args) >= (int)size) {
        say_cut.count++;
        vsnprintf(say_cut.last, sizeof say_cut.last, format, again);
    }
    va_end(again);
}

void say_words(char *out, size_t size, const char *format, ...)
{
    va_list args;
    va_start(args, format);
    say_list(out, size, format, args);
    va_end(args);
}
