/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Only calculation: no hardware, nothing of Canon's is read or called.
 * A tap on the diagram on the rear screen changes its size (quick_row.h), when the row "Tap on Scope" of the menu says so.
 *
 * The finger is ours only on the part of the diagram that lies between Canon's own touch fields, so every button of Canon's stays Canon's, with a diagram in
 * Fullscreen too. While a new size is on its way there is no diagram for a moment. Its place stays ours then, for three seconds at the most, and a tap
 * there does nothing: a quick second tap must not move Canon's AF point in a clip. */
#include "quick_row.h"
#include "scopes.h"
#include "video_settings.h"
#ifdef OBSERVER_FIRMWARE
#define CODE __attribute__((section(".resident_text")))
#else
#define CODE
#endif

struct quick_tap_state quick_tap_state;
#define S quick_tap_state
#define AWAY 150u /* ticks: 3 s */
/* Quarters of the 720 x 480 steps: right of the AF method (up to 103), left of the buttons at the right (from 594 on), below those of the upper line (up to
 * 75) and above the exposure (from 420 on) */
#define LEFT 26u
#define RIGHT 148u
#define TOP 19u
#define BOTTOM 105u

CODE static uint32_t least(uint32_t a, uint32_t b)
{
    return a < b ? a : b;
}
CODE static uint32_t most(uint32_t a, uint32_t b)
{
    return a > b ? a : b;
}

/* The part of a box that lies between Canon's touch fields, 0: none */
CODE static uint32_t between(uint32_t box)
{
    const uint32_t x = box & 255u, y = box >> 8 & 255u, left = most(x, LEFT), top = most(y, TOP);
    const uint32_t right = least(x + (box >> 16 & 255u), RIGHT), bottom = least(y + (box >> 24), BOTTOM);
    return left < right && top < bottom ? left | top << 8 | (right - left) << 16 | (bottom - top) << 24 : 0u;
}

CODE uint32_t quick_tap_box(uint32_t rear)
{
    const uint32_t box = quick_drag_diagram();
    S.away = box ? 0u : S.away + (S.away <= AWAY);
    if (!rear || video_setting_chosen(VIDEO_SET_SCOPE_TAP) == VIDEO_TAP_OFF || video_setting_chosen(VIDEO_SET_SCOPE_REAR) != VIDEO_ON || S.away > AWAY)
        S.box = 0u;
    else if (box)
        S.box = between(box);
    return S.box;
}

CODE void quick_tap(uint32_t contact)
{
    const uint32_t vector = (scopes_state.scope & VIDEO_SCOPE) == SCOPES_VECTORSCOPE, setting = vector ? VIDEO_SET_VECTOR_SIZE : VIDEO_SET_WAVEFORM_SIZE;
    const uint32_t tap = video_setting_chosen(VIDEO_SET_SCOPE_TAP), now = video_setting_chosen(setting);
    if (tap == VIDEO_TAP_OFF || quick_drag_moved(contact) || !quick_drag_diagram() || now != video_setting_used(setting) ||
        vector != VIDEO_KIND_LIKE_VECTOR(video_setting_chosen(VIDEO_SET_SCOPE_KIND))) /* the last choice is not on the screen yet */
        return;
    /* A Fullscreen of the menu ends with a tap in any case. The vectorscope at Gain 4x has one size, so nothing changes */
    const uint32_t sizes = least(video_setting_values(setting), tap == VIDEO_TAP_FULLSCREEN ? VIDEO_FULLSCREEN + 1u : VIDEO_FULLSCREEN);
    quick_row_put_size(setting, now + 1u < sizes ? now + 1u : VIDEO_NORMAL);
}
