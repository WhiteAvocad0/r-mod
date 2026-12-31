// SPDX-License-Identifier: GPL-2.0-or-later
// video_page.c keeps room for the descriptions of all pages by the counts VIDEO_LIST_ROWS and VIDEO_PLAIN_ROWS. In each kind of image they have to be those of
// the rows (video_rows.c), or the menu would not open.
// Real: video_rows.c, video_settings.c, video_marker_numbers.c, video_line.c.
// Mocks: none.
// Limits: the counts are exactly those of the rows, for images with no option, with each option and with all.
#include <gtest/gtest.h>

extern "C" {
#include "live_dialog.h"
#include "scopes.h"
#include "video_menu.h"
#include "video_page.h"
#include "video_settings.h"
struct scopes_state scopes_state;
struct video_choice_state video_choice_state;
}

namespace {
TEST(PageRoom, is_there_for_all_rows_of_this_image)
{
    uint32_t lists = 0, plain = 0;
    for (const video_page_rows &page : video_pages) {
        EXPECT_GT(page.count, 0u) << page.title << ": a page without rows must not be there";
        EXPECT_LE(page.count, VIDEO_ROWS_MOST) << page.title;
        for (uint32_t n = 0; n < page.count; ++n)
            ++(page.rows[n].setting < VIDEO_OPENS ? lists : plain);
    }
    EXPECT_EQ(lists, VIDEO_LIST_ROWS);
    EXPECT_EQ(plain, VIDEO_PLAIN_ROWS);
    EXPECT_EQ(static_cast<uint32_t>(LIVE_VIDEO_PAGES), static_cast<uint32_t>(VIDEO_PAGES));
}
} // namespace
