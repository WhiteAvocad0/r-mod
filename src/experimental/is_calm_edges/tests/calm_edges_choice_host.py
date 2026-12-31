"""Canon's menu and Quick Control for the host tests of the choice Calm Edges, as its program does it, step by step in the same order, and the card
with the file of the choice. Read in firmware 2.2.1. calm_edges_host.py compiles CHOICE_HOST into its camera.

Menu: a list opens E0C221AA, its lines E0C67B48, focus E0C67F00, moving E0C21ACC, SET E0C21B82, closing E0C21B34, the row E0BD010C, the record of
the open list E0C5F638 to E0C5F7AD, its help E0C5F83A.
Quick Control: buttons E061AEF0, drawing E061B2E6, dial E0B4378E, touch E0B456DA, choosing E061622C, name E061DF48, entry E0617AEA.
Overview page: which values E0B0F7A0, the dial through them E07A359C, name E0B9B13A, entry E0ACB3B0. The page behind the entry: opens E0B786B0, marks
E0B77FB0, dial E0B78794, touch E0B7827A.
Pictures: from a number to a picture E026AD98."""
import ctypes as C

import canon_names

OFF, ON, ENHANCED, OURS = range(4)
OWN, PLAIN, TEXT = 0x102, 0x101, 0x1B94
OPEN, READ, CLOSE, REMOVE, CREATE, MAP, WRITE, FLUSH, MOUNT = range(9)  # calls to the card: menu.host("keep_at", 1 + call), a clip begins during it
SETTINGS, TEXTS, TCB, STACK, NAME = 0x10000, 0x45200000, 0x7000, 0x300000, 0xE0F00100
CHOICE_HOST = r"""
#include "calm_edges_choice.h"
/* Addresses in the camera of what R Mod gives to Canon */
struct ce_own ce_own = {0x00C01230u, 0x00C0200Cu, 0x00C01401u, 0x00C01501u, 0x00C01301u, 0x00C01601u, 0x00C10000u, 0x00C20000u, 0x00C30000u};
uint32_t host_setting, host_stored[8], host_stores, host_photo, host_third, host_no_help = 1u, host_row, host_lines[10][5], host_line_count, host_cleaned;
uint32_t host_swap, host_swap_to, host_outside;
extern uint32_t host_name;
uint32_t ce_host_lines_sum, ce_host_picture_sum;
static const uint32_t settings = 0x10000u;
static uint32_t within(uint32_t at, uint32_t from, uint32_t words) { return at - from < 4u * words; }
/* Only these words of Canon's may change */
void ce_host_write(uint32_t at, uint32_t value)
{
    const uint32_t later = host_swap, texts = (host_swap = 0u, ce_host_read(CANON_TEXTS));
    host_swap = later;
    host_outside += !(within(at, ce_own.record, 12u) || within(at, ce_own.table, CE_TABLE_WORDS) || within(at, ce_own.symbol, CE_IMAGE_WORDS) ||
                      at == CANON_LIST_PLACE + 4u || at == CANON_LIST_STATE + 12u || within(at, CANON_LIST_LINES, 20u) || at == texts + 4u * CE_TEXT ||
                      at == texts + 4u * 0x1578u || within(at, CANON_QUICK_BUTTONS + 16u, 4u) || within(at, CANON_QUICK_BUTTONS + 408u, 2u) ||
                      at == CANON_QUICK_NAME_SHOWN || at == CANON_QUICK_ENTRY_SHOWN || at == CANON_IMAGES_GETTER || at == 0x600000u ||
                      within(at, ce_own.values, 4u) || within(at, CANON_SUBMENU_LIST, 2u) || at == CANON_SUBMENU + 12u || at == CANON_SUBMENU + 20u ||
                      at == 0x610000u || at == 0x600008u || (within(at, CANON_DIAL_ROWS, 35u) && (at - CANON_DIAL_ROWS) % 28u == 4u) || at == CANON_OVERVIEW_ENTRY_SHOWN || at == CANON_SIGN_23_SHOWN || at == CANON_SIGN_56_SHOWN ||
                      at == CANON_SIGN_57_SHOWN || at == CANON_SIGN_DIALOG_SHOWN);
    host_put(at, value);
}
static void store(uint32_t value)
{
    host_wrong += value > 2u; /* Canon has only Off, On and Enhanced */
    host_stored[host_stores++ & 7u] = value;
    host_setting = value;
    host_put(settings + 0x1C48u, value);
}
uint32_t ce_list_lines_original(uint32_t *lines, uint32_t *count)
{
    uint32_t n = 0u;
    for (uint32_t i = 0u; i < host_line_count; ++i)
        if (host_lines[i][3] != 0xE0A02223u || !host_photo) {
            for (uint32_t k = 0u; k < 5u; ++k)
                host_put(CANON_LIST_LINES + 20u * n + 4u * k, host_lines[i][k]);
            ++n;
        }
    host_put(CANON_LIST_STATE + 12u, n);
    *lines = CANON_LIST_LINES, *count = n;
    return n;
}
void ce_list_row_original(uint32_t value) { host_row = value == 2u ? 0x1579u : value ? 0x12u : 0x13u; }
uint32_t ce_quick_buttons_original(uint32_t entry)
{
    const uint32_t count = entry == 68u ? (host_photo ? 2u : 3u) : 4u;
    for (uint32_t i = 0u; i < 102u; ++i)
        host_put(CANON_QUICK_BUTTONS + 4u * i, i < 2u * count && !(i & 1u) ? i / 2u : 0u);
    host_put(CANON_QUICK_BUTTONS + 408u, count), host_put(CANON_QUICK_BUTTONS + 412u, count);
    return CANON_QUICK_BUTTONS;
}
uint32_t ce_quick_symbol_original(uint32_t entry, uint32_t value, uint32_t symbol)
{
    static const uint32_t images[3] = {0x4A9u, 0x4A1u, 0x4A5u};
    host_wrong += value > 2u;
    host_put(symbol, 0x40000000u | (entry == 68u ? images[value % 3u] : 7u));
    host_put(symbol + 4u, 76u | 40u << 16);
    return 1u;
}
uint32_t ce_quick_pick_original(uint32_t entry, uint32_t value)
{
    if (entry != 68u)
        return entry + value;
    store(value);
    return 1u;
}
void host_canon_set(uint32_t value) { store(value); }
static uint32_t get(void) { return host_setting; }
static uint32_t set(uint32_t value) { store(value); return 0u; }
static void text(uint32_t dialog, uint32_t property, uint32_t number, uint32_t item)
{
    if (item == 6u) {
        host_wrong += dialog != ce_host_read(CANON_SUBMENU) || property != 11u;
        host_name = number;
        return;
    }
    host_wrong += dialog != ce_host_read(CANON_IS_PAGE) || property != 0x010C4300u || item != 11u;
    host_row = number;
}
static uint32_t letters(uint32_t number) { host_wrong += number != 0x1582u; return host_third; }
static void help(uint32_t *numbers, uint32_t *texts, uint32_t *count) { (void)texts; if (!host_no_help) *numbers = 0xE205BA30u, *count = 3u; }
static void clean(uint32_t start, uint32_t bytes)
{
    host_wrong += start != ce_own.symbol || bytes != 4u * CE_IMAGE_WORDS || ce_host_read(CANON_IMAGES_GETTER) != CANON_IMAGES_FIND;
    ++host_cleaned;
}
const struct ce_choice_api ce_choice_api = {get, set, text, letters, help, clean};
/* ---- the overview page and the page behind its entry ---- */
uint32_t host_shown[64], host_item_picture[64], host_marked_picture[64], host_colored[64], host_touchable[64], host_place[64], host_focus, host_finger, host_name, host_help,
    host_framed = 1u, host_closed, host_drawn, host_sounds, host_canon_marks;
static const uint16_t canon_rows[3][4] = {{8, 17, 26, 35}, {9, 18, 27, 36}, {10, 19, 28, 37}};
static void right(uint32_t dialog, uint32_t item) { host_wrong += dialog != 0x45200040u || dialog != ce_host_read(CANON_SUBMENU) || item >= 64u; }
uint32_t ce_choices_original(uint32_t list)
{
    for (uint32_t i = 0u; i < 3u; ++i)
        host_put(0xE1CF798Cu + 4u * i, i);
    host_put(list, 0xE1CF798Cu);
    return host_photo ? 2u : 3u;
}
/* Canon's own knows three rows: with a fourth it would read behind its table */
uint32_t ce_submenu_mark_original(uint32_t index)
{
    const uint32_t before = ce_host_read(CANON_SUBMENU + 20u);
    host_wrong += index > 2u || before > 2u || ce_host_read(CANON_SUBMENU_LIST + 4u) > 3u;
    ++host_canon_marks;
    if (before != index)
        host_shown[canon_rows[before % 3u][0]] = 0u, host_shown[canon_rows[before % 3u][1]] = host_framed;
    host_focus = canon_rows[index % 3u][2];
    host_shown[canon_rows[index % 3u][0]] = 1u, host_shown[canon_rows[index % 3u][1]] = 0u;
    host_name = ce_name_entry(ce_host_read(ce_host_read(CANON_SUBMENU_LIST) + 4u * index));
    host_put(CANON_SUBMENU + 20u, index);
    return 0u;
}
static uint32_t photo(void) { return host_photo; }
static uint32_t setting_set(uint32_t entry, uint32_t value) { host_wrong += entry != 54u; store(ce_value_take(value, host_setting)); return 0u; }
static uint32_t framed(void) { return host_framed; }
static void show(uint32_t dialog, uint32_t item, uint32_t on) { right(dialog, item), host_shown[item & 63u] = on; }
static void focus(uint32_t dialog, uint32_t item) { right(dialog, item), host_focus = item; }
static void data(uint32_t dialog, uint32_t property, const uint32_t *value, uint32_t bytes, uint32_t item)
{
    uint32_t *to = property == 0x080C0E00u ? host_item_picture : property == 0x080C1000u ? host_marked_picture : property == 0x000C0600u ? host_touchable : 0;
    right(dialog, item), host_wrong += bytes != 4u;
    if (to)
        to[item & 63u] = *value;
    else
        host_wrong += property != 0x090C0F00u && property != 0x090C1100u;
}
static void place(uint32_t rectangle, const uint16_t *row)
{
    host_wrong += ce_host_read(CANON_SUBMENU_LIST + 4u) != 4u; /* how wide the place for a finger is */
    for (uint32_t i = 0u; i < 4u; ++i)
        host_place[row[i] & 63u] = rectangle;
}
static uint32_t width(uint32_t dialog, uint32_t item) { right(dialog, item); return 112u; }
static void picture_place(uint32_t dialog, uint32_t picture, uint32_t zero, uint32_t wide, uint32_t high, uint32_t item)
{
    right(dialog, item), host_wrong += zero || wide != 112u || high != 52u || picture != host_item_picture[item & 63u];
}
static void color(uint32_t dialog, uint32_t number, uint32_t item) { right(dialog, item), host_colored[item & 63u] = number; }
static uint32_t color_of(uint32_t zero, uint32_t event) { host_wrong += zero; return 0x100u + event; }
static uint32_t touched(uint32_t dialog) { right(dialog, 0u); return host_finger; }
static void focus_read(uint32_t dialog, uint32_t *item) { right(dialog, 0u), memcpy(item, &host_focus, 2u); }
static void help_hide(uint32_t dialog) { right(dialog, 0u), host_help = 0u; }
static void sound(void) { ++host_sounds; }
static void closes(uint32_t item) { host_closed = item; }
static void draws(uint32_t dialog) { right(dialog, 0u), ++host_drawn; }
const struct ce_overview_api ce_overview_api = {photo, setting_set, framed, show, focus, data, place, width, picture_place, color, color_of, touched, focus_read,
                                                help_hide, sound, closes, draws};
/* Canon's own for its three buttons, as far as our part has to do with it */
uint32_t ce_submenu_tap_original(uint32_t item, uint32_t event)
{
    host_wrong += item < 35u || item > 37u;
    if (event == 1u) {
        host_help = 0u;
        (void)ce_submenu_mark_entry(item - 35u);
        (void)setting_set(54u, ce_host_read(ce_host_read(CANON_SUBMENU_LIST) + 4u * (item - 35u)));
        host_help = 427u + item - 35u;
    }
    return 7u;
}

/* Canon's table of texts can be another one between two looks at it */
static void swap(uint32_t at)
{
    if (at == CANON_TEXTS && host_swap && !--host_swap)
        host_put(CANON_TEXTS, host_swap_to);
}

/* Canon's table of pictures, and an invented one that is built like Enhanced, with fewer and shorter outlines: each place has another number */
void host_pictures(void)
{
    static uint16_t half[1020];
    uint32_t at = 30u;
    for (uint32_t n = 1u; n < CE_TABLE_WORDS; ++n)
        host_put(CANON_IMAGES + 4u * n, 0xE3A00000u + 16u * n - CANON_IMAGES);
    host_put(CANON_IMAGES, CE_TABLE_WORDS - 1u);
    host_put(CANON_IMAGES + 4u * 0x4A5u, 0xE397B9D8u - CANON_IMAGES);
    for (uint32_t i = 0u; i < 1020u; ++i)
        half[i] = (uint16_t)(0x4000u + i);
    half[2] = half[8] = 2040u, half[3] = half[9] = 0u, half[10] = 1838u, half[11] = 0u; /* lengths, and where the part behind the list begins */
    half[61] = 1718u, half[62] = 30u;                                                   /* the list: its length, 30 outlines */
    for (uint32_t i = 0u; i < 30u; ++i) {
        half[63u + i] = (uint16_t)at;
        at += i < 4u || i == 22u || i == 23u ? 16u : i == 29u ? 40u : 30u;
    }
    host_wrong += at != (1718u - 6u) / 2u;
    host_put(0xE397B9D8u, 2040u);
    for (uint32_t i = 0u; i < 1020u; i += 2u)
        host_put(0xE397B9DCu + 2u * i, half[i] | (uint32_t)half[i + 1u] << 16);
    ce_host_picture_sum = ce_sum(0xE397B9D8u, 511u);
    host_put(CANON_IMAGES_GETTER, CANON_IMAGES_FIND);
}

/* The card with the file of the choice */
uint32_t host_file[128], host_file_there, host_keep_card = 1u, host_keep_calls, host_keep_writes, host_keep_fails, host_keep_reads, host_keep_busy,
    host_keep_at, host_keep_open, host_keep_maps;
/* A clip begins during this call, once */
static void clip_begins(uint32_t kind)
{
    if (host_keep_at == kind + 1u)
        host_keep_at = 0u, host_put(CANON_RECORDING_STATE, 3u);
}
static uint32_t on_card(uint32_t kind) /* bit: this call fails */
{
    ++host_keep_calls;
    host_wrong += host_keep_busy || !host_keep_card || ce_host_read(CANON_RECORDING_STATE) != 0u;
    clip_begins(kind);
    return host_keep_fails >> kind & 1u;
}
static uint32_t quiet(void) { return !host_keep_busy && !ce_host_read(CANON_RECORDING_STATE); }
static int32_t there(const char *drive) { host_wrong += strcmp(drive, "B:/") != 0; clip_begins(8u); return host_keep_card ? 1 : 0; }
static uint32_t name_ok(const char *path) { return !strcmp(path, "B:/CALMEDGE.CFG"); }
static int32_t opened(const char *path, uint32_t mode) { host_wrong += mode || !name_ok(path); host_wrong += host_keep_open; host_keep_open = !on_card(0u) && host_file_there; return host_keep_open ? 5 : -1; }
static uint32_t *uncached(uint32_t *buffer, uint32_t bytes) { host_wrong += bytes != 512u; return buffer; }
static int32_t taken(int32_t file, uint32_t *buffer, uint32_t bytes)
{
    host_wrong += file != 5;
    ++host_keep_reads;
    if (on_card(1u)) return 100;
    memcpy(buffer, host_file, bytes);
    return (int32_t)bytes;
}
static int32_t shut(int32_t file) { host_wrong += file != 5 || !host_keep_open; host_keep_open = 0u; return on_card(2u) ? -1 : 0; }
static int32_t removed(const char *path) { host_wrong += !name_ok(path) || host_keep_open; (void)on_card(3u); host_file_there = 0u; return 0; }
static int32_t begun(const char *path) { host_wrong += !name_ok(path) || host_keep_open; if (on_card(4u)) return -1; host_file_there = host_keep_open = 1u; memset(host_file, 0, 512u); return 5; }
static int32_t mapped(uint32_t *bus, uint32_t address, uint32_t bytes, uint32_t zero, uint32_t one_)
{
    host_wrong += zero || one_ != 1u || bytes != 512u;
    bus[0] = address, bus[1] = 0u;
    clip_begins(5u); /* no call to the card: only the memory */
    if (host_keep_fails >> 5 & 1u) return -1;
    ++host_keep_maps;
    return 0;
}
static int32_t given(int32_t file, uint32_t unused, uint32_t low, uint32_t high, uint32_t bytes)
{
    host_wrong += file != 5 || unused || high;
    ++host_keep_writes;
    if (on_card(6u)) return 0;
    memcpy(host_file, whole(low), bytes);
    return (int32_t)bytes;
}
static int32_t unmapped(uint32_t address, uint32_t bytes, uint32_t zero, uint32_t one_) { (void)address; --host_keep_maps; host_wrong += bytes != 512u || zero || one_ != 1u; return 0; }
static int32_t out(const char *drive) { (void)drive; return on_card(7u) ? -1 : 0; }
const struct ce_keep_api ce_keep_api = {quiet, there, opened, uncached, taken, shut, removed, begun, mapped, given, unmapped, out};
"""


