/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Only calculation: no hardware, nothing of Canon's is read or called.
 * The rows of the menu as lines over the live picture (video_panel.h). The finger counts from the corner of the panel. */
#include "video_panel.h"
#include "video_line.h"
#include "video_settings.h"
#ifdef OBSERVER_FIRMWARE
#define CODE __attribute__((section(".resident_text")))
#define DATA __attribute__((section(".resident_rodata")))
#else
#define CODE
#define DATA
#endif

#define WIDTH VIDEO_PANEL_WIDTH
#define PITCH VIDEO_PANEL_PITCH
#define BACK 58u
#define BUTTON 44u
#define CLOSE_LEFT (WIDTH - BUTTON)
#define DOWN_LEFT (CLOSE_LEFT - BUTTON)
#define UP_LEFT (DOWN_LEFT - BUTTON)
#define GAP 2u
#define EDGE 8u
#define LETTERS 20u
#define MIDDLE ((PITCH - GAP - LETTERS) / 2u)
#define CLOSE_SIZE 30u
#define MARK 10u
#define YELLOW 0xFu

CODE uint32_t video_panel_word(const struct video_panel_view *v)
{
    return VIDEO_PANEL_WORD | (v->page & 63u) | (v->list & 15u) << 6 | (v->first & 31u) << 10 | (v->focus & 31u) << 15 |
           (v->note & 15u) << 20 | (v->right & 1u) << 24 | (v->solid & 1u) << 25;
}

CODE void video_panel_from_word(uint32_t word, struct video_panel_view *v)
{
    v->page = word & 63u;
    v->list = word >> 6 & 15u;
    v->first = word >> 10 & 31u;
    v->focus = word >> 15 & 31u;
    v->note = word >> 20 & 15u;
    v->right = word >> 24 & 1u;
    v->solid = word >> 25 & 1u;
}

/* Reset Position has no line until a diagram has moved. */
CODE static uint32_t hidden(const struct video_row *row)
{
    return row->setting == VIDEO_RESETS && !video_place(0u) && !video_place(1u);
}

CODE uint32_t video_panel_rows(uint32_t page)
{
    if (page >= VIDEO_ROW_PAGES)
        return 0u;
    const struct video_page_rows *p = &video_pages[page];
    uint32_t count = page == VIDEO_PAGE_FIRST; /* the second tab of the menu */
    for (uint32_t i = 0u; i < p->count; ++i)
        count += !hidden(&p->rows[i]);
    return count;
}

CODE const struct video_row *video_panel_row(uint32_t page, uint32_t n)
{
    static const struct video_row extended DATA = {VIDEO_OPENS + VIDEO_PAGE_EXTENDED, "Extended Settings", 0};
    if (page >= VIDEO_ROW_PAGES)
        return 0;
    const struct video_page_rows *p = &video_pages[page];
    for (uint32_t i = 0u; i < p->count; ++i) {
        if (hidden(&p->rows[i]))
            continue;
        if (!n)
            return &p->rows[i];
        --n;
    }
    return page == VIDEO_PAGE_FIRST && !n ? &extended : 0;
}

CODE uint32_t video_panel_setting(const struct video_row *row)
{
    if (row->setting < VIDEO_OPENS)
        return row->setting;
    return VIDEO_KIND(row->setting) == VIDEO_LONG ? row->setting - VIDEO_LONG : VIDEO_NOTHING;
}

CODE static uint32_t choices(const struct video_row *row)
{
    const uint32_t setting = row ? video_panel_setting(row) : VIDEO_NOTHING;
    return setting != VIDEO_NOTHING ? video_setting_values(setting) : 0u;
}

CODE uint32_t video_panel_count(const struct video_panel_view *v)
{
    if (!v->list)
        return video_panel_rows(v->page);
    return choices(video_panel_row(v->page, v->list - 1u));
}

CODE const char *video_panel_reason(const struct video_row *row)
{
    static const char menu[] DATA = "Set this in the menu, before the clip.";
    const uint32_t setting = row->setting;
    if (setting >= VIDEO_OPENS + VIDEO_ROW_PAGES && setting != VIDEO_NUMBER && setting != VIDEO_RESETS && VIDEO_KIND(setting) != VIDEO_LONG)
        return menu;
    return video_row_grey(setting);
}

CODE uint32_t video_panel_x(const struct video_panel_view *v)
{
    if (v->finder)
        return v->right ? VIDEO_PANEL_FINDER_RIGHT : VIDEO_PANEL_FINDER_LEFT;
    return v->right ? VIDEO_PANEL_RIGHT : VIDEO_PANEL_LEFT;
}

