// SPDX-License-Identifier: GPL-2.0-or-later
// The type Select Line from the choice to the camera: the settings and their file, the words for the waveform unit, the line over the live picture.
// Several C files together (video_settings.c, scopes_plan.c, scopes_look.c, scopes_marks.c, video_line.c); each one has tests of its own too.
// Real: these five. Mocks: Canon's functions for the objects of its layer, and its memory. Limits: the first and the last line in both heights of the
// picture that the unit gets, the types beside Select Line, a line of a damaged file.
#include "support/canon_memory.h"

extern "C" {
#include "scopes.h"
#include "scopes_marks.h"
#include "video_line.h"
#include "video_menu.h"
#include "video_settings.h"
}

extern "C" {
struct scopes_state scopes_state;
struct video_choice_state video_choice_state;
const struct scopes_api scopes_api = [] {
    struct scopes_api api = {};
    api.active = [] { return 1u; };
    api.read = [](uint32_t address) { return canon_memory().read(address); };
    api.write = [](uint32_t address, uint32_t value) { canon_memory().write(address, value); };
    return api;
}();
uint32_t scopes_pointer_ok(uint32_t pointer, uint32_t)
{
    return pointer >= 0x1000 && !(pointer & 3);
}
}

namespace {

constexpr uint32_t kSquare = 5, kRecord = 0x01000000, kRow = kRecord + 0x18C;
uint32_t place(uint32_t n)
{
    return CANON_DRAW_FRAME_OBJECTS + 12 * n;
}
std::map<uint32_t, uint32_t> properties; // of the line, by Canon's numbers
} // namespace

extern "C" {
const struct scopes_marks_api scopes_marks_api = {
    [](uint32_t kind) {
        const uint32_t at = place(kind == kSquare ? 8 : 9);
        canon_memory()[at] = kind;
        canon_memory()[at + 4] = 0x6000;
        return at;
    },
    [](uint32_t object, uint32_t property, uint32_t value) {
        if (object == place(9))
            properties[property] = value;
    },
    [](uint32_t object, uint32_t visible) { canon_memory()[object + 8] = visible; },
};
}

