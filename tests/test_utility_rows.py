# SPDX-License-Identifier: MPL-2.0
"""The RX3 TOOLKIT rows in Utility: parsed safely, drawn by label, and the
DJ's choices served live and left in RAM for the drive."""
import pathlib
import re
import shutil
import subprocess
import tempfile
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[1]

SOURCE = r'''
#define _DEFAULT_SOURCE
#define RX3_PLATFORM_H /* host headers instead */
#include <assert.h>
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>
static unsigned int left_out;
static void log_line(const char *line) { if (strstr(line, "no room")) left_out++; }
static int rx3_write_guarded(unsigned long a, const void *e, const void *w, unsigned int n)
{ (void)a; (void)e; (void)w; (void)n; return 0; }
static int rx3_rename(const char *from, const char *to) { return rename(from, to); }
#include "rx3_utility.c"

static int same(const uint16_t *wide, const char *text)
{
    while (*text) if (*wide++ != (uint8_t)*text++) return 0;
    return *wide == 0;
}

static struct rx3_utility_row *row_at(unsigned i) { return &rx3_utility_rows[i]; }

static const uint16_t *drawn(unsigned i, uint32_t pending)
{
    uint32_t words[14] = {0};
    words[3] = RX3_UTILITY_NONE;
    words[4] = pending;
    const uint16_t *text = rx3_utility_shown(row_at(i), words);
    if (pending == RX3_UTILITY_NONE)
        assert(words[3] == row_at(i)->chosen); /* the picker opens on the current choice */
    return text;
}

static char saved[512];
static const char *pending_file(void)
{
    FILE *file = fopen(RX3_SETTINGS_PENDING, "r");
    if (!file) return 0;
    size_t n = fread(saved, 1, sizeof(saved) - 1, file);
    saved[n] = 0;
    fclose(file);
    return saved;
}

static unsigned int shown_choice, chosen_calls, chosen_last;
static unsigned int current(void) { return shown_choice; }
static void chosen(unsigned int choice) { chosen_calls++; chosen_last = choice; }
static const uint16_t mode[] = {'M', 'O', 'D', 'E', 0}, dark[] = {'D', 0}, light[] = {'L', 0};
static const uint16_t *const modes[] = {dark, light};

/* Rows a module adds among the stock ones: taken before the table exists,
   answered through the module, inert once removed. */
static void added_rows(void)
{
    const struct rx3_utility_choice row = {mode, modes, 2u, 28u, current, chosen};
    struct rx3_utility_choice bad = row;
    bad.count = 1u; assert(!rx3_utility_add(&bad));
    bad = row; bad.before = 0u; assert(!rx3_utility_add(&bad));
    bad = row; bad.before = RX3_UTILITY_STOCK_COUNT; assert(!rx3_utility_add(&bad));
    bad = row; bad.chosen = 0; assert(!rx3_utility_add(&bad));
    assert(!rx3_utility_add(0));
    assert(rx3_utility_add(&row));
    assert(rx3_utility_added_row((uint32_t)(unsigned long)mode) == &row);
    assert(!rx3_utility_added_row((uint32_t)(unsigned long)dark));

    uint32_t words[14] = {0};
    words[2] = 2u; words[3] = RX3_UTILITY_NONE; words[4] = RX3_UTILITY_NONE;
    shown_choice = 1u;
    assert(rx3_utility_added_shown(&row, words) == 1u && words[3] == 1u && !chosen_calls);
    words[4] = 0u; /* committed DARK while LIGHT shows: the module hears it */
    assert(rx3_utility_added_shown(&row, words) == 0u && chosen_calls == 1u && !chosen_last);
    rx3_utility_added_take(&row, words);
    assert(words[4] == RX3_UTILITY_NONE && words[3] == 0u && chosen_calls == 2u);
    rx3_utility_added_take(&row, words); /* nothing committed: nothing heard */
    assert(chosen_calls == 2u);
    words[4] = 1u; rx3_utility_added_take(&row, words); /* already shown */
    assert(chosen_calls == 2u && words[3] == 1u);
    words[4] = 5u; rx3_utility_added_take(&row, words); /* out of range */
    assert(words[4] == 5u && chosen_calls == 2u);

    rx3_utility_drop(&row);
    assert(!rx3_utility_added_row((uint32_t)(unsigned long)mode));
    words[4] = 0u; words[3] = 1u;
    assert(rx3_utility_added_shown(0, words) == 0u && chosen_calls == 2u);
    words[4] = RX3_UTILITY_NONE; /* removed: the last choice stays on screen */
    assert(rx3_utility_added_shown(0, words) == 1u);

    const struct rx3_utility_choice second = row;
    assert(rx3_utility_add(&second));
    assert(!rx3_utility_add(&row)); /* RX3_UTILITY_ADDED_ROWS taken */
    rx3_utility_added_count = 0;
    rx3_utility_table = (uint8_t *)1; /* built: too late to add */
    assert(!rx3_utility_add(&row));
    rx3_utility_table = 0;
}

int main(void)
{
    added_rows();
    static const uint16_t child[] = {' ', ' ', 'V', 0};
    setenv("RX3_TOOLKIT_VERSION", "0.5.2-117-g8351ffc-dirty", 1);
    setenv("RX3_UTILITY_ROWS",
           "KEY SHIFT|ON 3f2a9c1;STEMS|OFF 8351ffc+;BROKEN ROW;LATER|ON 1", 1);
    rx3_utility_collect(child);
    /* A row without its value ends the list: nothing after it is trusted. */
    assert(rx3_utility_row_count == 3);
    assert(same(row_at(0)->label, "  VERSION"));
    assert(same(row_at(0)->value, "0.5.2-117-g8351ffc-dirty"));
    assert(same(row_at(1)->label, "  KEY SHIFT"));
    assert(same(row_at(2)->value, "OFF 8351ffc+"));
    assert(!row_at(1)->key[0] && !row_at(2)->key[0]);

    /* The player hands back the label pointer of a row, wherever the row sits. */
    assert(rx3_utility_find((uint32_t)(unsigned long)row_at(2)->label) == row_at(2));
    assert(!rx3_utility_find((uint32_t)(unsigned long)child));

    /* Overlong text is cut, control characters dropped, the count capped. */
    char many[4096] = "";
    for (int i = 0; i < 40; i++)
        strcat(many, "A\tVERY LONG MODULE NAME THAT KEEPS GOING AND GOING|ON 0123456789abcdef;");
    setenv("RX3_UTILITY_ROWS", many, 1);
    unsetenv("RX3_TOOLKIT_VERSION");
    rx3_utility_collect(child);
    assert(rx3_utility_row_count == RX3_UTILITY_MAX_ROWS);
    assert(left_out == 40u - (RX3_UTILITY_MAX_ROWS - 1u)); /* each row left out is logged */
    assert(same(row_at(0)->value, "UNKNOWN"));
    assert(row_at(1)->label[RX3_UTILITY_LABEL - 1] == 0);
    assert(row_at(1)->label[3] == 'V');
    assert(row_at(1)->value[RX3_UTILITY_VALUE - 1] == 0);

    /* Rows the DJ can change: a module switch, two live options, and rows
       that do not parse, which stay read-only and show their note. */
    setenv("RX3_UTILITY_ROWS",
           "KEY SYNC|abc1234|key-sync.enabled|0|on|on=ON,off=OFF;"
           "  SYNC RANGE||key-sync.range|1|2|1=1 SEMITONE,2=2 SEMITONES,3=3 SEMITONES;"
           "  THIRD COLUMN||browse-columns.column|0|13|13=BPM,7=ARTIST;"
           "BAD LIVE|n1|bad.live|2|on|on=ON,off=OFF;"
           "UNKNOWN VALUE|n2|bad.value|1|maybe|on=ON,off=OFF;"
           "ONE CHOICE|n3|bad.one|1|on|on=ON;"
           "UPPER KEY|n4|Bad.key|1|on|on=ON,off=OFF;"
           "LOGO|ON 0123456", 1);
    rx3_utility_collect(child);
    assert(rx3_utility_row_count == 9);
    assert(!strcmp(row_at(1)->key, "key-sync.enabled") && !row_at(1)->live);
    assert(row_at(1)->count == 2 && row_at(1)->chosen == 0);
    assert(same(row_at(2)->label, "    SYNC RANGE"));
    assert(row_at(2)->live && row_at(2)->count == 3 && row_at(2)->chosen == 1);
    for (unsigned i = 4; i <= 7; i++) {
        assert(!row_at(i)->key[0]);
        assert(row_at(i)->value[0] == 'n');
    }
    assert(same(row_at(8)->value, "ON 0123456"));
    assert(row_at(2)->choice_list[2] == (uint32_t)(unsigned long)row_at(2)->choices[2]);

    /* Only live options are served; the others wait for the next insertion. */
    assert(!strcmp(rx3_utility_setting("key-sync.range"), "2"));
    assert(!rx3_utility_setting("key-sync.enabled"));
    assert(!rx3_utility_setting("browse-columns.column"));
    assert(!rx3_utility_setting("key-sync"));
    assert(!rx3_utility_setting(0));

    assert(same(drawn(1, RX3_UTILITY_NONE), "ON abc1234"));
    assert(same(drawn(1, 1), "OFF AFTER REPLUG")); /* committed, not yet picked up */
    assert(same(drawn(2, RX3_UTILITY_NONE), "2 SEMITONES"));
    assert(same(drawn(3, RX3_UTILITY_NONE), "BPM"));

    /* Choices apply at once and reach RAM only once the DJ stops. */
    unlink(RX3_SETTINGS_PENDING);
    rx3_utility_choose(row_at(2), 0, 10000000u);
    assert(!strcmp(rx3_utility_setting("key-sync.range"), "1"));
    rx3_utility_choose(row_at(1), 1, 10500000u);
    rx3_utility_choose(row_at(3), 1, 11000000u);
    rx3_utility_choose(row_at(3), 9, 11100000u);  /* out of range: ignored */
    rx3_utility_choose(row_at(4), 1, 11200000u);  /* read-only: ignored */
    assert(same(drawn(1, RX3_UTILITY_NONE), "OFF AFTER REPLUG"));
    assert(same(drawn(3, RX3_UTILITY_NONE), "ARTIST AFTER REPLUG"));
    rx3_utility_flush(12000000u);
    assert(!pending_file());
    rx3_utility_flush(13000000u);
    assert(!strcmp(pending_file(),
                   "key-sync.enabled = off\nkey-sync.range = 1\nbrowse-columns.column = 7\n"));

    /* Turning one back keeps its line: the drive may already hold the old one. */
    unlink(RX3_SETTINGS_PENDING);
    rx3_utility_choose(row_at(1), 0, 20000000u);
    assert(same(drawn(1, RX3_UTILITY_NONE), "ON abc1234"));
    rx3_utility_flush(23000000u);
    assert(!strcmp(pending_file(),
                   "key-sync.enabled = on\nkey-sync.range = 1\nbrowse-columns.column = 7\n"));
    unlink(RX3_SETTINGS_PENDING);
    rx3_utility_flush(30000000u);
    assert(!pending_file()); /* nothing new: nothing written */
    return 0;
}
'''


