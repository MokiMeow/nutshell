#pragma once

#include <stddef.h>

#define SHELL_LINE_CAPACITY 128

/* text[length] stays NUL and cursor is the gap before text[cursor]. */
struct edit_line {
    char text[SHELL_LINE_CAPACITY];
    size_t length;
    size_t cursor;
};

/* Start with a zero-initialized line. History, Tab and Enter belong to the shell. */
void edit_key(struct edit_line *line, char key);
