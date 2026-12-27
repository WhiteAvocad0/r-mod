/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Only calculation: no hardware, nothing of Canon's is read or called.
 * The hint in the viewfinder (quick_row.h): one line that says which button opens the quick row. The rear screen has a symbol to touch, the viewfinder has
 * nothing to see until the row is open. It comes when the eye has looked for a second, stays for three, and does that at five looks after a start.
 * Once the row has been opened in the viewfinder its setting goes to Off, and the menu can switch it on again. */
#include "quick_row.h"
#include "video_settings.h"
#ifdef OBSERVER_FIRMWARE
#define CODE __attribute__((section(".resident_text")))
#define DATA __attribute__((section(".resident_rodata")))
#else
#define CODE
#define DATA
#endif

struct quick_hint_state quick_hint_state;
#define S quick_hint_state
#define COMES 50u /* ticks */
#define GOES (COMES + 150u)
#define LOOKS 5u
/* In the 720 x 540 steps of the viewfinder, where the row stands when it is open */
#define LEFT 180u
#define TOP 340u
#define WIDTH 360u
#define HEIGHT 32u
#define LETTERS 24u
#define POINTS 16u

CODE void quick_hint_step(uint32_t calm)
{
    if (video_setting_chosen(VIDEO_SET_QUICK_HINT) != VIDEO_ON) {
        S.looks = 0u; /* switched on again it counts anew */
        calm = 0u;
    }
    if (!calm || (!S.ticks && S.looks >= LOOKS)) {
        S.ticks = 0u;
        S.on = 0u;
        return;
    }
    S.ticks += S.ticks <= GOES;
    S.looks += S.ticks == COMES;
    S.on = S.ticks >= COMES && S.ticks < GOES;
}

CODE static void place(struct live_dialog_item *item, uint32_t kind, uint32_t top, uint32_t height)
{
    item->kind = (uint16_t)kind;
    item->colour = LIVE_TEXT_MIDDLE; /* a ground has no colour of its own */
    item->x = LEFT;
    item->y = (int16_t)top;
    item->w = WIDTH;
    item->h = (uint16_t)height;
    item->points = POINTS;
}

CODE uint32_t quick_hint_items(uint32_t button, struct live_dialog_item *out)
{
    static const char words[][28] DATA = {
        [VIDEO_BUTTON_DOF] = "Hold the DOF button: scopes", [VIDEO_BUTTON_SET] = "Hold SET: scopes", [VIDEO_BUTTON_MAGNIFY] = "Hold Magnify: scopes",
    };
    place(&out[0], LIVE_ITEM_GROUND, TOP, HEIGHT);
    place(&out[1], LIVE_ITEM_TEXT, TOP + (HEIGHT - LETTERS) / 2u, LETTERS);
    out[1].text = words[button];
    return 2u;
}
