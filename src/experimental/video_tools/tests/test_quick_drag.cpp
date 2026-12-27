/* SPDX-License-Identifier: GPL-2.0-or-later */

/* The diagram follows a finger (quick_drag.c), with the real plan, size and settings of the diagram. The finger is written as quick_touch.c leaves it.
 * Real: quick_drag.c, scopes_look.c, scopes_plan.c, video_settings.c, video_line.c. Mock: the row, which gets the new place.
 * Limits: 8 and 9 steps in each direction, 5 ticks between two places, the corners of the picture, both diagrams in both sizes. */
#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <cmath>

extern "C" {
#include "quick_row.h"
#include "scopes.h"
#include "video_menu.h"
#include "video_settings.h"
}
struct scopes_state scopes_state;
struct video_choice_state video_choice_state;
struct quick_touch_state quick_touch_state;

using ::testing::_;
using ::testing::NiceMock;

namespace {

constexpr uint32_t WAVEFORM = 0u, VECTOR = 1u, PAUSE = 5u;
/* From a step of a finger to a point of the rear screen, and back */
constexpr double ACROSS = 1024.0 / 720.0, DOWNWARDS = 682.0 / 480.0;

class Row {
public:
    MOCK_METHOD(void, put, (uint32_t vector, uint32_t place));
    Row()
    {
        now = this;
        ON_CALL(*this, put).WillByDefault([](uint32_t vector, uint32_t place) { video_place_choose(vector, place); });
    }
    static inline Row *now = nullptr;
};

struct Rect {
    uint32_t x, y, w, h;
    bool operator==(const Rect &b) const { return x == b.x && y == b.y && w == b.w && h == b.h; }
};
void PrintTo(const Rect &r, std::ostream *out) { *out << r.x << "," << r.y << " " << r.w << "x" << r.h; }

class QuickDrag : public ::testing::Test {
protected:
    void SetUp() override
    {
        scopes_state = {};
        video_choice_state = {};
        video_settings_state = {};
        quick_touch_state = {};
        quick_drag_state = {};
        choose(VIDEO_SET_SCOPE_REAR, VIDEO_ON);
    }
    static void choose(uint32_t setting, uint32_t value)
    {
        video_setting_choose(setting, value);
        make();
    }
    /* As scopes.c does it: the diagram that is chosen for this display */
    static void make(uint32_t display = 0u)
    {
        video_settings_use();
        const uint32_t vector = video_setting_used(VIDEO_SET_SCOPE_KIND);
        scopes_state.scope = vector ? SCOPES_VECTORSCOPE : SCOPES_WAVEFORM;
        scopes_state.shown = video_setting_used(VIDEO_SET_SCOPE_REAR + display) == VIDEO_ON && scopes_plan_make(scopes_state.scope, 2048u, 1080u, &scopes_state.plan);
        if (scopes_state.shown)
            scopes_look(&scopes_state.plan, scopes_state.scope, display);
    }
    static Rect diagram()
    {
        uint32_t size[2];
        scopes_look_size(&scopes_state.plan, size);
        return {scopes_state.plan.layer[8], scopes_state.plan.layer[9], size[0], size[1]};
    }
    /* A finger as the hook sees it: where it began, and where it is */
    void down(int32_t x, int32_t y, uint32_t area = QUICK_AT_DIAGRAM)
    {
        began_x = x;
        began_y = y;
        number = number % 1023u + 1u;
        const uint32_t contact = number << 19 | static_cast<uint32_t>(y) << 10 | static_cast<uint32_t>(x);
        quick_touch_state.point = QUICK_FINGER_DOWN | contact;
        quick_touch_state.contact = contact | (area + 1u) << 29;
    }
    void go(int32_t dx, int32_t dy, bool up = false) const
    {
        quick_touch_state.point = (up ? 0u : QUICK_FINGER_DOWN) | number << 19 | static_cast<uint32_t>(began_y + dy) << 10 | static_cast<uint32_t>(began_x + dx);
    }
    static void tick(uint32_t count = 1u, uint32_t free = 1u)
    {
        while (count--) {
            make();
            quick_drag_step(free);
        }
        make();
    }
    /* Where a diagram that was at "from" has to be when the finger has gone so far */
    static uint32_t place_after(const Rect &from, int32_t dx, int32_t dy)
    {
        return scopes_look_free(&scopes_state.plan, static_cast<int32_t>(from.x + from.w / 2u) + static_cast<int32_t>(std::floor(dx * ACROSS + 0.5)),
                                static_cast<int32_t>(from.y + from.h / 2u) + static_cast<int32_t>(std::floor(dy * DOWNWARDS + 0.5)));
    }
    NiceMock<Row> row;
    uint32_t number = 0u;
    int32_t began_x = 0, began_y = 0;
};

/* ---- the field of the diagram ---- */
TEST_F(QuickDrag, TheFieldCoversTheDiagramAndHardlyMore)
{
    for (const uint32_t kind : {WAVEFORM, VECTOR})
        for (uint32_t side = 0u; side < 2u; ++side) {
            choose(VIDEO_SET_SCOPE_KIND, kind);
            choose(kind ? VIDEO_SET_VECTOR_SIDE : VIDEO_SET_WAVEFORM_SIDE, side);
            const Rect d = diagram();
            const uint32_t box = quick_drag_box();
            const double left = 4.0 * (box & 255u) * ACROSS, top = 4.0 * (box >> 8 & 255u) * DOWNWARDS;
            const double right = left + 4.0 * (box >> 16 & 255u) * ACROSS, bottom = top + 4.0 * (box >> 24) * DOWNWARDS;
            const double step = 4.0 * ACROSS; /* the field is counted in steps of this size */
            EXPECT_TRUE(left <= d.x && left > d.x - step) << left << " " << d.x;
            EXPECT_TRUE(right >= d.x + d.w && right < d.x + d.w + step) << right << " " << d.x + d.w;
            EXPECT_TRUE(top <= d.y && top > d.y - step) << top << " " << d.y;
            EXPECT_TRUE(bottom >= d.y + d.h && bottom < d.y + d.h + step) << bottom << " " << d.y + d.h;
        }
}

TEST_F(QuickDrag, ADiagramWithOnePlaceOrNoneOnTheRearScreenHasNoField)
{
    EXPECT_NE(quick_drag_box(), 0u);
    choose(VIDEO_SET_WAVEFORM_SIZE, VIDEO_FULLSCREEN);
    EXPECT_EQ(quick_drag_box(), 0u);
    choose(VIDEO_SET_SCOPE_KIND, VIDEO_KIND_VECTOR);
    EXPECT_NE(quick_drag_box(), 0u) << "the size of the waveform is not that of the vectorscope";
    choose(VIDEO_SET_VECTOR_SIZE, VIDEO_FULLSCREEN);
    EXPECT_EQ(quick_drag_box(), 0u);
    choose(VIDEO_SET_VECTOR_SIZE, VIDEO_NORMAL);
    choose(VIDEO_SET_SCOPE_REAR, VIDEO_OFF);
    EXPECT_EQ(quick_drag_box(), 0u);
    choose(VIDEO_SET_SCOPE_FINDER, VIDEO_ON);
    make(1u); /* the eye is at the viewfinder */
    ASSERT_NE(scopes_state.shown, 0u);
    EXPECT_EQ(quick_drag_box(), 0u);
}

/* ---- the way ---- */
TEST_F(QuickDrag, TheWayOfTheFingerIsTheWayOfTheDiagram)
{
    for (const uint32_t kind : {WAVEFORM, VECTOR})
        for (const auto &way : {std::pair<int32_t, int32_t>{-100, -60}, {-200, 30}, {-9, 0}, {0, -9}, {-33, 71}}) {
            SetUp();
            choose(VIDEO_SET_SCOPE_KIND, kind);
            const Rect from = diagram();
            down(500, 200);
            tick();
            go(way.first, way.second);
            EXPECT_CALL(row, put(kind, place_after(from, way.first, way.second)));
            tick();
            EXPECT_EQ(diagram().w, from.w);
            EXPECT_NEAR(diagram().x, from.x + way.first * ACROSS, 8.5); /* it goes in steps of 16 points */
            EXPECT_NEAR(diagram().y, from.y + way.second * DOWNWARDS, 2.5);
            ::testing::Mock::VerifyAndClearExpectations(&row);
        }
}

TEST_F(QuickDrag, ItStaysInsideThePicture)
{
    for (const uint32_t kind : {WAVEFORM, VECTOR})
        for (const uint32_t size : {0u, 1u}) {
            SetUp();
            choose(VIDEO_SET_SCOPE_KIND, kind);
            choose(kind ? VIDEO_SET_VECTOR_SIZE : VIDEO_SET_WAVEFORM_SIZE, size);
            for (const auto &corner : {std::pair<int32_t, int32_t>{0, 0}, {719, 0}, {719, 479}, {0, 479}}) {
                const Rect from = diagram();
                down(static_cast<int32_t>((from.x + from.w / 2u) / ACROSS), static_cast<int32_t>((from.y + from.h / 2u) / DOWNWARDS));
                tick();
                go(corner.first - began_x, corner.second - began_y, true);
                tick();
                const Rect d = diagram();
                EXPECT_TRUE(d.x >= 4u && d.x + d.w <= 1012u && d.y >= 53u && d.y + d.h <= 629u) << ::testing::PrintToString(d);
                EXPECT_EQ(d.x < 24u, corner.first == 0) << ::testing::PrintToString(d);
                EXPECT_EQ(d.y < 60u, corner.second == 0) << ::testing::PrintToString(d);
                const uint32_t box = quick_drag_box(), right = (box & 255u) + (box >> 16 & 255u), bottom = (box >> 8 & 255u) + (box >> 24);
                EXPECT_LE(4u * right, 720u) << "the field ends on the screen too";
                EXPECT_LE(4u * bottom, 480u);
            }
        }
}

TEST_F(QuickDrag, SoLittleIsNoWay)
{
    EXPECT_CALL(row, put(_, _)).Times(0);
    down(500, 200);
    for (const auto &way : {std::pair<int32_t, int32_t>{0, 0}, {8, -8}, {-8, 8}}) {
        go(way.first, way.second);
        tick(10u);
    }
    go(8, 8, true);
    tick(3u);
}

/* 8 steps are still a finger that taps, the ninth is a way, to each side and up and down for itself */
TEST_F(QuickDrag, TheFirstStepThatIsAWay)
{
    for (int32_t dx = -10; dx <= 10; ++dx)
        for (int32_t dy = -10; dy <= 10; ++dy) {
            quick_drag_state = {};
            down(500, 200);
            tick();
            EXPECT_EQ(quick_drag_moved(quick_touch_state.contact), 0u);
            go(dx, dy);
            quick_drag_step(1u);
            EXPECT_EQ(quick_drag_moved(quick_touch_state.contact), std::max(std::abs(dx), std::abs(dy)) > 8 ? 1u : 0u) << dx << " " << dy;
            EXPECT_EQ(quick_drag_moved(quick_touch_state.contact + 1u), 1u) << "another contact, which the worker has not seen yet";
        }
}

/* The number of a contact goes from 1023 to 1, and the next contact on the same point begins anew all the same */
TEST_F(QuickDrag, TheNumberOfTheContactGoesAround)
{
    number = 1022u;
    down(500, 200);
    ASSERT_EQ(QUICK_CONTACT_NUMBER(quick_touch_state.contact), 1023u);
    tick();
    go(-100, 0);
    tick();
    const Rect there = diagram();
    down(500, 200);
    ASSERT_EQ(QUICK_CONTACT_NUMBER(quick_touch_state.contact), 1u);
    tick();
    EXPECT_EQ(quick_drag_moved(quick_touch_state.contact), 0u);
    EXPECT_EQ(diagram(), there);
    go(-50, 0);
    tick();
    EXPECT_NEAR(diagram().x, there.x - 50 * ACROSS, 16.5);
}

TEST_F(QuickDrag, TheNinthStepIsAWayInEachDirection)
{
    for (const auto &way : {std::pair<int32_t, int32_t>{9, 0}, {-9, 0}, {0, 9}, {0, -9}}) {
        SetUp();
        const Rect from = diagram();
        down(500, 200);
        go(way.first * 8 / 9, way.second * 8 / 9);
        EXPECT_CALL(row, put(_, _)).Times(0);
        tick(10u);
        ::testing::Mock::VerifyAndClearExpectations(&row);
        go(way.first, way.second);
        EXPECT_CALL(row, put(WAVEFORM, place_after(from, way.first, way.second)));
        tick();
        ::testing::Mock::VerifyAndClearExpectations(&row);
    }
}

TEST_F(QuickDrag, OnceItMovesItAlsoComesBack)
{
    const Rect from = diagram();
    down(500, 200);
    tick();
    go(-60, 0);
    tick(PAUSE);
    EXPECT_FALSE(diagram() == from);
    go(0, 0, true);
    tick();
    EXPECT_EQ(diagram().x / 16u, from.x / 16u);
    EXPECT_NEAR(diagram().y, from.y, 2.5);
}

TEST_F(QuickDrag, TenPlacesInASecondAndTheLastOneCountsAtOnce)
{
    std::vector<uint32_t> ticks;
    uint32_t now = 0u;
    ON_CALL(row, put).WillByDefault([&](uint32_t, uint32_t) { ticks.push_back(now); });
    down(500, 200);
    tick();
    for (now = 1u; now <= 21u; ++now) {
        go(-20 - static_cast<int32_t>(now), 0);
        tick();
    }
    EXPECT_EQ(ticks, (std::vector<uint32_t>{1u, 6u, 11u, 16u, 21u}));
    const Rect from = diagram();
    EXPECT_CALL(row, put(WAVEFORM, place_after(from, -200, 40)));
    go(-200, 40, true);
    tick();
    go(-300, 40); /* a point that comes after the end */
    tick(10u);
}

/* ---- what ends it ---- */
TEST_F(QuickDrag, LockedNothingMoves)
{
    EXPECT_CALL(row, put(_, _)).Times(0);
    down(500, 200);
    tick(1u, 0u);
    go(-100, 0);
    tick(10u, 0u);
    tick(10u, 1u); /* free now, but this finger came down before */
}

TEST_F(QuickDrag, LockedMeanwhileItStaysWhereItIs)
{
    down(500, 200);
    tick();
    go(-100, 0);
    tick(PAUSE);
    const Rect there = diagram();
    go(-200, 0);
    tick(1u, 0u);
    tick(10u);
    EXPECT_EQ(diagram(), there);
}

TEST_F(QuickDrag, OnlyAFingerThatCameDownOnTheDiagramMovesIt)
{
    EXPECT_CALL(row, put(_, _)).Times(0);
    for (const uint32_t area : {QUICK_AT_SYMBOL, QUICK_AT_ROW, QUICK_AT_UPPER}) {
        down(500, 200, area);
        tick();
        go(-100, 0);
        tick(10u);
    }
    choose(VIDEO_SET_SCOPE_REAR, VIDEO_OFF);
    down(500, 200);
    tick();
    go(-100, 0);
    tick(10u);
}

TEST_F(QuickDrag, ADiagramThatGoesOrChangesUnderTheFingerIsLetGo)
{
    const std::pair<uint32_t, uint32_t> changes[] = {{VIDEO_SET_SCOPE_REAR, VIDEO_OFF}, {VIDEO_SET_SCOPE_KIND, VIDEO_KIND_VECTOR}, {VIDEO_SET_WAVEFORM_SIZE, VIDEO_FULLSCREEN}};
    for (const auto &change : changes) {
        SetUp();
        down(500, 200);
        tick();
        go(-50, 0);
        tick(PAUSE);
        const Rect there = diagram();
        const uint32_t before = video_setting_chosen(change.first);
        EXPECT_CALL(row, put(_, _)).Times(0);
        choose(change.first, change.second);
        go(-200, 0);
        tick(2u);
        choose(change.first, before); /* back again: the finger has nothing in its hand any more */
        tick(10u);
        EXPECT_EQ(diagram(), there) << change.first;
        ::testing::Mock::VerifyAndClearExpectations(&row);
    }
}

TEST_F(QuickDrag, APointOfTheNextContactIsNotUsedForThisOne)
{
    down(500, 200);
    tick();
    EXPECT_CALL(row, put(_, _)).Times(0);
    quick_touch_state.point = QUICK_FINGER_DOWN | (number + 1u) << 19 | 100u << 10 | 100u; /* the hook has written it, and the number of the contact not yet */
    tick();
    ::testing::Mock::VerifyAndClearExpectations(&row);
    const Rect from = diagram();
    down(100, 100);
    tick();
    go(20, 0);
    EXPECT_CALL(row, put(WAVEFORM, place_after(from, 20, 0)));
    tick();
}

} // namespace

extern "C" void quick_row_put(uint32_t vector, uint32_t place) { Row::now->put(vector, place); }
