// SPDX-License-Identifier: MIT
// Tests for which line numbers are shown (no Qt Test needed).
#include "../src/linenumbers.h"

#include <cstdio>

static int failures = 0;
#define CHECK(cond) do { if (!(cond)) { std::fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #cond); ++failures; } } while (0)

int main()
{
    // A fresh terminal: 19 rows, no history, the cursor on the 4th row: rows 1-4 get numbers
    CHECK(visibleLines(0, 0, 19, 3) == (VisibleLines{1, 4}));
    // 40 lines of output and the prompt: scrolled to the bottom, numbers 23 .. 41
    CHECK(visibleLines(22, 22, 19, 18) == (VisibleLines{23, 19}));
    // Scrolled up to the top of the history: 1 .. 19, all rows used
    CHECK(visibleLines(0, 22, 19, 18) == (VisibleLines{1, 19}));
    // Cursor unknown: every row gets a number
    CHECK(visibleLines(0, 0, 19, -1) == (VisibleLines{1, 19}));
    // Cursor reported outside the screen: treated as unknown
    CHECK(visibleLines(5, 5, 10, 99) == (VisibleLines{6, 10}));
    // No rows (the terminal isn't laid out yet)
    CHECK(visibleLines(0, 0, 0, 0).count == 0);
    std::printf(failures ? "%d failure(s)\n" : "All line number tests passed\n", failures);
    return failures ? 1 : 0;
}
