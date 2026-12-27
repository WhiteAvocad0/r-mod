/* SPDX-License-Identifier: GPL-2.0-or-later */
/* The letters in a diagram, for a test that reads them: seven rows of five points each. */
#ifndef VIDEO_TOOLS_LETTERS_H
#define VIDEO_TOOLS_LETTERS_H
#include "support/diagram_map.h"

#include <map>
#include <string>

inline const std::map<std::string, char> letters = {
    {" ### #   ##   ##   ##   ##   # ### ", '0'}, {"  #   ##    #    #    #    #   ### ", '1'}, {" ### #   #    #  ##  #   #    #####", '2'},
    {"#####   #   #     #     ##   # ### ", '3'}, {"   #   ##  # # #  # #####   #    # ", '4'}, {"######    ####     #    ##   # ### ", '5'},
    {"  ##  #   #    #### #   ##   # ### ", '6'}, {"#####    #   #   #    #   #    #   ", '7'}, {" ### #   ##   # ### #   ##   # ### ", '8'},
    {" ### #   ##   # ####    #   #  ##  ", '9'}, {"#### #   ##   ##### # #  #  # #   #", 'R'}, {"#   ### ### # ## # ##   ##   ##   #", 'M'},
    {"      #####   ##   # ####    # ### ", 'g'}, {"#### #   ##   ##### #   ##   ##### ", 'B'}, {" ### #   ##    #    #    #   # ### ", 'C'},
    {"     #   ##   ##   # ####    # ### ", 'y'}, {" ### #   ##    # ####   ##   # ### ", 'G'}, {"#   ##   # # #   #    #    #    #  ", 'Y'},
    {" ##    #    #    #    #    #   ### ", 'l'}};

/* The word that stands in a map from cell x and line y on. A point of a letter is "wide" cells and "tall" lines large, and lines and letters have the
 * count "drawn". Something that is no letter ends the word. */
inline std::string word_in(const DiagramMap &map, uint32_t x, uint32_t y, uint32_t wide, uint32_t tall, uint32_t drawn = 255u)
{
    std::string word;
    for (;; x += 6u * wide) {
        std::string points;
        for (uint32_t i = 0u; i < 35u * wide * tall; ++i) {
            const uint32_t row = i / (5u * wide), column = i % (5u * wide);
            const bool on = x + column < map.cells() && y + row < map.lines() && map.count(x + column, y + row) == drawn;
            if (row % tall == 0u && column % wide == 0u)
                points += on ? '#' : ' ';
            else if ((points.at(row / tall * 5u + column / wide) == '#') != on)
                return word; /* half of a point */
        }
        const auto letter = letters.find(points);
        if (letter == letters.end())
            return word;
        word += letter->second;
    }
}
#endif
