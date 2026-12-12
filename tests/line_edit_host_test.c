/* Check every length and insertion point, including a completely full line. */
#include "keymap.h"
#include "line_edit.h"

#define CHECK(condition) do { if (!(condition)) return __LINE__; } while (0)

static char sample(size_t index) {
    return (char)('a' + index % 26);
}

int main(void) {
    for (size_t n = 0; n < SHELL_LINE_CAPACITY; n++) {
        struct edit_line original = {0};
        original.length = n;
        for (size_t i = 0; i < n; i++)
            original.text[i] = sample(i);
        for (size_t pos = 0; pos <= n; pos++) {
            original.cursor = pos;
            struct edit_line line = original;
            edit_key(&line, KEYMAP_HOME);
            CHECK(line.cursor == 0);
            edit_key(&line, KEYMAP_LEFT);
            CHECK(line.cursor == 0);
            edit_key(&line, KEYMAP_END);
            CHECK(line.cursor == n);
            edit_key(&line, KEYMAP_RIGHT);
            CHECK(line.cursor == n);

            line = original;
            edit_key(&line, KEYMAP_LEFT);
            CHECK(line.cursor == (pos ? pos - 1 : 0));
            line = original;
            edit_key(&line, KEYMAP_RIGHT);
            CHECK(line.cursor == (pos < n ? pos + 1 : n));

            line = original;
            edit_key(&line, '!');
            bool inserted = n + 1 < SHELL_LINE_CAPACITY;
            CHECK(line.cursor == pos + inserted && line.length == n + inserted);
            CHECK(line.text[line.length] == '\0');
            for (size_t i = 0; i < line.length; i++) {
                char expected = sample(i);
                if (inserted && i >= pos)
                    expected = (i == pos) ? '!' : sample(i - 1);
                CHECK(line.text[i] == expected);
            }

            for (int back = 0; back <= 1; back++) {
                line = original;
                edit_key(&line, back ? '\b' : KEYMAP_DELETE);
                bool removed = back ? pos > 0 : pos < n;
                size_t start = pos - (back && removed);
                CHECK(line.cursor == start && line.length == n - removed);
                CHECK(line.text[line.length] == '\0');
                for (size_t i = 0; i < line.length; i++)
                    CHECK(line.text[i] == sample(i + (removed && i >= start)));
            }
        }
    }
    return 0;
}
