/* Bounded editing independent of the keyboard interrupt and display drivers. */
#include "line_edit.h"
#include "keymap.h"

void edit_key(struct edit_line *line, char key) {
    switch (key) {
    case KEYMAP_LEFT:
        if (line->cursor > 0)
            line->cursor--;
        return;
    case KEYMAP_RIGHT:
        if (line->cursor < line->length)
            line->cursor++;
        return;
    case KEYMAP_HOME:
        line->cursor = 0;
        return;
    case KEYMAP_END:
        line->cursor = line->length;
        return;
    case '\b':
    case KEYMAP_DELETE:
        if (key == '\b') {
            if (line->cursor == 0)
                return;
            line->cursor--;
        } else if (line->cursor == line->length) {
            return;
        }
        /* Shift the terminator along with the suffix. */
        for (size_t i = line->cursor; i < line->length; i++)
            line->text[i] = line->text[i + 1];
        line->length--;
        return;
    default:
        if (key < ' ' || key > '~' || line->length + 1 >= SHELL_LINE_CAPACITY)
            return;
        /* Copy backwards so an insertion never overwrites the next source. */
        for (size_t i = line->length + 1; i > line->cursor; i--)
            line->text[i] = line->text[i - 1];
        line->text[line->cursor++] = key;
        line->length++;
    }
}
