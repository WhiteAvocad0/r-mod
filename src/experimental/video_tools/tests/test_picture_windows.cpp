/* SPDX-License-Identifier: GPL-2.0-or-later */
/* A picture in a part of the memory that can sleep: from Canon's words to Canon's copy unit all files are the real ones. A copy from such a part would
 * stop the camera, so none may begin, however long the picture lies there. When it lies in a good part again, the diagram comes by itself.
 * Real: counted.c, counted_measure.c, counted_histogram.c, counted_cie.c, counted_unit.c, live_picture.c, playback_picture.c, picture_lines_driver.c,
 * scopes_plan.c, scopes_look.c, video_line.c, video_settings.c, video_marker_numbers.c.
 * Mocks: Canon's copy unit, the view, the layer and what draws; memory in support/counted_outside.h.
 * Limits: parts 3, 4 and 5 of the memory, and a picture that goes to another part between two lines or below a finished diagram; the words of the picture
 * wrong at each second look. */
#include "support/counted_outside.h"

#include <set>

extern "C" {
#include "counted_picture.h"
#include "video_menu.h"
}

namespace {

constexpr uint32_t COUNT = 0x30000u, VIEW = 0x40000u, OBJECT = 0x50000u, MANAGER = 0x60000u, RECORD = OBJECT + 0x1C8u, LOW = 0x02000000u;
constexpr uint32_t CHANNEL_1 = CANON_MEMORY_COPY_CHANNELS + 0x20u + 0x10u;
constexpr uint32_t GOOD = 3u;

struct {
    uint32_t copies, unsafe, shown, move_at, move_to; /* after so many copies the picture goes to that part */
    bool playback;
    std::multiset<uint32_t> places; /* from where */
} camera;

uint32_t &memory(uint32_t address) { return canon_memory()[address]; }
void part(uint32_t high)
{
    memory(VIEW + 0x44u) = high;                                /* the live picture */
    memory(RECORD + 4u * 3u) = memory(MANAGER + 0x6Cu) = high; /* the image in playback */
}

} // namespace

extern "C" {
struct scopes_opening scopes_opening;
struct video_choice_state video_choice_state;
extern const struct counted_api counted_api = {[](uint32_t, uint32_t, uint32_t) {}};
extern const struct picture_lines_api picture_lines_api = {
    [](uint32_t, uint32_t, uint32_t low, uint32_t high, uint32_t bytes, uint32_t, uint32_t) -> int32_t {
        camera.unsafe += high < 1u || high > 3u;
        camera.places.insert(low);
        auto *const line = reinterpret_cast<uint8_t *>(picture_lines_state.line);
        const uint64_t gray = 512u | uint64_t(500u) << 10 | uint64_t(512u) << 20 | uint64_t(500u) << 30;
        for (uint32_t i = 0u; i < bytes; ++i)
            line[i] = uint8_t(gray >> 8u * (i % 5u));
        if (++camera.copies == camera.move_at)
            part(camera.move_to);
        return 0;
    },
    [](uint32_t) { return 1u; },
    [](uint32_t *bus, uint32_t, uint32_t, uint32_t, uint32_t) -> int32_t {
        bus[1] = 1u;
        return 0;
    },
    [](uint32_t, uint32_t, uint32_t, uint32_t) -> int32_t { return 0; },
};
uint32_t scopes_view(void) { return camera.playback ? 0u : SCOPES_VISIBLE; }
uint32_t scopes_signal(void) { return SCOPES_SIGNAL_NORMAL; }
uint32_t scopes_pointer_ok(uint32_t pointer, uint32_t bytes) { return !(pointer & 3u) && pointer >= 0x1000u && pointer <= 0x80000000u - bytes; }
void scopes_lines_draw(const struct scopes_plan *, uint32_t, uint32_t, volatile uint32_t *) {}
void scopes_zebra(uint32_t *) {}
void scopes_lines_zebra(const struct scopes_plan *, uint32_t, const uint32_t *, uint32_t, volatile uint32_t *) {}
void scopes_trace_run(volatile uint32_t *, const volatile uint32_t *, uint32_t, uint32_t) {}
uint32_t video_choice(void) { return video_choice_state.choice; }
uint32_t waveform_layer_show(uint32_t map)
{
    ++camera.shown;
    scopes_state.last[0] = map;
    scopes_state.shown = 1u;
    return 0u;
}
void waveform_layer_hide(void) { scopes_state.shown = 0u; }
}

