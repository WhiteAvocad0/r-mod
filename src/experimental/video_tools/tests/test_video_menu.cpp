/* SPDX-License-Identifier: GPL-2.0-or-later */
/* The two entries of Canon's Setup menu that choose the diagram and the framing lines (video_menu.c): their names, what SET does, and that all others stay
 * Canon's. Built for an image with framing lines and for one without.
 * Real: video_menu.c. Mocks: a page of Canon's menu with its rows (support/video_menu_canon.h) and the state of the diagrams.
 * Limits: the entry in the first and in the last row of a page, all numbers of texts and entries beside ours, each reason why there is no diagram and
 * numbers above the last one. */
#include "support/video_menu_canon.h"

extern "C" {
#include "scopes.h"
#include "video_menu.h"
}
struct scopes_state scopes_state;
struct video_choice_state video_choice_state;

using ::testing::InSequence;
using ::testing::NiceMock;

namespace {

constexpr uint32_t URL = CANON_MENU_ENTRY_MANUAL_URL, LOGOS = CANON_MENU_ENTRY_CERTIFICATION_LOGO, PAGE = MenuPage::PAGE, DIALOG = MenuPage::DIALOG;
constexpr uint32_t DEFAULT = VIDEO_DEFAULT, CHOSEN = VIDEO_CHOSEN, LINES = VIDEO_MARKERS;

class VideoMenu : public ::testing::Test {
protected:
    void SetUp() override
    {
        canon_memory().clear();
        canon_memory()[CANON_MENU_PAGE_STARTED] = PAGE;
        scopes_state = {};
        video_choice_state = {};
    }
    static std::string scope_name()
    {
        const char *name = video_menu_text(CANON_TEXT_ID_MANUAL_URL);
        return name ? name : "Canon's";
    }
    static std::string lines_name()
    {
        const char *name = video_menu_text(CANON_TEXT_ID_CERTIFICATION_LOGO);
        return name ? name : "Canon's";
    }
    /* Canon looks up what the entry starts, and starts it */
    static uint32_t press(uint32_t entry)
    {
        uint32_t record[5] = {7u, 7u, 7u, 7u, 7u};
        EXPECT_EQ(video_menu_record(entry, record), 1u);
        EXPECT_EQ(record[0], entry & 0x7FFFFFFFu);
        EXPECT_EQ(record[1] | record[2] | record[3], 0u); /* no condition */
        uint32_t (*const start)(void) = record[0] == URL ? video_menu_next_scope : MARKERS_START;
        EXPECT_EQ(record[4], static_cast<uint32_t>(reinterpret_cast<uintptr_t>(start)));
        return start();
    }
#ifdef R5_MARKERS
    static constexpr uint32_t (*MARKERS_START)(void) = video_menu_next_markers;
#else
    static constexpr uint32_t (*MARKERS_START)(void) = nullptr;
#endif
    NiceMock<MenuPage> page;
};

TEST_F(VideoMenu, SetGoesThroughTheDiagramsAndTheNameFollowsAtOnce)
{
    video_choice_state.choice = CHOSEN | SCOPES_WAVEFORM;
    EXPECT_EQ(scope_name(), "Scope: Waveform");
    const std::pair<uint32_t, const char *> next[] = {
        {SCOPES_PARADE, "Scope: RGB parade"}, {SCOPES_VECTORSCOPE, "Scope: Vectorscope"}, {0u, "Scope: Off"}, {SCOPES_WAVEFORM, "Scope: Waveform"}};
    for (const auto &[scope, name] : next) {
        InSequence order;
        EXPECT_CALL(page, name(DIALOG, 12u, URL));
        EXPECT_CALL(page, draw(DIALOG));
        EXPECT_EQ(press(URL), VIDEO_NOT_STARTED); /* no page was opened */
        EXPECT_EQ(video_choice_state.choice, CHOSEN | VIDEO_SCOPE_SET | scope); /* the lines stay as they were */
        EXPECT_EQ(scope_name(), name);
    }
}

TEST_F(VideoMenu, TheOtherTextsAndEntriesAreCanons)
{
    for (uint32_t text = 0u; text < 0x4000u; ++text)
        if (text != CANON_TEXT_ID_MANUAL_URL && text != CANON_TEXT_ID_CERTIFICATION_LOGO) {
            ASSERT_EQ(video_menu_text(text), nullptr) << text;
        }
    uint32_t record[5] = {7u, 7u, 7u, 7u, 7u};
    for (uint32_t entry = 0u; entry < 0x200u; ++entry)
        if (entry != URL && entry != LOGOS) {
            ASSERT_EQ(video_menu_record(entry, record), 0u) << entry;
        }
    EXPECT_EQ(video_menu_record(0xFFFFFFFFu, record), 0u);
    EXPECT_THAT(record, ::testing::Each(7u));
}

TEST_F(VideoMenu, TheFirstBitOfTheNumberCountsAsLittleAsWithCanon)
{
    page.rows[2][0] |= 0x80000000u;
    EXPECT_CALL(page, name(DIALOG, 12u, URL | 0x80000000u)); /* the row gets its whole number back */
    press(URL | 0x80000000u);
    EXPECT_EQ(scope_name(), "Scope: RGB parade");
}

/* The file is read while the page is open: SET first only puts the right name there */
TEST_F(VideoMenu, SetGoesOnFromTheNameOnTheScreen)
{
    EXPECT_EQ(scope_name(), "Scope: Waveform"); /* the default until the file is read */
    video_choice_state.choice = CHOSEN | SCOPES_VECTORSCOPE;
    EXPECT_CALL(page, draw).Times(2);
    press(URL);
    EXPECT_EQ(video_choice_state.choice, CHOSEN | SCOPES_VECTORSCOPE);
    press(URL);
    EXPECT_EQ(scope_name(), "Scope: Off");
}

TEST_F(VideoMenu, SetWithoutANameOnTheScreenChangesAtOnce)
{
    press(URL);
    EXPECT_EQ(video_choice_state.choice, DEFAULT + 1u + VIDEO_SCOPE_SET);
}

TEST_F(VideoMenu, TheEntryIsFoundInEachRowOfThePage)
{
    for (uint32_t at = 0u; at < VIDEO_MENU_ROWS; ++at) {
        for (uint32_t n = 0u; n < VIDEO_MENU_ROWS; ++n)
            page.rows[n][0] = n == at ? URL : 0x90u + n;
        EXPECT_CALL(page, name(DIALOG, 10u + at, URL));
        EXPECT_CALL(page, draw(DIALOG));
        press(URL);
        ::testing::Mock::VerifyAndClearExpectations(&page);
    }
}

TEST_F(VideoMenu, StartedFromElsewhereNoRowIsTouched)
{
    EXPECT_CALL(page, name).Times(0);
    EXPECT_CALL(page, draw).Times(0);
    canon_memory()[CANON_MENU_PAGE_STARTED] = 0x38u; /* a page without a dialog */
    press(URL);
    EXPECT_EQ(scope_name(), "Scope: RGB parade");
    canon_memory()[CANON_MENU_PAGE_STARTED] = PAGE;
    page.rows[2][0] = 0x92u; /* a page without the entry */
    press(URL);
    EXPECT_EQ(scope_name(), "Scope: Vectorscope");
}

TEST_F(VideoMenu, TheNameSaysWhyNoDiagramIsPossible)
{
    const std::pair<uint32_t, const char *> whys[] = {{SCOPES_PHOTOS, ": movie mode only"}, {SCOPES_CABLE, ": not with HDMI"}, {SCOPES_HOT, ": camera too hot"},
                                                      {SCOPES_WIDE, ": not in 8K/4K 100p"}, {SCOPES_FAULTY, ": fault, retrying"}};
    const char *const names[] = {"Waveform", "RGB parade", "Vectorscope"};
    for (const auto &[why, text] : whys) {
        scopes_state.hindered = why;
        for (uint32_t scope = 1u; scope <= 3u; ++scope) {
            video_choice_state.choice = CHOSEN | scope;
            EXPECT_EQ(scope_name(), std::string(names[scope - 1u]) + text);
        }
        video_choice_state.choice = CHOSEN;
        EXPECT_EQ(scope_name(), "Scope: Off");
    }
    video_choice_state.choice = CHOSEN | SCOPES_WAVEFORM;
    for (uint32_t other : {static_cast<uint32_t>(SCOPES_NOTHING), static_cast<uint32_t>(SCOPES_HINDRANCES), 0xFFFFFFFFu}) {
        scopes_state.hindered = other;
        EXPECT_EQ(scope_name(), "Scope: Waveform") << other;
    }
}

#ifdef R5_MARKERS
TEST_F(VideoMenu, SetOnTheSecondEntrySwitchesTheLinesAndNothingElse)
{
    video_choice_state.choice = CHOSEN | LINES | SCOPES_PARADE;
    EXPECT_EQ(lines_name(), "Markers: On");
    for (bool on : {false, true}) {
        InSequence order;
        EXPECT_CALL(page, name(DIALOG, 13u, LOGOS));
        EXPECT_CALL(page, draw(DIALOG));
        EXPECT_EQ(press(LOGOS), VIDEO_NOT_STARTED);
        EXPECT_EQ(video_choice_state.choice, CHOSEN | VIDEO_MARKERS_SET | SCOPES_PARADE | (on ? LINES : 0u));
        EXPECT_EQ(lines_name(), on ? "Markers: On" : "Markers: Off");
    }
}

TEST_F(VideoMenu, TheSecondEntryToGoesOnFromTheNameOnTheScreen)
{
    EXPECT_EQ(lines_name(), "Markers: On");
    video_choice_state.choice = CHOSEN;
    press(LOGOS);
    EXPECT_EQ(video_choice_state.choice, CHOSEN);
    EXPECT_EQ(lines_name(), "Markers: Off");
    press(LOGOS);
    EXPECT_EQ(lines_name(), "Markers: On");
    video_choice_state = {};
    press(LOGOS); /* no name on the screen, and no file read */
    EXPECT_EQ(video_choice_state.choice, (DEFAULT & ~LINES) | VIDEO_MARKERS_SET);
}
#else
TEST_F(VideoMenu, AnImageWithoutLinesLeavesTheSecondEntryToCanon)
{
    uint32_t record[5];
    EXPECT_EQ(video_menu_record(LOGOS, record), 0u);
    EXPECT_EQ(lines_name(), "Canon's");
}
#endif

} // namespace
