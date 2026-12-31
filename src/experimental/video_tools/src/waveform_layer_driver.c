/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Hardware driver: the layer of the display that shows the maps of the waveform unit (waveform_driver.h).
 *
 * Canon keeps the address of the last map and shows it again when the display comes on. So a hidden layer stays hidden only by a
 * number of our own among those who hide it.
 *
 * Both calls put an order into the queue of Canon's display task, which carries them out one after the other. They refuse only a number from 999 on and
 * a layer that does not exist, so their answer says nothing here. Canon has ten places for such numbers; with all of them taken it would use the first
 * one, that of somebody else, without a word. */
#include "waveform_driver.h"
#ifdef OBSERVER_FIRMWARE
#define CODE __attribute__((section(".resident_text")))
#else
#define CODE
#endif

#define S scopes_state
#define WAVEFORM_LAYER 0x20u
#define WHO 998u /* our number for hiding the layer: nobody else uses it, and Canon takes numbers up to this one */

CODE void waveform_layer_hide(void)
{
    if (S.shown)
        scopes_api.hide(WHO, WAVEFORM_LAYER, 0u, 0u);
    S.hidden |= S.shown;
    S.shown = 0u;
}

/* Returns 1 when Canon has refused it. Colours and opacity go before the first map only. A map of a live view that has ended is not
 * shown over the next one, and that is no fault: the next tick sees the change. */
CODE uint32_t waveform_layer_show(uint32_t map)
{
    if (!S.shown && (scopes_api.colour(S.plan.colour) || scopes_api.opacity(S.plan.layer[0], SCOPES_OPACITY)))
        return 1u;
    S.plan.layer[SCOPES_LAYER_LOW] = SCOPES_MAP_LOW(map);
    S.plan.layer[SCOPES_LAYER_HIGH] = SCOPES_MAP_HIGH;
    if (!waveform_same_picture())
        return 0u;
    if (scopes_api.show(S.plan.layer))
        return 1u;
    if (S.hidden)
        scopes_api.unhide(WHO, WAVEFORM_LAYER, 0u, 0u); /* after the new map, or the old one is seen for a moment */
    S.hidden = S.trouble = 0u;
    S.shown = 1u;
    S.last = map;
    return 0u;
}
