// term.cpp - keeps the last few KB of output for the web page

#include <stdarg.h>
#include "term.h"

#define TERM_MAX  8192          // keep at most the last 8 KB of text

static String   buffer;         // the kept text
static uint32_t base = 0;       // position of buffer[0] in the whole output

// Add text: print it on the Serial Monitor and keep it in the buffer
static void term_add(const char *text)
{
    Serial.print(text);
    buffer += text;

    // Too long? Drop the oldest part (and remember how much was dropped)
    if (buffer.length() > TERM_MAX)
    {
        uint32_t cut = buffer.length() - TERM_MAX;
        buffer.remove(0, cut);
        base += cut;
    }
}

void term_printf(const char *fmt, ...)
{
    char text[256];
    va_list args;                       // the "..." arguments
    va_start(args, fmt);
    vsnprintf(text, sizeof(text), fmt, args);   // same formatting as printf
    va_end(args);
    term_add(text);
}

void term_println(const char *text)
{
    term_add(text);
    term_add("\n");
}

String term_since(uint32_t from, uint32_t *next)
{
    if (from < base)                    // asked for text that was dropped
        from = base;
    *next = base + buffer.length();     // the end of the output so far
    return buffer.substring(from - base);
}