def number(name):
    return canon_names.NAMES[name].number


LINES, STATE, PLACE, LISTS = (number(n) for n in ("LIST_LINES", "LIST_STATE", "LIST_PLACE", "LISTS"))
HELP, ALWAYS, IN_MOVIE = number("DIGITAL_IS_HELP"), 0xE0A01111, 0xE0A02223  # the last two are invented: "may it be chosen"
BUTTONS, DELETED = number("QUICK_BUTTONS"), number("TEXT_DELETED")
# As three lines of Canon's list are built. R Mod knows Canon's by a checksum only, so any three will do
DIGITAL = ((0x13, 0, 0, ALWAYS, 0), (0x12, 0, 1, ALWAYS, HELP), (0x1579, 0, 2, IN_MOVIE, HELP))
NO_TEXT, ITALIAN = 0xE3900000, 0xE3900100
CHOSEN, REACHED = 0xE0C21BC5, 0xE0C21B17  # return addresses in Canon's program
SUBMENU, VALUES, OVERVIEW_ASKS = (number(n) for n in ("SUBMENU", "SUBMENU_LIST", "OVERVIEW_ENTRY_ASKS"))
IMAGES = {0x4A9: "off", 0x4A1: "on"}


class Menu:
    """Canon's menu page with the row [Digital IS], its list, and Quick Control, of a camera from calm_edges_host.py."""

    def __init__(self, camera):
        self.camera, self.lib = camera, camera.lib
        self.shown = []
        self.window, self.focus, self.top = False, 0, 0
        put = self.put
        put(number("TEXTS"), TEXTS), put(number("TEXTS_COUNT"), number("TEXT_COUNT"))
        for n in (0x13, 0x12, 0x1579, 0x1578):
            put(TEXTS + 4 * n, 0xE3400000 + n)
        put(TEXTS + 4 * TEXT, DELETED)
        for i, value in enumerate((8, 0, 3, 0, 0xE2, 0, 0x1933, number("DIGITAL_IS_GET"), number("DIGITAL_IS_SET"), 0xE0D34FFF, 0x6A, 0)):
            put(LISTS + 48 * 8 + 4 * i, value)
            put(LISTS + 4 * i, 6 if i == 2 else 0), put(LISTS + 48 * 5 + 4 * i, 2 if i == 2 else 0)
        put(ITALIAN, 0x6C6C6564)
        put(TCB + 0x1C, STACK), put(TCB + 0x20, 0x4000), put(TCB + 0x24, NAME)
        put(NAME, 0x6C727443), put(NAME + 4, 0x00767253)
        put(number("IS_PAGE"), 0x45190000)
        self.lines_of(DIGITAL)
        words = 0x811C9DC5
        for word in sum(DIGITAL, ()):
            words = (words ^ word) * 0x01000193 & 0xFFFFFFFF
        C.c_uint32.in_dll(self.lib, "ce_host_lines_sum").value = words
        self.host("third", NO_TEXT)
        self.store(OFF)
        self.on_menu()

    # memory
    def put(self, at, value):
        self.lib.host_put(at, value & 0xFFFFFFFF)

    def get(self, at):
        self.lib.ce_host_read.restype = C.c_uint32
        return self.lib.ce_host_read(at & 0xFFFFFFFF)

    def host(self, name, value=None):
        word = self.camera.number(name)
        if value is not None:
            word.value = value
        return word.value

    def own(self, name):
        names = ("text", "record", "get", "set", "help", "getter", "table", "symbol", "values")
        return (C.c_uint32 * 9).in_dll(self.lib, "ce_own")[names.index(name)]

    def lines_of(self, lines):
        table = (C.c_uint32 * 50).in_dll(self.lib, "host_lines")
        for i, line in enumerate(lines):
            table[5 * i:5 * i + 5] = line
        self.host("line_count", len(lines))

    def store(self, value):
        """Canon's setting changes without the user."""
        self.host("setting", value)
        self.put(SETTINGS + 0x1C48, value)

    def stored(self):
        """Everything that Canon was told to store since the last question."""
        count, words = self.host("stores"), (C.c_uint32 * 8).in_dll(self.lib, "host_stored")
        self.host("stores", 0)
        return list(words[:count]) if count <= 8 else [*words]

    def task(self, free=0x2F00):
        self.put(number("KERNEL_CURRENT_TASK"), TCB)
        C.c_uint32.in_dll(self.lib, "ce_host_stack").value = STACK + free

    def on_menu(self):
        self.task()
        self.put(number("GUI_MODE"), 0x2003)

    def text_of(self, n):
        at = self.get(self.get(number("TEXTS")) + 4 * n)
        return "Calm Edges" if at == self.own("text") else "@" if at == DELETED else {0x13: "Off", 0x12: "On", 0x1579: "Enhanced", 0x1578: "Enhanced"}[n]

    def refused(self):
        """place, why, value of the last no; None: there was none."""
        count, place, why, value = (C.c_uint32 * 4).in_dll(self.lib, "ce_refused")
        return (place, why, value) if count else None

    # the menu page and its list
    def row(self):
        self.lib.ce_list_row_entry(self.host("setting"))
        return self.text_of(self.host("row"))

    def record(self):
        return (LISTS + 48 * self.get(PLACE + 4)) & 0xFFFFFFFF

    def rows(self):
        return self.get(self.record() + 8)

    def lines(self):
        return [tuple(self.get(LINES + 20 * i + 4 * k) for k in range(5)) for i in range(self.get(STATE + 12))]

    def _function(self, word, ours, canons, value=None, back=0):
        at = self.get(self.record() + 4 * word)
        if at == ours:
            return self.lib.ce_list_get_entry() if value is None else self.lib.ce_host_value_set(C.c_uint32(value), C.c_uint32(back))
        assert at == canons, hex(at)
        if value is not None:
            self.lib.host_canon_set(value)
        return self.host("setting") if value is None else 0

    def value(self):
        return self._function(7, self.own("get"), number("DIGITAL_IS_GET"))

    def open(self, which=8, more=None):
        self.put(PLACE + 4, which), self.put(PLACE + 8, which if more is None else more)
        where, count = C.c_uint32(), C.c_uint32()
        self.lib.ce_list_lines_entry(C.byref(where), C.byref(count))
        lines = self.lines()
        assert (where.value, count.value) == (LINES, len(lines))
        self.window = True
        if which == 8:
            now = self.value()
            self.focus = max(i for i, line in enumerate(lines) if line[2] == now)
        return [self.text_of(line[0]) for line in lines] if which == 8 else lines

    def move(self, line):
        """In Canon's live modes each step is stored too."""
        step = 1 if line > self.focus else -1
        while self.focus != line:
            self.focus += step
            if self.get(number("GUI_MODE")) >> 12 == 0xD:
                self._function(8, self.own("set"), number("DIGITAL_IS_SET"), self.lines()[self.focus][2], REACHED)

    def set(self):
        self._function(8, self.own("set"), number("DIGITAL_IS_SET"), self.lines()[self.focus][2], CHOSEN)
        self.leave()

    def leave(self):
        self.window = False
        for at in (PLACE + 4, PLACE + 8, STATE + 12, *range(LINES, LINES + 200, 4)):
            self.put(at, 0)

    def choose(self, line):
        self.on_menu()
        self.open(), self.move(line), self.set()

    def help(self, line):
        """How many lines of help the window gets for this line."""
        function, numbers, texts, count = self.lines()[line][4], C.c_uint32(), C.c_uint32(), C.c_uint32()
        if function == self.own("help"):
            self.lib.ce_list_help_entry(C.byref(numbers), C.byref(texts), C.byref(count))
            return count.value
        return 3 if function and not self.host("no_help") else 0

    # Quick Control
    def image(self, n):
        ours = self.get(number("IMAGES_GETTER")) == self.own("getter")
        table = C.c_uint32(self.lib.ce_images_entry()).value if ours else number("IMAGES")
        at = (table + self.get(table + 4 * n)) & 0xFFFFFFFF
        return {self.own("symbol"): "calm edges", 0xE397B9D8: "enhanced"}.get(at) or IMAGES.get((at - 0xE3A00000) // 16, f"picture {(at - 0xE3A00000) // 16:X}")

    def sign(self):
        """The symbol of Digital IS on the live picture."""
        return self.image({0: 0x4A9, 1: 0x4A1, 2: 0x4A5}[self.host("setting")])

    def quick(self):
        """Q, and its entry Digital IS. Gives the pictures on the buttons, which is the chosen one, and the name above them."""
        self.task()
        self.put(number("GUI_MODE"), 0xC049)
        assert C.c_uint32(self.lib.ce_quick_buttons_entry(68)).value == BUTTONS
        count, now, pictures, chosen = self.get(BUTTONS + 408), self.host("setting"), [], []
        assert self.get(BUTTONS + 412) == count
        for i in range(count):
            value = self.get(BUTTONS + 8 * i)
            assert self.get(BUTTONS + 8 * i + 4) == 0
            self.lib.ce_quick_symbol_entry(68, value, 0x600000)
            assert self.get(0x600004) == 76 | 40 << 16
            pictures.append(self.image(self.get(0x600000) & 0xFFFFFF))
            chosen += [i] * (value == now)
        assert len(chosen) == 1, chosen
        return pictures, chosen[0], self.text_of({0: 0x13, 1: 0x12, 2: 0x1578}[now])

    def touch(self, button):
        self.lib.ce_quick_buttons_entry(68)
        self.lib.ce_quick_pick_entry(68, self.get(BUTTONS + 8 * button))
        return self.quick()

    def dial(self, by):
        self.lib.ce_quick_buttons_entry(68)
        count, now = self.get(BUTTONS + 408), self.host("setting")
        at = next(i for i in range(count) if self.get(BUTTONS + 8 * i) == now)
        self.lib.ce_quick_pick_entry(68, self.get(BUTTONS + 8 * ((at + by) % count)))
        return self.quick()

    # the overview page: a value is chosen on it, also with the dial
    def overview(self, mode=0xC049):
        self.task()
        self.put(number("GUI_MODE"), mode)

    def show(self, back=0xE0B786AF):
        """Canon's function that gives the value of a setting, for the caller that goes on at "back"."""
        return self.lib.ce_value_show(self.host("setting"), C.c_uint32(back))

    def take(self, value):
        self.lib.host_canon_set(self.lib.ce_value_take(C.c_uint32(value), self.host("setting")))

    def values(self, place=0x610000):
        count = self.lib.ce_choices_entry(place)
        return [self.get(self.get(place) + 4 * i) for i in range(count)]

    def turn(self, by):
        """The dial on the entry: Canon looks up the value in the list, goes on, and sets that one."""
        values = self.values()
        self.take(values[(values.index(self.show()) + by) % len(values)])
        return self.entry()

    def entry(self):
        """Name and picture of the entry."""
        picture = {0: 0x4A9, 1: 0x4A1, 2: 0x4A5}[self.show(OVERVIEW_ASKS)]
        return self.text_of(self.lib.ce_name_entry(self.show())), self.image(picture)

    # the page behind the entry
    def words(self, name):
        return (C.c_uint32 * 64).in_dll(self.lib, "host_" + name)

    def page(self, mode=0xC049, choices=0xD06E):
        """It opens in the mode of the page before it. Gives what page_now() gives."""
        self.task()
        self.put(number("GUI_MODE"), mode)
        for word in range(6):
            self.put(SUBMENU + 4 * word, 0)
        self.put(SUBMENU, 0x45200040)
        for name in ("shown", "item_picture", "marked_picture", "colored", "touchable", "place"):
            self.words(name)[:] = [0] * 64
        values = self.values(VALUES)
        self.put(VALUES + 4, len(values))
        for i in range(len(values)):
            for item in (17 + i, 26 + i, 35 + i):
                self.words("shown")[item] = 1 if item == 26 + i else self.host("framed")
            self.words("item_picture")[26 + i] = 0x40000000 | (0x4A9, 0x4A1, 0x4A5)[i]
        self.lib.ce_submenu_mark_entry(values.index(self.show()))
        self.put(number("GUI_MODE"), choices)
        return self.page_now()

    def page_now(self):
        """The pictures on its buttons, the marked one, and the name."""
        shown = self.words("shown")
        count = self.get(VALUES + 4)
        marked = [i for i in range(9) if shown[8 + i]]
        assert [i for i in range(9) if shown[26 + i]] == list(range(count)), "pictures"
        assert [i for i in range(9) if shown[17 + i]] == [i for i in range(count) if i not in marked and self.host("framed")], "backs"
        assert (len(marked), self.host("focus")) == (1, 26 + marked[0])
        return [self.image(self.words("item_picture")[26 + i] & 0xFFFFFF) for i in range(count)], marked[0], self.text_of(self.host("name"))

    def page_dial(self, by):
        at, values = self.get(SUBMENU + 20), self.values()
        now = self.get(self.get(VALUES) + 4 * at)
        now = values[(values.index(now) + by) % len(values)]
        shown = [self.get(self.get(VALUES) + 4 * i) for i in range(self.get(VALUES + 4))]
        self.lib.ce_submenu_mark_entry(shown.index(now))
        self.take(now)
        return self.page_now()

    def finger(self, button, *events):
        self.host("finger", 35 + button)
        return [self.lib.ce_submenu_tap_entry(35 + button, event) for event in events]

    def chosen(self):
        """1: Calm Edges is what the user has chosen."""
        return self.lib.ce_choice_read()