class UtilityRowsTests(unittest.TestCase):
    def test_rows_choices_live_values_and_pending_file(self):
        compiler = shutil.which("clang") or shutil.which("cc")
        if not compiler:
            self.skipTest("C compiler required")
        with tempfile.TemporaryDirectory() as tmp:
            path = pathlib.Path(tmp)
            (path / "test.c").write_text(SOURCE)
            binary = path / "test"
            subprocess.run([compiler, "-std=c11", "-Wall", "-Wextra", "-Werror",
                            "-Wno-unused-function",
                            f"-DRX3_SETTINGS_PENDING=\"{path / 'pending'}\"",
                            "-I", str(ROOT / "mod/modules/core/firmware"),
                            str(path / "test.c"), "-o", str(binary)], check=True)
            subprocess.run([str(binary)], check=True)

    def test_a_full_build_fits_the_utility_rows_with_margin(self):
        # VERSION, one row per selected module and one per declared option:
        # what module-api.sh exports with every module on.
        from app.runtime.build import _utility_rows, discover_patches, settings_index
        source = (ROOT / "mod/modules/core/firmware/rx3_utility.c").read_text()
        limit = int(re.search(r"#define RX3_UTILITY_MAX_ROWS (\d+)u", source).group(1))
        for firmware in ("1.19", "1.20"):
            patches = discover_patches(firmware=firmware)
            rows = 1 + len(_utility_rows(patches)) + len(settings_index(patches).splitlines())
            with self.subTest(firmware=firmware):
                self.assertGreaterEqual(rows, 26)
                self.assertLessEqual(rows + 1, limit, f"{rows} rows")


if __name__ == "__main__":
    unittest.main()