CODE uint32_t video_panel_y(const struct video_panel_view *v)
{
    return v->finder ? VIDEO_PANEL_FINDER_TOP : VIDEO_PANEL_TOP;
}

CODE static uint32_t shown(uint32_t count)
{
    return count < VIDEO_PANEL_LINES ? count : VIDEO_PANEL_LINES;
}

CODE uint32_t video_panel_height(const struct video_panel_view *v)
{
    return (1u + shown(video_panel_count(v))) * PITCH;
}

CODE static uint32_t has_back(const struct video_panel_view *v)
{
    return v->list || v->page != VIDEO_PAGE_FIRST;
}

CODE uint32_t video_panel_at(const struct video_panel_view *v, uint32_t x, uint32_t y)
{
    if (x >= WIDTH || y >= video_panel_height(v))
        return VIDEO_PANEL_NOTHING;
    if (y >= PITCH)
        return VIDEO_PANEL_LINE + y / PITCH - 1u;
    if (x >= CLOSE_LEFT)
        return VIDEO_PANEL_CLOSE;
    if (x >= UP_LEFT && video_panel_count(v) > VIDEO_PANEL_LINES)
        return x < DOWN_LEFT ? VIDEO_PANEL_UP : VIDEO_PANEL_DOWN;
    return x < BACK && has_back(v) ? VIDEO_PANEL_BACK : VIDEO_PANEL_NOTHING;
}

CODE static struct live_dialog_item *add(struct live_dialog_item *at, uint32_t kind, uint32_t colour, uint32_t x, uint32_t y, uint32_t w, uint32_t h)
{
    at->kind = (uint16_t)kind;
    at->colour = (uint16_t)colour;
    at->x = (int16_t)x;
    at->y = (int16_t)y;
    at->w = (uint16_t)w;
    at->h = (uint16_t)h;
    return at + 1;
}

CODE static struct live_dialog_item *letters(struct live_dialog_item *at, const char *text, uint32_t colour, uint32_t x, uint32_t y, uint32_t w)
{
    at->points = 14u;
    at->text = text;
    return add(at, LIVE_ITEM_TEXT, colour, x, y, w, LETTERS);
}

CODE static struct live_dialog_item *label(struct live_dialog_item *at, const char *text, uint32_t look, uint32_t x, uint32_t y, uint32_t w)
{
    at = add(at, LIVE_ITEM_BUTTON, look, x, y, w - GAP, PITCH - GAP);
    return letters(at, text, LIVE_TEXT_MIDDLE, x, y + MIDDLE, w - GAP);
}

CODE static uint32_t plain(const struct video_panel_view *v)
{
    return v->solid || v->finder ? LIVE_BUTTON_SOLID : LIVE_BUTTON_USUAL;
}

CODE static struct live_dialog_item *head(struct live_dialog_item *at, const struct video_panel_view *v, const char *title, uint32_t more)
{
    static const char back[] DATA = "Back", up[] DATA = "Up", down[] DATA = "Dn";
    const uint32_t x = video_panel_x(v), y = video_panel_y(v), from = has_back(v) ? BACK : 0u;
    const uint32_t usual = plain(v), look = v->focus == VIDEO_PANEL_HEAD ? LIVE_BUTTON_CHOSEN : usual;
    if (from)
        at = label(at, back, look, x, y, BACK);
    at = label(at, title, usual, x + from, y, (more ? UP_LEFT : CLOSE_LEFT) - from);
    if (more) {
        at = label(at, up, usual, x + UP_LEFT, y, BUTTON);
        at = label(at, down, usual, x + DOWN_LEFT, y, BUTTON);
    }
    at = add(at, LIVE_ITEM_BUTTON, from ? usual : look, x + CLOSE_LEFT, y, BUTTON - GAP, PITCH - GAP);
    return add(at, LIVE_ITEM_PICTURE, CANON_PICTURE_CLOSE, x + CLOSE_LEFT + (BUTTON - GAP - CLOSE_SIZE) / 2u,
               y + (PITCH - GAP - CLOSE_SIZE) / 2u, CLOSE_SIZE, CLOSE_SIZE);
}

#define ROOM (WIDTH - GAP - 2u * EDGE)

