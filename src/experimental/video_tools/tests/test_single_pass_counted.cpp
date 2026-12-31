// SPDX-License-Identifier: GPL-2.0-or-later
//
// 8K and fast 4K in an image that also has the diagrams of the processor (counted.h). Maps and layer belong to one of the two at a time: while the processor
// has them, the small live pictures only give back what a count still holds. The processor needs no unit of the camera, so a reader that never answers
// does not take its rows from the user.
// Real: all files of a count, single_pass_diagram.c, single_pass_map.c, single_pass_marks.c, scopes.c, scopes_plan.c, scopes_look.c, scopes_trace.c, the
// drivers of the unit, video_settings.c, video_rows.c, video_line.c, video_marker_numbers.c.
// Mocks: the door to the camera with the invented unit (support/single_pass_screen.h), and counted.c.
// Limits: a reader that never answers: the rows for the diagrams of the processor can still be chosen.
#include "support/single_pass_screen.h"
#include <cstring>
extern "C" {
#include "counted.h"
#include "video_page.h"
struct counted_state counted_state;
}

namespace {
using namespace screen;
constexpr U Start = 20, OneSecond = 50, Pause = SINGLE_PASS_PAUSE + 30;
#ifdef R5_PLAYBACK
const char *const Held = nullptr;                                   // these rows also switch the diagram over a photo, which needs no unit
#else
const char *const Held = "Switch the camera off and on to use this function.";
#endif

class BesideTheProcessor : public ::testing::Test {
protected:
    Screen screen;
    invented::Camera &camera = screen.camera;
    BesideTheProcessor() { counted_state = {}; }
    // As counted.c does it: the maps are its own now, with the window of the waveform
    void processor_takes()
    {
        screen.choose(VIDEO_SET_SCOPE_KIND, VIDEO_KIND_HISTOGRAM);
        screen.tick();
        EXPECT_FALSE(screen.visible) << "the old diagram is gone";
        counted_state.kind = COUNTED_HISTOGRAM;
        scopes_state.scope = SCOPES_WAVEFORM;
        screen.tick();
    }
};

TEST_F(BesideTheProcessor, ItsDiagramStaysOnTheScreen)
{
    ASSERT_NE(screen.ticks_to_map(Start), 0u);
    const scopes_plan plan = scopes_state.plan;
    processor_takes();
    scopes_state.plan.layer[SCOPES_LAYER_HIGH + 1] ^= 0x100;            // a window of its own
    const scopes_plan its = scopes_state.plan;
    screen.visible = true;                                          // its first map
    const size_t maps = screen.shown.size();
    for (U i = 0; i < 2 * OneSecond; i++) {
        screen.tick();
        ASSERT_TRUE(screen.visible) << i;
        ASSERT_EQ(scopes_state.scope, U(SCOPES_WAVEFORM)) << i;
        ASSERT_EQ(std::memcmp(&scopes_state.plan, &its, sizeof its), 0) << i;
    }
    EXPECT_EQ(screen.shown.size(), maps) << "no map of ours";
    camera.rest_check();
    const U touches = camera.touches;
    screen.tick(OneSecond);
    EXPECT_EQ(camera.touches, touches) << "nothing is counted meanwhile";

    screen.choose(VIDEO_SET_SCOPE_KIND, 0);
    counted_state.kind = COUNTED_NONE;
    EXPECT_NE(screen.ticks_to_map(Pause), 0u);
    EXPECT_EQ(scopes_state.plan.layer[SCOPES_LAYER_HIGH + 1], plan.layer[SCOPES_LAYER_HIGH + 1]) << "the plan of the waveform again";
    EXPECT_EQ(screen.faults(), "");
}

TEST_F(BesideTheProcessor, ItsRowsStayFreeWhenAReaderNeverAnswers)
{
    ASSERT_NE(screen.ticks_to_map(Start), 0u);
    camera.reader_end = camera.reader_answer = Never;
    screen.tick(4 * OneSecond);
    ASSERT_EQ(scopes_state.trouble, U(SCOPES_HELD));
    EXPECT_STREQ(video_row_grey(VIDEO_SET_SCOPE_REAR), Held);
    EXPECT_EQ(video_row_grey(VIDEO_SET_SCOPE_KIND), nullptr) << "here the user goes over to the histogram";
    processor_takes();
    screen.tick(OneSecond);
    for (U setting : {VIDEO_SET_SCOPE_REAR, VIDEO_SET_SCOPE_FINDER, VIDEO_SET_SCOPE_KIND, VIDEO_SET_SCOPE_OPACITY})
        EXPECT_EQ(video_row_grey(setting), nullptr) << setting;
    screen.choose(VIDEO_SET_SCOPE_KIND, 0);
    counted_state.kind = COUNTED_NONE;
    screen.tick(OneSecond);
    EXPECT_STREQ(video_row_grey(VIDEO_SET_SCOPE_REAR), Held) << "true for the waveform still";
}
} // namespace
