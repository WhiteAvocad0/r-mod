/* SPDX-License-Identifier: GPL-2.0-or-later */
/* The six colours of false color as red, green and blue, from dark to bright. false_color.c has them in the form of the display (Y, Cb, Cr), and
 * false_color_key.c in the form of Canon's window system. Both are compared with this one list. */
#ifndef VIDEO_TOOLS_FALSE_COLOURS_H
#define VIDEO_TOOLS_FALSE_COLOURS_H
struct FalseColour {
    const char *word; /* on the key */
    unsigned red, green, blue;
};
inline const FalseColour false_colours[6] = {{"Black", 178u, 0u, 254u}, {"Low", 0u, 0u, 255u},     {"18%", 0u, 255u, 0u},
                                             {"+1", 255u, 178u, 178u},  {"High", 255u, 255u, 0u}, {"Clip", 255u, 0u, 0u}};
#endif
