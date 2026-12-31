/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Two of Canon's pages as the camera has them in its ROM, with the forms and places that video_number_form.c looks for. The values are made up. */
#ifndef VIDEO_TOOLS_CANON_NUMBER_PAGES_H
#define VIDEO_TOOLS_CANON_NUMBER_PAGES_H
#include "support/canon_memory.h"

using Words = std::vector<uint32_t>;

struct CanonItem {
    uint32_t kind, number, x, y, width, height;
    std::vector<uint32_t> lengths; /* bytes of the value of each property */

    Words words() const
    {
        Words out = {kind | static_cast<uint32_t>(lengths.size()) << 16, number, x | y << 16, width | height << 16};
        for (uint32_t n = 0; n < lengths.size(); ++n) {
            out.push_back((n + 1) << 8 | lengths[n] << 24);
            for (uint32_t i = 0; i < lengths[n] / 4; ++i)
                out.push_back(1000 * number + 10 * n + i);
        }
        return out;
    }
};

inline Words head(uint32_t items, uint32_t properties)
{
    Words out = {1, 1 | items << 16, properties, 0x70, 0x71, 0x72, 0x73, 52};
    for (uint32_t i = 0; i < 11; ++i)
        out.push_back(0x80 + i);
    return out;
}

/* The page with three digits */
inline std::vector<CanonItem> digit_items()
{
    const std::vector<uint32_t> none = {4}, patch(3, 4), arrow(6, 4), frame(4, 4), digit = {4, 4, 4, 4, 4, 8, 8, 4, 4, 4, 4, 4, 8, 8, 4, 4};
    std::vector<CanonItem> out = {{2, 2, 130, 400, 222, 60, frame}, {2, 3, 368, 400, 222, 60, frame},
                                  {22, 4, 261, 202, 62, 76, none}, {22, 5, 323, 202, 74, 76, none}, {22, 6, 397, 202, 62, 76, none}};
    for (uint32_t n = 0; n < 3; ++n)
        out.push_back({10, 7 + n, 261 + 74 * n, 202, 50, 76, frame});
    for (uint32_t n = 0; n < 3; ++n)
        out.push_back({3, 10 + n, 261 + 74 * n, 202, 50, 76, digit});
    out.insert(out.end(), {{22, 13, 200, 280, 172, 112, none}, {10, 14, 243, 286, 86, 56, patch}, {1, 15, 272, 307, 28, 14, arrow},
                           {22, 16, 200, 88, 172, 112, none}, {10, 17, 243, 138, 86, 56, patch}, {1, 18, 272, 159, 28, 14, arrow}});
    return out;
}

/* The beginning of the page with a line of text above its digits, up to this line */
inline std::vector<CanonItem> line_items()
{
    return {{14, 2, 1, 2, 3, 4, {4, 4}}, {14, 3, 1, 2, 3, 4, {}}, {10, 4, 1, 2, 3, 4, {4, 4, 4, 4}}, {10, 5, 1, 2, 3, 4, {4, 4, 4, 4}},
            {10, 6, 1, 2, 3, 4, {4, 4, 4, 4}}, {10, 7, 1, 2, 3, 4, {4, 8, 4, 0}}, {14, 8, 50, 84, 620, 44, {4, 4}}};
}

inline Words page(Words out, const std::vector<CanonItem> &items)
{
    for (const CanonItem &item : items) {
        const Words words = item.words();
        out.insert(out.end(), words.begin(), words.end());
    }
    return out;
}
#endif