namespace {

class SelectLine : public ::testing::Test {
protected:
    void SetUp() override
    {
        video_settings_state = {};
        scopes_marks_state = {};
        scopes_state = {};
        properties.clear();
        canon_memory().clear();
        for (uint32_t n = 0; n < 8; ++n) // Canon's own objects
            canon_memory()[place(n) + 4] = 0x5000;
        canon_memory()[CANON_DRAW_FRAME_LAST] = place(7);
        canon_memory()[CANON_DRAW_FRAME_SHOWN] = 1;
        canon_memory()[CANON_LIVE_VIEW_PATH] = kRecord;
        picture({1024, 682, 1024, 576, 0, 53});
    }
    void picture(const std::vector<uint32_t> &p) // display, picture on it, corner
    {
        const uint32_t at[] = {kRow, kRow + 4, kRow + 0x18, kRow + 0x1C, kRow + 0x28, kRow + 0x2C};
        for (uint32_t i = 0; i < 6; ++i)
            canon_memory()[at[i]] = p[i];
        canon_memory()[CANON_DRAW_FRAME_CANVAS] = p[0];
        canon_memory()[CANON_DRAW_FRAME_CANVAS + 4] = p[1];
    }
    void show(uint32_t type, uint32_t lines = 1080, uint32_t finder = 0)
    {
        video_setting_choose(VIDEO_SET_WAVEFORM_TYPE, type);
        video_settings_use();
        const uint32_t scope = type >= VIDEO_TYPE_RGB ? SCOPES_PARADE : SCOPES_WAVEFORM;
        ASSERT_TRUE(scopes_plan_make(scope, lines == 2160 ? 4096 : 2048, lines, &scopes_state.plan));
        scopes_look(&scopes_state.plan, scope, finder);
        scopes_state.shown = 1;
        for (int tick = 0; tick < 3; ++tick)
            scopes_marks_step();
    }
    bool line_seen() { return canon_memory()[place(9) + 8]; }
    bool square_seen() { return canon_memory()[place(8) + 8]; }
};

TEST_F(SelectLine, is_a_waveform_of_the_middle_until_a_line_is_chosen)
{
    EXPECT_EQ(video_line(), VIDEO_LINE_MIDDLE);
    show(VIDEO_TYPE_ONE_LINE);
    EXPECT_EQ(video_choice_state.choice & VIDEO_SCOPE, static_cast<uint32_t>(SCOPES_WAVEFORM));
    EXPECT_EQ(scopes_state.plan.area[6], SCOPES_ONE_LINE);
    EXPECT_EQ(scopes_state.plan.line, 540u);
}

TEST_F(SelectLine, gives_the_unit_the_line_in_the_height_that_it_gets)
{
    for (const uint32_t lines : {1080u, 2160u})
        for (const uint32_t line : {0u, 100u, 777u, 1079u}) {
            video_line_choose(video_line_part(line, 1080));
            show(VIDEO_TYPE_ONE_LINE, lines);
            EXPECT_EQ(scopes_state.plan.line, lines == 1080 ? line : 2 * line);
        }
}

TEST_F(SelectLine, is_the_only_type_that_counts_one_line)
{
    for (const uint32_t type : {VIDEO_TYPE_LINE, VIDEO_TYPE_SPOT, VIDEO_TYPE_RGB, VIDEO_TYPE_YPBPR}) {
        show(VIDEO_TYPE_ONE_LINE);
        show(type);
        EXPECT_NE(scopes_state.plan.area[6], SCOPES_ONE_LINE) << type;
        EXPECT_EQ(scopes_state.plan.line, 0u);
        EXPECT_FALSE(line_seen());
        EXPECT_EQ(square_seen(), type == VIDEO_TYPE_SPOT);
    }
}

TEST_F(SelectLine, is_marked_over_the_live_picture)
{
    show(VIDEO_TYPE_ONE_LINE);
    EXPECT_TRUE(line_seen() && !square_seen());
    EXPECT_EQ(properties, (std::map<uint32_t, uint32_t>{{56, 0}, {57, 53 + 288}, {58, 1023}, {59, 53 + 288}, {60, 38}, {61, 3}}));
    video_line_choose(VIDEO_LINE_PARTS - 1);
    show(VIDEO_TYPE_ONE_LINE);
    EXPECT_EQ(properties[57], 53u + 575); // the last line of the picture, and not below it
    picture({1600, 1200, 1408, 792, 96, 204});
    show(VIDEO_TYPE_ONE_LINE, 1080, 1);
    EXPECT_EQ(properties, (std::map<uint32_t, uint32_t>{{56, 96}, {57, 204 + 791}, {58, 96 + 1407}, {59, 204 + 791}, {60, 38}, {61, 4}}));
    scopes_state.shown = 0;
    scopes_marks_step();
    EXPECT_FALSE(line_seen());
}

TEST_F(SelectLine, begins_the_diagram_anew_when_the_line_changes)
{
    show(VIDEO_TYPE_ONE_LINE);
    const uint32_t changes = video_settings_state.changes, count = video_settings_state.count;
    video_line_choose(VIDEO_LINE_MIDDLE); // the same one
    video_settings_use();
    EXPECT_EQ(video_settings_state.changes, changes);
    EXPECT_EQ(video_settings_state.count, count);
    video_line_choose(5);
    EXPECT_EQ(video_settings_state.count, count + 1); // so that it is written to the card
    video_settings_use();
    EXPECT_NE(video_settings_state.changes, changes);
}

TEST_F(SelectLine, is_kept_in_the_file)
{
    uint32_t words[VIDEO_SETTINGS_WORDS] = {};
    video_line_choose(0); // the first line is a choice too
    video_settings_to_file(words);
    video_settings_state = {};
    video_settings_from_file(words);
    EXPECT_EQ(video_line(), 0u);
}

TEST_F(SelectLine, of_an_older_or_damaged_file_is_one_of_the_picture)
{
    const struct { uint32_t word, want; } files[] = {{0, VIDEO_LINE_MIDDLE}, {77, VIDEO_LINE_MIDDLE}, {0x10000, 0}, {0x1FFFF, 65535}, {0xFFFF0005, 5}};
    for (const auto &file : files) {
        uint32_t words[VIDEO_SETTINGS_WORDS] = {VIDEO_SETTINGS};
        words[VIDEO_WORD_LINE] = file.word;
        video_settings_from_file(words);
        EXPECT_EQ(video_line(), file.want) << std::hex << file.word;
    }
}

TEST_F(SelectLine, chosen_before_the_file_was_read_stays)
{
    video_line_choose(500);
    uint32_t words[VIDEO_SETTINGS_WORDS] = {VIDEO_SETTINGS};
    words[VIDEO_WORD_LINE] = 0x10009;
    video_settings_from_file(words);
    EXPECT_EQ(video_line(), 500u);
}

} // namespace
