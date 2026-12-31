/* SPDX-License-Identifier: GPL-2.0-or-later */
/* A page of Canon's menu with its rows, as a gmock object behind video_menu_api. One file of a test program includes it. */
#ifndef VIDEO_TOOLS_VIDEO_MENU_CANON_H
#define VIDEO_TOOLS_VIDEO_MENU_CANON_H
#include "support/canon_memory.h"

extern "C" {
#include "video_menu.h"
}

class MenuPage {
public:
    static constexpr uint32_t PAGE = 0x25u, DIALOG = 0x4000u;
    MOCK_METHOD(uint32_t, dialog, (uint32_t page));
    MOCK_METHOD(void, name, (uint32_t dialog, uint32_t item, uint32_t entry));
    MOCK_METHOD(void, draw, (uint32_t dialog));
    MenuPage()
    {
        now = this;
        ON_CALL(*this, dialog).WillByDefault([](uint32_t page) { return page == PAGE ? +DIALOG : 0u; });
    }
    /* The number of the entry, and in the lower half of the second word that of its item in the dialog */
    uint32_t rows[VIDEO_MENU_ROWS][2] = {{0x90u, 0xABCD000Au}, {0x91u, 0xABCD000Bu}, {CANON_MENU_ENTRY_MANUAL_URL, 0xABCD000Cu},
                                         {CANON_MENU_ENTRY_CERTIFICATION_LOGO, 0xABCD000Du}, {0u, 0xABCD000Eu},    {0u, 0xABCD000Fu},    {0u, 0xABCD0010u}};
    static inline MenuPage *now = nullptr;
};

extern "C" const struct video_menu_api video_menu_api = {
    [](uint32_t address) { return canon_memory().read(address); },
    [](uint32_t page) { return MenuPage::now->dialog(page); },
    [](uint32_t n) -> const uint32_t * {
        EXPECT_LT(n, VIDEO_MENU_ROWS) << "Canon stops the camera";
        return MenuPage::now->rows[n % VIDEO_MENU_ROWS];
    },
    [](uint32_t dialog, uint32_t item, uint32_t entry) { MenuPage::now->name(dialog, item, entry); },
    [](uint32_t dialog) { MenuPage::now->draw(dialog); },
};
#endif