/* Break a sentence of up to VIDEO_PANEL_REASON_MOST letters at the last space that fits. The second line stays in the original text. */
CODE static struct live_dialog_item *reason(struct live_dialog_item *at, const char *why, char *upper, uint32_t x, uint32_t y)
{
    uint32_t cut = 0u, n = 0u;
    for (; n <= VIDEO_PANEL_REASON_LETTERS && why[n]; ++n)
        if (why[n] == ' ')
            cut = n;
    if (n <= VIDEO_PANEL_REASON_LETTERS)
        return letters(at, why, LIVE_TEXT_LEFT, x, y + MIDDLE, ROOM);
    const uint32_t first = cut ? cut : VIDEO_PANEL_REASON_LETTERS;
    for (uint32_t i = 0u; i < first; ++i)
        ((volatile char *)upper)[i] = why[i]; /* the image has no memcpy */
    upper[first] = 0;
    at = letters(at, upper, LIVE_TEXT_LEFT, x, y, ROOM);
    return letters(at, why + first + (cut != 0u), LIVE_TEXT_LEFT, x, y + PITCH - LETTERS, ROOM);
}

CODE static const char *value_of(const struct video_row *row, const struct video_panel_view *v, uint32_t grey, char *number)
{
    static const char dash[] DATA = "---";
    uint32_t setting = video_panel_setting(row);
#if VIDEO_HAS_MARKERS
    if (setting == VIDEO_NOTHING && row->values)
        setting = video_row_shows(row->setting); /* a row that opens a page and shows a value of it, as in the menu */
#endif
    if (setting != VIDEO_NOTHING)
        return row->values[video_setting_chosen(setting)];
    if (row->setting != VIDEO_NUMBER)
        return 0;
    if (grey)
        return dash;
    (void)video_number_text(v->number, number);
    return number;
}

CODE static struct live_dialog_item *row_text(struct live_dialog_item *at, const struct video_panel_view *v, struct video_panel_words *words,
                                           uint32_t line, uint32_t x, uint32_t y)
{
    const struct video_row *row = video_panel_row(v->page, line);
    if (!row)
        return at;
    const char *why = video_panel_reason(row);
    if (why && v->note == line + 1u)
        return reason(at, why, words->upper, x, y);
    const uint32_t grey = why ? LIVE_TEXT_GREY : 0u;
    const char *value = value_of(row, v, grey, words->number);
    at = letters(at, row->name, LIVE_TEXT_LEFT | grey, x, y + MIDDLE, ROOM);
    return value ? letters(at, value, LIVE_TEXT_RIGHT | grey, x, y + MIDDLE, ROOM) : at;
}

CODE static struct live_dialog_item *choice(struct live_dialog_item *at, const char *text, uint32_t used, uint32_t x, uint32_t y)
{
    if (used)
        at = add(at, LIVE_ITEM_FIELD, YELLOW, x, y + (PITCH - GAP - MARK) / 2u, MARK, MARK);
    return letters(at, text, LIVE_TEXT_LEFT, x + 3u * EDGE, y + MIDDLE, ROOM - 3u * EDGE);
}

CODE uint32_t video_panel_items(const struct video_panel_view *v, struct video_panel_words *words, struct live_dialog_item *out)
{
    static const char first[] DATA = "Assistance Functions";
    const struct video_row *list = v->list ? video_panel_row(v->page, v->list - 1u) : 0;
    const uint32_t count = v->list ? choices(list) : video_panel_rows(v->page);
    if (v->page >= VIDEO_ROW_PAGES || v->first > count - shown(count) || (v->list && !count))
        return 0u;
    const uint32_t x = video_panel_x(v), top = video_panel_y(v);
    const char *title = list ? list->name : v->page == VIDEO_PAGE_FIRST ? first : video_pages[v->page].title;
    const uint32_t used = list ? video_setting_chosen(video_panel_setting(list)) : 0u;
    struct live_dialog_item *at = out;
    if (plain(v) == LIVE_BUTTON_SOLID)
        at = add(at, LIVE_ITEM_GROUND, 0u, x, top, WIDTH, (1u + shown(count)) * PITCH);
    at = head(at, v, title, count > VIDEO_PANEL_LINES);
    for (uint32_t i = 0u; i < shown(count); ++i) {
        const uint32_t line = v->first + i, y = top + (1u + i) * PITCH;
        at = add(at, LIVE_ITEM_BUTTON, line == v->focus ? LIVE_BUTTON_CHOSEN : plain(v), x, y, WIDTH - GAP, PITCH - GAP);
        if (list)
            at = choice(at, list->values[line], line == used, x + EDGE, y);
        else
            at = row_text(at, v, words, line, x + EDGE, y);
    }
    return (uint32_t)(at - out);
}
