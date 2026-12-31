/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Only calculation: no hardware, nothing of Canon's is read or called.
 * The way through the panel (video_panel.h). The caller makes the change after a choice. */
#include "video_panel.h"
#include "video_settings.h"
#ifdef OBSERVER_FIRMWARE
#define CODE __attribute__((section(".resident_text")))
#else
#define CODE
#endif

CODE void video_panel_begin(struct video_panel_way *w)
{
    w->page = VIDEO_PAGE_FIRST;
    w->list = w->first = w->focus = w->note = w->depth = 0u;
    w->setting = w->value = 0u;
}

CODE static uint32_t lines(const struct video_panel_way *w)
{
    struct video_panel_view view;
    view.page = w->page;
    view.list = w->list;
    return video_panel_count(&view);
}

/* Keep the focus in sight and fill the last screen even if a line went away. */
CODE void video_panel_fit(struct video_panel_way *w)
{
    const uint32_t count = lines(w), last = count > VIDEO_PANEL_LINES ? count - VIDEO_PANEL_LINES : 0u;
    if (w->note > count)
        w->note = 0u;
    if (!count)
        w->focus = VIDEO_PANEL_HEAD;
    if (w->focus != VIDEO_PANEL_HEAD) {
        if (w->focus >= count)
            w->focus = count - 1u;
        if (w->first > w->focus)
            w->first = w->focus;
        if (w->focus >= w->first + VIDEO_PANEL_LINES)
            w->first = w->focus + 1u - VIDEO_PANEL_LINES;
    }
    if (w->first > last)
        w->first = last;
}

CODE uint32_t video_panel_back(struct video_panel_way *w)
{
    w->note = 0u;
    if (w->list) {
        w->focus = w->list - 1u;
        w->list = 0u;
    } else if (w->depth) {
        --w->depth;
        w->page = w->before[w->depth].page;
        w->focus = w->before[w->depth].focus;
    } else {
        return VIDEO_PANEL_GOES_ON;
    }
    w->first = 0u;
    video_panel_fit(w);
    return VIDEO_PANEL_GOES_ON;
}

CODE static void open_page(struct video_panel_way *w, uint32_t page)
{
    if (w->depth >= VIDEO_PANEL_DEPTH)
        return;
    w->before[w->depth].page = (uint8_t)w->page;
    w->before[w->depth].focus = (uint8_t)w->focus;
    ++w->depth;
    w->page = page;
    w->first = w->focus = 0u;
    video_panel_fit(w);
}

CODE static uint32_t setting_press(struct video_panel_way *w, uint32_t setting)
{
    const uint32_t count = video_setting_values(setting), chosen = video_setting_chosen(setting);
    if (count > 3u) {
        w->list = w->focus + 1u;
        w->focus = chosen;
        w->first = 0u;
        video_panel_fit(w);
        return VIDEO_PANEL_GOES_ON;
    }
    w->setting = setting;
    w->value = chosen + 1u < count ? chosen + 1u : 0u;
    return VIDEO_PANEL_CHOOSES;
}

CODE uint32_t video_panel_press(struct video_panel_way *w)
{
    w->note = 0u;
    video_panel_fit(w);
    if (w->focus == VIDEO_PANEL_HEAD)
        return w->list || w->depth ? video_panel_back(w) : VIDEO_PANEL_CLOSES;
    const struct video_row *row = video_panel_row(w->page, w->list ? w->list - 1u : w->focus);
    if (!row)
        return VIDEO_PANEL_GOES_ON;
    if (video_panel_reason(row)) {
        if (w->list)
            video_panel_back(w);
        w->note = w->focus + 1u;
    } else if (w->list) {
        w->setting = video_panel_setting(row);
        w->value = w->focus;
        video_panel_back(w);
        return VIDEO_PANEL_CHOOSES;
    } else if (row->setting == VIDEO_RESETS) {
        return VIDEO_PANEL_RESETS;
    } else if (row->setting == VIDEO_NUMBER) {
        return VIDEO_PANEL_OPENS_LINE;
    } else if (video_panel_setting(row) != VIDEO_NOTHING) {
        return setting_press(w, video_panel_setting(row));
    } else {
        open_page(w, row->setting - VIDEO_OPENS);
    }
    return VIDEO_PANEL_GOES_ON;
}

CODE void video_panel_move(struct video_panel_way *w, uint32_t down)
{
    w->note = 0u;
    const uint32_t count = lines(w);
    if (w->focus == VIDEO_PANEL_HEAD)
        w->focus = down || !count ? 0u : count - 1u;
    else if (down)
        w->focus = w->focus + 1u < count ? w->focus + 1u : VIDEO_PANEL_HEAD;
    else
        w->focus = w->focus ? w->focus - 1u : VIDEO_PANEL_HEAD;
    video_panel_fit(w);
}

/* An arrow turns a whole screen. At an end some lines can be the same as before. */
CODE static void scroll(struct video_panel_way *w, uint32_t down)
{
    const uint32_t count = lines(w);
    if (count <= VIDEO_PANEL_LINES)
        return;
    if (down)
        w->first += VIDEO_PANEL_LINES;
    else
        w->first = w->first > VIDEO_PANEL_LINES ? w->first - VIDEO_PANEL_LINES : 0u;
    if (w->first > count - VIDEO_PANEL_LINES)
        w->first = count - VIDEO_PANEL_LINES;
    w->focus = w->first;
}

CODE uint32_t video_panel_tap(struct video_panel_way *w, uint32_t at)
{
    w->note = 0u;
    if (at == VIDEO_PANEL_CLOSE)
        return VIDEO_PANEL_CLOSES;
    if (at == VIDEO_PANEL_BACK)
        return video_panel_back(w);
    if (at == VIDEO_PANEL_UP || at == VIDEO_PANEL_DOWN)
        scroll(w, at == VIDEO_PANEL_DOWN);
    if (at >= VIDEO_PANEL_LINE && at < VIDEO_PANEL_LINE + VIDEO_PANEL_LINES) {
        const uint32_t line = w->first + at - VIDEO_PANEL_LINE;
        if (line < lines(w)) {
            w->focus = line;
            return video_panel_press(w);
        }
    }
    return VIDEO_PANEL_GOES_ON;
}
