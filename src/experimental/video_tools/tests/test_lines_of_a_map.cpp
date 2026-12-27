// SPDX-License-Identifier: GPL-2.0-or-later
// Which lines a finished diagram gets, by the rows of the menu (scopes.c with the pages): the scale and its kind, and the levels of Canon's zebra.
// Canon's side is the unit of support/canon_unit.h; what draws is replaced by notes of what was asked for.
// Real: scopes.c, waveform_driver.c, scopes_look.c, video_settings.c, video_marker_numbers.c, video_line.c.
// Mocks: the unit of support/canon_unit.h and what draws.
// Limits: the four choices of the two rows for the waveform, and one for the vectorscope.
#define CANON_UNIT_WITH_SCOPES 1
#include "support/canon_unit.h"

extern "C" {
#include "scopes_trace.h"
#include "video_menu.h"
#include "video_settings.h"
}

namespace {

uint32_t signal_of_picture, zebra_levels[2];
uint32_t looks, changes_to; // at the kind of the picture, for the map at work; what a second look would find
std::vector<std::string> asked; // for the map at work

} // namespace

extern "C" {
struct video_choice_state video_choice_state;
uint32_t scopes_view(void) { return SCOPES_MAY_OPEN | SCOPES_VISIBLE; }
uint32_t scopes_signal(void) { return looks++ ? changes_to : signal_of_picture; }
void scopes_zebra(uint32_t percent[2])
{
    percent[0] = zebra_levels[0];
    percent[1] = zebra_levels[1];
}
uint32_t scopes_plan_make(uint32_t, uint32_t, uint32_t, struct scopes_plan *) { return 1; }
uint32_t video_choice(void) { return video_choice_state.choice; }
void scopes_trace_run(volatile uint32_t *, const volatile uint32_t *, uint32_t, uint32_t, uint32_t)
{
    asked.clear();
    looks = 0;
}
void scopes_lines_draw(const struct scopes_plan *, uint32_t, uint32_t signal, volatile uint32_t *) { asked.push_back("scale " + std::to_string(signal)); }
void scopes_lines_zebra(const struct scopes_plan *, uint32_t signal, const uint32_t percent[2], uint32_t scale, volatile uint32_t *)
{
    asked.push_back((scale ? "scale and zebra " : "zebra ") + std::to_string(signal) + ": " + std::to_string(percent[0]) + " " + std::to_string(percent[1]));
}
void waveform_layer_hide(void) {}
uint32_t waveform_layer_show(uint32_t)
{
    asked.push_back("shown");
    return 0;
}
}

namespace {

using Asked = std::vector<std::string>;

class LinesOfAMap : public ::testing::Test {
protected:
    void SetUp() override
    {
        canon_unit().live_view();
        scopes_state = {};
        scopes_opening = {};
        scopes_opening.asked = scopes_opening.given = scopes_state.opening = 7;
        scopes_opening.parameters = CanonUnit::PARAMETERS;
        scopes_state.state = SCOPES_LEAVING; // the next step tells Canon whom to call at the end of each map
        scopes_state.left = 1;
        video_settings_state = {};
        signal_of_picture = changes_to = SCOPES_SIGNAL_NORMAL;
        zebra_levels[0] = 70;
        zebra_levels[1] = 0;
    }
    /* What a map gets with these settings: long enough for the old diagram to end and the new one to begin */
    static Asked with(std::initializer_list<std::pair<uint32_t, uint32_t>> settings)
    {
        for (const auto &[setting, value] : settings)
            video_setting_choose(setting, value);
        video_settings_use();
        for (int i = 0; i < 40; ++i) {
            uint32_t &place = canon_memory()[CANON_LIVE_UNITS];
            place = (place + 1) % 3;
            if (canon_unit().done)
                canon_unit().done(0);
            scopes_step();
        }
        EXPECT_EQ(scopes_state.state, SCOPES_COUNTING) << "fault " << scopes_state.why;
        return asked;
    }
};

TEST_F(LinesOfAMap, at_the_start_only_the_scale)
{
    EXPECT_EQ(with({}), (Asked{"scale 0", "shown"}));
}

TEST_F(LinesOfAMap, the_zebra_has_a_switch_of_its_own)
{
    EXPECT_EQ(with({{VIDEO_SET_WAVEFORM_LINES, VIDEO_LINES_ZEBRA}}), (Asked{"scale and zebra 0: 70 0", "shown"}));
    EXPECT_EQ(with({{VIDEO_SET_WAVEFORM_SCALE, VIDEO_OFF}}), (Asked{"zebra 0: 70 0", "shown"}));
    EXPECT_EQ(with({{VIDEO_SET_WAVEFORM_LINES, 0}}), (Asked{"shown"}));
}

TEST_F(LinesOfAMap, the_levels_are_read_for_each_map)
{
    with({{VIDEO_SET_WAVEFORM_LINES, VIDEO_LINES_ZEBRA}});
    zebra_levels[1] = 100;
    EXPECT_EQ(with({}), (Asked{"scale and zebra 0: 70 100", "shown"}));
}

TEST_F(LinesOfAMap, the_vectorscope_has_no_zebra)
{
    EXPECT_EQ(with({{VIDEO_SET_WAVEFORM_LINES, VIDEO_LINES_ZEBRA}, {VIDEO_SET_SCOPE_KIND, VIDEO_KIND_VECTOR}}), (Asked{"scale 0", "shown"}));
}

TEST_F(LinesOfAMap, both_are_for_the_same_kind_of_picture)
{
    signal_of_picture = SCOPES_SIGNAL_PQ;
    changes_to = SCOPES_SIGNAL_LOG; // Canon changes the curve right behind the first look
    EXPECT_EQ(with({{VIDEO_SET_WAVEFORM_LINES, VIDEO_LINES_ZEBRA}, {VIDEO_SET_WAVEFORM_HDR_SCALE, VIDEO_SCALE_NITS}}),
              (Asked{"scale and zebra 3: 70 0", "shown"}));
}
} // namespace