namespace {

/* false: the CIE diagram over the live picture; true: over an image in playback */
class PictureWindows : public ::testing::TestWithParam<bool> {
protected:
    PictureWindows()
    {
        camera = {};
        camera.playback = GetParam();
        counted_state = {};
        counted_measure_state = {};
        scopes_state = {};
        scopes_state.state = SCOPES_READY;
        scopes_state.last[0] = scopes_state.last[1] = SCOPES_MAPS;
        video_settings_state = {};
        video_setting_choose(VIDEO_SET_SCOPE_REAR, VIDEO_ON);
        video_setting_choose(VIDEO_SET_SCOPE_KIND, VIDEO_KIND_CIE);
        canon_memory().clear();
        canon_memory().before_read = [](uint32_t address) {
            if (address == CANON_MICROSECOND_TIMER)
                memory(address) -= 100u;
        };
        memory(CANON_REAR_MEMORY_RIGHT) = 0x100u;
        memory(CHANNEL_1) = 1u;
        memory(CANON_DVCTRL) = OBJECT;
        camera.playback ? image() : live();
        part(GOOD);
    }
    static void live()
    {
        memory(CANON_HISTOGRAM_COUNT) = COUNT;
        memory(COUNT + 4u) = 1024u * 576u;
        memory(CANON_LIVE_VIEW_PATH) = VIEW;
        memory(VIEW + 0x40u) = LOW;
        memory(OBJECT + 0x1C34u + 4u) = PICTURE_64_940;
    }
    static void image()
    {
        memory(CANON_GUI_MODE) = CANON_GUI_MODE_IS_PLAYBACK;
        memory(CANON_PLAYBACK_VIEW) = memory(CANON_PLAYBACK_IMAGES) = memory(CANON_PLAYBACK_IMAGE) = 1u;
        memory(CANON_DISPLAY_MEMORIES) = MANAGER;
        memory(MANAGER + 0x68u) = LOW;
        const std::array<uint32_t, 15> words = {1u, 0u, LOW, 0u, 0u, 1024u, 576u, 0u, 0u, 0u, 0u, 1024u, 576u, PICTURE_709, PICTURE_64_940};
        for (uint32_t i = 0u; i < words.size(); ++i)
            memory(RECORD + 4u * i) = words[i];
    }
    static void ticks(int count)
    {
        while (count--) {
            ++scopes_state.pictures;
            video_settings_use();
            counted_step();
        }
    }
};

TEST_P(PictureWindows, NothingIsCopiedFromAPartThatCanSleepAndTheDiagramComesLater)
{
    for (const uint32_t high : {4u, 5u}) {
        part(high);
        ticks(3000);
        EXPECT_EQ(camera.copies, 0u) << high;
        EXPECT_EQ(scopes_state.shown, 0u) << high;
        part(GOOD);
        ticks(150);
        EXPECT_GT(camera.copies, 100u) << high;
        EXPECT_EQ(scopes_state.shown, 1u) << high;
        camera.copies = 0u;
    }
    EXPECT_EQ(camera.unsafe, 0u);
}

/* The picture goes there between two of its lines, and later while the finished diagram stands */
TEST_P(PictureWindows, APictureThatGoesThereInTheMiddle)
{
    for (const uint32_t high : {4u, 5u}) {
        camera.copies = 0u;
        camera.move_at = 10u;
        camera.move_to = high;
        ticks(3000);
        EXPECT_EQ(camera.copies, 10u) << high;
        EXPECT_EQ(scopes_state.shown, 0u) << high;
        part(GOOD);
        ticks(150);
        EXPECT_EQ(scopes_state.shown, 1u) << high;
        const uint32_t copies = camera.copies;
        part(high);
        ticks(3000);
        EXPECT_EQ(camera.copies, copies) << high;
        EXPECT_EQ(scopes_state.shown, 0u) << high;
        part(GOOD);
    }
    EXPECT_EQ(camera.unsafe, 0u);
}

/* A picture with 540 lines and bars of 18 above and below. Which of Canon's three ways it goes is wrong at each second look. Then the part is guessed from
 * the number of points, as large as the right one but 18 lines higher. No line comes from there, and the diagram comes and stands */
class LivePictureWindow : public PictureWindows {
protected:
    static constexpr uint32_t WAYS = 0x20000u;
    static inline uint32_t looks;
    LivePictureWindow()
    {
        const std::array<uint32_t, 7> words = {1024u, 1024u, 576u, 1024u, 540u, 0u, 18u};
        for (uint32_t i = 0u; i < words.size(); ++i)
            memory(WAYS + 0x98u + 4u * i) = words[i];
        memory(CANON_HISTOGRAM_WAYS) = WAYS;
        memory(COUNT + 4u) = 1024u * 540u;
    }
    /* Each second line of the picture, once, when it begins in line y */
    static std::multiset<uint32_t> lines_from(uint32_t y)
    {
        std::multiset<uint32_t> all;
        for (uint32_t line = 0u; line < 540u; line += 2u)
            all.insert(LOW + 2560u * (y + line));
        return all;
    }
    static void alternate(uint32_t first)
    {
        looks = first;
        canon_memory().before_read = [](uint32_t address) {
            if (address == CANON_MICROSECOND_TIMER)
                memory(address) -= 100u;
            else if (address == CANON_HISTOGRAM_WAY)
                memory(address) = looks++ % 2u ? 7u : 0u;
        };
    }
    static void in_turn(uint32_t first)
    {
        alternate(first);
        ticks(150);
        EXPECT_EQ(scopes_state.shown, 1u);
        EXPECT_EQ(camera.places, lines_from(18u));
        const uint32_t shown = camera.shown;
        ticks(1000);
        EXPECT_EQ(camera.shown, shown);
        EXPECT_EQ(camera.copies, 270u);
    }
};
TEST_P(LivePictureWindow, TheRightDescriptionFirst) { in_turn(0u); }
TEST_P(LivePictureWindow, TheGuessedDescriptionFirst) { in_turn(1u); }

/* The way comes only when lines of the guess are counted already, and then in turn with it: the count of the guess is given up */
TEST_P(LivePictureWindow, TheWayComesLate)
{
    memory(CANON_HISTOGRAM_WAY) = 7u;
    for (int n = 0; n < 100 && !camera.copies; ++n)
        ticks(1);
    ASSERT_GT(camera.copies, 0u);
    ASSERT_LT(camera.copies, 270u);
    alternate(1u);
    ticks(4);
    EXPECT_EQ(scopes_state.shown, 0u);
    camera.places.clear();
    ticks(150);
    EXPECT_EQ(scopes_state.shown, 1u);
    EXPECT_EQ(camera.places, lines_from(18u));
}

/* The way is lost for ever in the middle of the count: after a while the guess is all there is, and the diagram comes from it. Then the way is there again,
 * and its picture is measured */
TEST_P(LivePictureWindow, TheWayIsLostAndThereAgain)
{
    for (int n = 0; n < 100 && !camera.copies; ++n)
        ticks(1);
    ASSERT_GT(camera.copies, 0u);
    ASSERT_LT(camera.copies, 270u);
    memory(CANON_HISTOGRAM_WAY) = 7u;
    camera.places.clear();
    ticks(150);
    EXPECT_EQ(scopes_state.shown, 1u);
    EXPECT_EQ(camera.places, lines_from(0u));
    memory(CANON_HISTOGRAM_WAY) = 0u;
    camera.places.clear();
    ticks(150);
    EXPECT_EQ(scopes_state.shown, 1u);
    EXPECT_EQ(camera.places, lines_from(18u));
}
INSTANTIATE_TEST_SUITE_P(Of, LivePictureWindow, ::testing::Values(false));

INSTANTIATE_TEST_SUITE_P(Of, PictureWindows, ::testing::Bool(), [](const auto &now) { return now.param ? "AnImageInPlayback" : "TheLivePicture"; });

} // namespace
