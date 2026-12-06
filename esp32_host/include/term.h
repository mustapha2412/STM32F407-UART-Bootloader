// term.h - output that goes to the Serial Monitor AND to the web page terminal.

#ifndef TERM_H
#define TERM_H

#include <Arduino.h>

// Like Serial.printf / Serial.println, but also kept for the web page
void term_printf(const char *fmt, ...);
void term_println(const char *text = "");

// Text written since position 'from'. 'next' receives the position
// to ask for next time (the browser keeps it).
String term_since(uint32_t from, uint32_t *next);

#endif