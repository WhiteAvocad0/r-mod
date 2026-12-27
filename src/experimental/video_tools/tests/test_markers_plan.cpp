/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Where the framing lines go (markers_plan.c, and markers_choices.c with the choices of the build). R5_MARKER_LINES (1 cross, 2 thirds) and R5_MARKER_FRAME
 * (width : height in thousandths) say which lines an image starts with, so this file is built once for each kind of them. One that starts without any has the
 * tests of all choices of the menu.
 * Real: both C files, they only calculate. Mocks: none.
 * Limits: the shapes of a picture where one ends and the next begins, odd and even sizes, the heights of the display at which a line gets thicker or an arm
 * longer, pictures of one point, each choice beside its ends, and the end of the list. */
#include "support/camera_pictures.h"

#include <gmock/gmock.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <functional>
#include <map>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

using Box = std::vector<int>; /* x, y, w, h */

namespace {

constexpr size_t CROSS = R5_MARKER_LINES & 1 ? 2u : 0u, THIRDS = R5_MARKER_LINES & 2 ? 4u : 0u;

std::vector<Box> plan(const markers_picture &picture)
{
    markers_box boxes[MARKERS_BOXES + 1u] = {};
    boxes[MARKERS_BOXES].x = 4711u;
    markers_settings settings;
    std::memset(&settings, 0xFF, sizeof settings);
    markers_choices(&settings);
    EXPECT_EQ(std::memcmp(&settings, &markers_start, sizeof settings), 0);
    EXPECT_EQ(markers_check(&settings), 0u);
    const uint32_t count = markers_plan(&settings, &picture, boxes);
    EXPECT_LE(count, MARKERS_BOXES);
    EXPECT_EQ(boxes[MARKERS_BOXES].x, 4711u);
    std::vector<Box> lines;
    for (uint32_t i = 0u; i < std::min(count, MARKERS_BOXES); ++i) {
        EXPECT_EQ(boxes[i].colour, MARKERS_YELLOW);
        lines.push_back({boxes[i].x, boxes[i].y, boxes[i].w, boxes[i].h});
    }
    return lines;
}

TEST(MarkersPlan, OnlyTheLinesChosenAtBuildTimeStartInYellow)
{
    const std::map<int, int> choices = {{0, MARKERS_239}, {2390, MARKERS_239}, {1850, MARKERS_185},
                                        {1000, MARKERS_1_1}, {800, MARKERS_4_5}, {562, MARKERS_9_16}};
    auto settings = markers_start;
    settings.center = settings.grid = settings.aspect = settings.ratio.choice = 0xFFFF;
    EXPECT_EQ(markers_check(&settings), 4u);
    EXPECT_EQ(settings.center, CROSS ? MARKERS_YELLOW : MARKERS_OFF);
    EXPECT_EQ(settings.grid, THIRDS ? MARKERS_YELLOW : MARKERS_OFF);
    EXPECT_EQ(settings.aspect, R5_MARKER_FRAME ? MARKERS_YELLOW : MARKERS_OFF);
    EXPECT_EQ(settings.center_type, MARKERS_CROSS_1);
    EXPECT_EQ(settings.ratio.choice, choices.at(R5_MARKER_FRAME));
    EXPECT_EQ(plan(camera_pictures[0].place).size(), CROSS + THIRDS + (R5_MARKER_FRAME ? 2u : 0u));
}

TEST(MarkersPlan, TheLinesOfAPhotoOnTheRearScreen)
{
    std::vector<Box> lines;
    if (R5_MARKER_FRAME == 2390)
        lines = {{0, 126, 1024, 2}, {0, 554, 1024, 2}};
    if (R5_MARKER_FRAME == 1850)
        lines = {{0, 64, 1024, 2}, {0, 616, 1024, 2}};
    if (R5_MARKER_FRAME == 1000)
        lines = {{170, 0, 2, 682}, {852, 0, 2, 682}};
    if (R5_MARKER_FRAME == 800)
        lines = {{239, 0, 2, 682}, {783, 0, 2, 682}};
    if (R5_MARKER_FRAME == 562)
        lines = {{320, 0, 2, 682}, {702, 0, 2, 682}};
    if (THIRDS)
        lines.insert(lines.end(), {{341, 0, 2, 682}, {681, 0, 2, 682}, {0, 227, 1024, 2}, {0, 453, 1024, 2}});
    if (CROSS)
        lines.insert(lines.end(), {{493, 340, 38, 2}, {511, 322, 2, 38}});
    EXPECT_EQ(plan(camera_pictures[0].place), lines);
}

TEST(MarkersPlan, TheCrossIsLargerInTheViewfinderAndInTheMiddleOfThePicture)
{
    if (!CROSS) {
        GTEST_SKIP() << "an image without a cross";
    }
    auto lines = plan(camera_pictures[5].place);
    ASSERT_GE(lines.size(), 2u);
    lines.erase(lines.begin(), lines.end() - 2);
    EXPECT_EQ(lines, (std::vector<Box>{{800 - 33, 66 + 533 - 2, 66, 4}, {800 - 2, 66 + 533 - 33, 4, 66}}));
}

TEST(MarkersPlan, WhatLiesBetweenTheFrameHasTheChosenRatio)
{
    if (!R5_MARKER_FRAME)
        GTEST_SKIP() << "an image without a frame";
    const double ratio = R5_MARKER_FRAME / 1000.0;
    for (const CameraPicture &picture : camera_pictures) {
        SCOPED_TRACE(picture.name);
        const auto [canvas_w, canvas_h, x, y, w, h] = picture.place;
        const double have = 1.0 * w / h;
        auto lines = plan(picture.place);
        lines.resize(lines.size() - CROSS - THIRDS);
        if (R5_MARKER_FRAME == 1000 && picture.place.w < 1.2 * picture.place.h) { /* the picture has it already */
            EXPECT_TRUE(lines.empty());
            continue;
        }
        ASSERT_EQ(lines.size(), 2u);
        const Box &a = lines[0], &b = lines[1];
        if (ratio > have) { /* above and below */
            EXPECT_EQ((Box{a[0], a[2], b[0], b[2]}), (Box{static_cast<int>(x), static_cast<int>(w), static_cast<int>(x), static_cast<int>(w)}));
            EXPECT_NEAR(1.0 * w / (b[1] - a[1]), ratio, 0.02 * ratio);
            EXPECT_NEAR(a[1] + a[3] / 2.0 - y, y + h - b[1] - b[3] / 2.0, 1.0);
        } else { /* left and right */
            EXPECT_EQ((Box{a[1], a[3], b[1], b[3]}), (Box{static_cast<int>(y), static_cast<int>(h), static_cast<int>(y), static_cast<int>(h)}));
            EXPECT_NEAR(1.0 * (b[0] - a[0]) / h, ratio, 0.02 * ratio);
            EXPECT_NEAR(a[0] + a[2] / 2.0 - x, x + w - b[0] - b[2] / 2.0, 1.0);
        }
    }
}

/* The middle of the picture is where its half is, rounded down, and the lines stand there with half of their thickness on each side */
TEST(MarkersPlan, OddAndEvenSizesHaveTheirLinesInTheSamePlace)
{
    if (!CROSS && !THIRDS)
        GTEST_SKIP() << "an image with a frame only";
    const auto middle = [](const Box &line) { return line[2] < line[3] ? line[0] + line[2] / 2 : line[1] + line[3] / 2; };
    for (uint32_t odd : {0u, 1u}) {
        const auto lines = plan({1024u, 682u, 5u, 7u, 900u + odd, 600u + odd});
        if (CROSS) {
            EXPECT_EQ(middle(lines[lines.size() - 2u]), 7 + 300);
            EXPECT_EQ(middle(lines.back()), 5 + 450);
        }
    }
    if (THIRDS) { /* a sixth on each side of the middle */
        const auto offset = [&middle](uint32_t w, uint32_t h, size_t n) {
            const auto lines = plan({1024u, 682u, 0u, 0u, w, h});
            const size_t first = lines.size() - CROSS - THIRDS + n;
            EXPECT_EQ(middle(lines[first]) + middle(lines[first + 1u]), static_cast<int>(2u * ((n ? h : w) / 2u)));
            return (middle(lines[first + 1u]) - middle(lines[first])) / 2;
        };
        EXPECT_EQ((std::vector<int>{offset(899u, 600u, 0u), offset(900u, 600u, 0u), offset(901u, 600u, 0u)}), (std::vector<int>{149, 150, 150}));
        EXPECT_EQ((std::vector<int>{offset(900u, 599u, 2u), offset(900u, 600u, 2u), offset(900u, 601u, 2u)}), (std::vector<int>{99, 100, 100}));
    }
    if (R5_MARKER_FRAME == 1000) {
        const std::pair<uint32_t, std::vector<int>> widths[] = {{899u, {149, 749}}, {900u, {150, 750}}, {901u, {150, 750}}};
        for (const auto &[w, want] : widths) {
            const auto lines = plan({1024u, 682u, 0u, 0u, w, 600u});
            EXPECT_EQ((std::vector<int>{middle(lines[0]), middle(lines[1])}), want) << w;
        }
    }
    if (R5_MARKER_FRAME == 2390) {
        const std::pair<uint32_t, std::vector<int>> heights[] = {{681u, {126, 554}}, {682u, {127, 555}}};
        for (const auto &[h, want] : heights) {
            const auto lines = plan({1024u, 682u, 0u, 0u, 1024u, h});
            EXPECT_EQ((std::vector<int>{middle(lines[0]), middle(lines[1])}), want) << h;
        }
    }
}

TEST(MarkersPlan, TheLargestPictureOfADisplayHasNoOverflow)
{
    const auto lines = plan({1600u, 1600u, 0u, 0u, 1600u, 1600u});
    EXPECT_EQ(lines.size(), (R5_MARKER_FRAME && R5_MARKER_FRAME != 1000 ? 2u : 0u) + CROSS + THIRDS);
    if (R5_MARKER_FRAME == 2390) { /* 1600 / 2.39 = 669 lines between them */
        EXPECT_NEAR(lines[0][1] + lines[0][3] / 2, 800 - 334, 1);
        EXPECT_NEAR(lines[1][1] + lines[1][3] / 2, 800 + 334, 1);
    }
}

/* A line has half of its thickness for each 540 lines of the display, rounded, and an arm of the cross is 1/36 of its height long */
TEST(MarkersPlan, TheHeightOfTheDisplayGivesThicknessAndArms)
{
    if (!CROSS)
        GTEST_SKIP() << "an image without a cross";
    const std::pair<uint32_t, int> thick[] = {{269u, 2}, {270u, 2}, {271u, 2}, {809u, 2}, {810u, 4}, {811u, 4}, {1349u, 4}, {1350u, 6}, {1351u, 6}};
    for (const auto &[high, want] : thick)
        EXPECT_EQ(plan({1600u, high, 0u, 0u, 200u, 200u}).back()[2], want) << high;
    const std::pair<uint32_t, int> arms[] = {{665u, 18}, {666u, 19}, {667u, 19}, {1187u, 33}, {1188u, 33}, {1205u, 33}, {1206u, 34}, {1207u, 34}};
    for (const auto &[high, want] : arms)
        EXPECT_EQ(plan({1600u, high, 0u, 0u, 400u, 400u}).back()[3], 2 * want) << high;
}

TEST(MarkersPlan, OnePointInACornerHasItsCrossInIt)
{
    if (!CROSS)
        GTEST_SKIP() << "an image without a cross";
    for (const auto &[x, y] : {std::pair<uint32_t, uint32_t>{0u, 0u}, {1023u, 681u}}) {
        const auto lines = plan({1024u, 682u, x, y, 1u, 1u});
        ASSERT_GE(lines.size(), CROSS);
        for (size_t i = lines.size() - CROSS; i < lines.size(); ++i)
            EXPECT_EQ(lines[i], (Box{static_cast<int>(x), static_cast<int>(y), 1, 1}));
    }
}

TEST(MarkersPlan, EachLineLiesInThePictureAlsoInAVerySmallOne)
{
    std::vector<markers_picture> pictures = {
        {1024u, 682u, 5u, 7u, 3u, 2u}, {1024u, 682u, 1023u, 681u, 1u, 1u}, {320u, 200u, 0u, 0u, 320u, 200u}, {1024u, 682u, 10u, 10u, 1u, 600u}};
    for (const CameraPicture &picture : camera_pictures)
        pictures.push_back(picture.place);
    for (const auto &[canvas_w, canvas_h, x, y, w, h] : pictures)
        for (const Box &line : plan({canvas_w, canvas_h, x, y, w, h})) {
            EXPECT_GT(line[2], 0);
            EXPECT_GT(line[3], 0);
            EXPECT_GE(line[0], static_cast<int>(x));
            EXPECT_GE(line[1], static_cast<int>(y));
            EXPECT_LE(line[0] + line[2], static_cast<int>(x + w));
            EXPECT_LE(line[1] + line[3], static_cast<int>(y + h));
        }
}

TEST(MarkersPlan, APictureWithoutSizeHasNoLines)
{
    EXPECT_TRUE(plan({1024u, 682u, 10u, 10u, 0u, 0u}).empty());
    EXPECT_TRUE(plan({1024u, 682u, 10u, 10u, 0u, 500u}).empty());
    EXPECT_TRUE(plan({1024u, 682u, 10u, 10u, 500u, 0u}).empty());
}

#if !R5_MARKER_LINES && !R5_MARKER_FRAME
/* With all tools initially off, each example switches on just the choices it needs. */
using Settings = markers_settings;
using User = markers_user;
using Picture = markers_picture;
using Change = std::function<void(Settings &)>;

struct Rect { int x, y, w, h; };
bool operator==(const Rect &a, const Rect &b) { return a.x == b.x && a.y == b.y && a.w == b.w && a.h == b.h; }
void PrintTo(const Rect &r, std::ostream *out) { *out << "(" << r.x << "," << r.y << "," << r.w << "," << r.h << ")"; }

/* Pictures, ratios that need no aspect lines and width of the reference picture. */
struct Shown { const char *name; Picture picture; int own_ratio, typed_ratio, reference; };
const std::vector<Shown> shown = {
    {"rear movie 16:9", {1024, 682, 0, 53, 1024, 576}, 1777, 1780, 1920},
    {"rear movie 17:9", {1024, 682, 0, 71, 1024, 540}, 1900, 1900, 2048},
    {"rear photo 3:2", {1024, 682, 0, 0, 1024, 682}, 1500, 1500, 1620},
    {"rear photo 16:9", {1024, 682, 0, 53, 1024, 576}, 1777, 1780, 1920},
    {"rear photo 4:3", {1024, 682, 58, 0, 908, 682}, 1333, 1330, 1440},
    {"rear photo 1:1", {1024, 682, 172, 0, 680, 682}, 1000, 1000, 1080},
    {"finder movie 16:9", {1600, 1200, 0, 83, 1600, 900}, 1777, 1780, 1920},
    {"finder movie 17:9", {1600, 1200, 0, 111, 1600, 844}, 1900, 1900, 2048},
    {"finder photo 3:2", {1600, 1200, 0, 0, 1600, 1066}, 1500, 1500, 1620},
    {"finder photo 16:9", {1600, 1200, 0, 84, 1600, 898}, 1777, 1780, 1920},
    {"finder photo 4:3", {1600, 1200, 90, 0, 1420, 1066}, 1333, 1330, 1440},
    {"finder photo 1:1", {1600, 1200, 268, 0, 1064, 1066}, 1000, 1000, 1080},
    {"small movie 16:9", {1600, 1200, 96, 204, 1408, 792}, 1777, 1780, 1920},
    {"small movie 17:9", {1600, 1200, 96, 229, 1408, 742}, 1900, 1900, 2048},
    {"small photo 3:2", {1600, 1200, 96, 130, 1408, 940}, 1500, 1500, 1620},
    {"small photo 16:9", {1600, 1200, 96, 204, 1408, 792}, 1777, 1780, 1920},
    {"small photo 4:3", {1600, 1200, 176, 130, 1248, 940}, 1333, 1330, 1440},
    {"small photo 1:1", {1600, 1200, 332, 130, 936, 940}, 1000, 1000, 1080},
};
const Picture rear = shown[0].picture, finder = shown[8].picture;      /* A and B of the worked examples */

const std::array<int, 15> list_ratios = {1333, 1444, 1555, 1777, 1375, 1660, 1750, 1850, 1900, 2350, 2390, 562, 800, 2000, 1000};

/* The list for the start settings with one change */
std::vector<markers_box> plan(const Picture &picture, const Change &change)
{
    Settings settings = markers_start;
    change(settings);
    std::vector<markers_box> boxes(MARKERS_BOXES);                      /* one more would be found by AddressSanitizer */
    const uint32_t count = markers_plan(&settings, &picture, boxes.data());
    EXPECT_LE(count, MARKERS_BOXES);
    boxes.resize(std::min(count, MARKERS_BOXES));
    for (const auto &box : boxes) {
        EXPECT_GT(box.w, 0u);
        EXPECT_GT(box.h, 0u);
        EXPECT_GE(box.x, picture.x);
        EXPECT_GE(box.y, picture.y);
        EXPECT_LE(box.x + box.w, picture.x + picture.w);
        EXPECT_LE(box.y + box.h, picture.y + picture.h);
        EXPECT_GT(box.colour, MARKERS_OFF);
        EXPECT_LT(box.colour, MARKERS_COLOURS);
        if (box.colour <= MARKERS_WHITE) {
            EXPECT_LE(std::min(box.w, box.h), 255);
        }
    }
    return boxes;
}

std::vector<Rect> places(const std::vector<markers_box> &boxes)
{
    std::vector<Rect> rects(boxes.size());
    std::transform(boxes.begin(), boxes.end(), rects.begin(), [](const markers_box &b) { return Rect{b.x, b.y, b.w, b.h}; });
    return rects;
}

/* A display on which rectangles are painted: true where at least one of them lies */
std::vector<bool> painted(const Picture &picture, const std::vector<Rect> &rects)
{
    std::vector<bool> points(static_cast<size_t>(picture.canvas_w) * picture.canvas_h);
    for (const auto &r : rects) {
        const bool inside = r.x >= 0 && r.y >= 0 && r.x + r.w <= static_cast<int>(picture.canvas_w) && r.y + r.h <= static_cast<int>(picture.canvas_h);
        EXPECT_TRUE(inside) << testing::PrintToString(r) << " is not on the display";
        for (int y = r.y; inside && y < r.y + r.h; y++)
            std::fill_n(points.begin() + static_cast<long>(y) * static_cast<long>(picture.canvas_w) + r.x, r.w, true);
    }
    return points;
}

/* A worked example: the painted result counts, not how it is cut into rectangles */
void expect_picture(const Picture &picture, const Change &change, const std::vector<Rect> &expected)
{
    const auto got = places(plan(picture, change));
    EXPECT_TRUE(painted(picture, got) == painted(picture, expected)) << "the list is " << testing::PrintToString(got);
}

void expect_example(const Change &change, const std::vector<Rect> &on_rear, const std::vector<Rect> &in_finder)
{
    { SCOPED_TRACE("rear"); expect_picture(rear, change, on_rear); }
    { SCOPED_TRACE("finder"); expect_picture(finder, change, in_finder); }
}

int thickness(const Picture &p) { return p.canvas_h == 1200 ? 4 : 2; }
int middle_x(const Picture &p) { return static_cast<int>(p.x + p.w / 2); }
int middle_y(const Picture &p) { return static_cast<int>(p.y + p.h / 2); }
int floor_of(double value) { return static_cast<int>(std::floor(value + 1e-9)); }

Change aspect(int colour, int choice, int wide = 100, int high = 100)
{
    return [=](Settings &s) {
        s.aspect = static_cast<uint16_t>(colour);
        s.ratio = {static_cast<uint16_t>(choice), static_cast<uint16_t>(wide), static_cast<uint16_t>(high)};
    };
}

Change user_marker(int number, const std::function<void(User &)> &change)
{
    return [=](Settings &s) {
        s.user[number - 1].colour = MARKERS_YELLOW;
        change(s.user[number - 1]);
    };
}

/* ---- The worked examples of the description, section 9 ---- */

TEST(MarkersExample, LinesThroughTheMiddle)
{
    expect_example([](Settings &s) { s.horizontal = MARKERS_RED; }, {{0, 340, 1024, 2}}, {{0, 531, 1600, 4}});
    expect_example([](Settings &s) { s.vertical = MARKERS_RED; }, {{511, 53, 2, 576}}, {{798, 0, 4, 1066}});
}

TEST(MarkersExample, GridDividesBothPicturesIntoThirds)
{
    expect_example([](Settings &s) { s.grid = MARKERS_WHITE; },
                   {{341, 53, 2, 576}, {681, 53, 2, 576}, {0, 244, 1024, 2}, {0, 436, 1024, 2}},
                   {{532, 0, 4, 1066}, {1064, 0, 4, 1066}, {0, 354, 1600, 4}, {0, 708, 1600, 4}});
}

TEST(MarkersExample, BothCrossesAndDotsStayInTheMiddle)
{
    const auto type = [](int t) { return [t](Settings &s) { s.center = MARKERS_GREEN; s.center_type = static_cast<uint16_t>(t); }; };
    expect_example(type(MARKERS_CROSS_1), {{511, 322, 2, 38}, {493, 340, 38, 2}}, {{798, 500, 4, 66}, {767, 531, 66, 4}});
    expect_example(type(MARKERS_CROSS_2), {{493, 340, 13, 2}, {518, 340, 13, 2}, {511, 322, 2, 13}, {511, 347, 2, 13}},
                   {{767, 531, 22, 4}, {811, 531, 22, 4}, {798, 500, 4, 22}, {798, 544, 4, 22}});
    expect_example(type(MARKERS_DOT_1), {{511, 340, 2, 2}}, {{798, 531, 4, 4}});
    expect_example(type(MARKERS_DOT_2), {{509, 338, 6, 6}}, {{796, 529, 8, 8}});
}

TEST(MarkersExample, LinesAndMasksFrameTheChosenRatio)
{
    expect_example(aspect(MARKERS_BLUE, MARKERS_239), {{0, 126, 1024, 2}, {0, 554, 1024, 2}}, {{0, 197, 1600, 4}, {0, 865, 1600, 4}});
    expect_example(aspect(MARKERS_MASK_50, MARKERS_239), {{0, 53, 1024, 75}, {0, 554, 1024, 75}}, {{0, 0, 1600, 201}, {0, 865, 1600, 201}});
    expect_example(aspect(MARKERS_BLUE, MARKERS_4_3), {{128, 53, 2, 576}, {894, 53, 2, 576}}, {{88, 0, 4, 1066}, {1508, 0, 4, 1066}});
    expect_example(aspect(MARKERS_MASK_100, MARKERS_1_1), {{0, 53, 225, 576}, {799, 53, 225, 576}}, {{0, 0, 269, 1066}, {1331, 0, 269, 1066}});
}

TEST(MarkersExample, SafeAreaLeavesTheMiddleOpen)
{
    expect_example([](Settings &s) { s.safe = MARKERS_GRAY; },
                   {{24, 66, 976, 2}, {24, 615, 976, 2}, {24, 66, 2, 551}, {998, 66, 2, 551}},
                   {{36, 23, 1528, 4}, {36, 1039, 1528, 4}, {36, 23, 4, 1020}, {1560, 23, 4, 1020}});
    expect_example([](Settings &s) { s.safe = MARKERS_MASK_25; },
                   {{0, 53, 1024, 15}, {0, 614, 1024, 15}, {0, 53, 26, 576}, {998, 53, 26, 576}},
                   {{0, 0, 1600, 27}, {0, 1039, 1600, 27}, {0, 0, 40, 1066}, {1560, 0, 40, 1066}});
}

TEST(MarkersExample, SafeAreaOfTheAspectMarker)
{
    const auto of_aspect = [](Settings &s) {
        s.aspect = MARKERS_BLUE;
        s.safe = MARKERS_RED;
        s.safe_percent = MARKERS_SIDE_90;
        s.safe_on_aspect = 1;
    };
    const auto red = [&](const Picture &picture) {                      /* without the lines of the aspect marker */
        auto boxes = plan(picture, of_aspect);
        boxes.erase(std::remove_if(boxes.begin(), boxes.end(), [](const markers_box &b) { return b.colour != MARKERS_RED; }), boxes.end());
        return painted(picture, places(boxes));
    };
    EXPECT_TRUE(red(rear) == painted(rear, {{50, 147, 925, 2}, {50, 534, 925, 2}, {50, 147, 2, 389}, {973, 147, 2, 389}}));
    EXPECT_TRUE(red(finder) == painted(finder, {{76, 228, 1448, 4}, {76, 834, 1448, 4}, {76, 228, 4, 610}, {1520, 228, 4, 610}}));
}

TEST(MarkersExample, UserFramesFollowTheChosenCornerAndSize)
{
    expect_example(user_marker(1, [](User &) {}),
                   {{484, 313, 55, 2}, {484, 366, 55, 2}, {484, 313, 2, 55}, {537, 313, 2, 55}},
                   {{748, 481, 102, 4}, {748, 579, 102, 4}, {748, 481, 4, 102}, {846, 481, 4, 102}});
    expect_example(user_marker(1, [](User &u) { u.place_by = MARKERS_UPPER_LEFT; u.left = 10; u.top = 20; }),
                   {{4, 62, 55, 2}, {4, 115, 55, 2}, {4, 62, 2, 55}, {57, 62, 2, 55}},
                   {{7, 17, 102, 4}, {7, 115, 102, 4}, {7, 17, 4, 102}, {105, 17, 4, 102}});
    expect_example(user_marker(1, [](User &u) { u.size_by = MARKERS_AREA_RATIO; u.ratio.choice = MARKERS_1_1; }),
                   {{223, 53, 578, 1}, {223, 628, 578, 1}, {223, 53, 2, 576}, {799, 53, 2, 576}},
                   {{264, 0, 1070, 2}, {264, 1064, 1070, 2}, {264, 0, 4, 1066}, {1330, 0, 4, 1066}});
}

/* Marker 1 is Off, but marker 2 takes its size and its place from it */
void second_on_first(Settings &s)
{
    s.user[0].width = 200;
    s.user[0].x = 100;
    s.user[0].y = 50;
    s.user[1].colour = MARKERS_YELLOW;
    s.user[1].size_by = MARKERS_AREA_MAGNIFIED;
    s.user[1].area = MARKERS_OF_1;
    s.user[1].magnification = 80;
    s.user[1].place_by = MARKERS_ON_1;
}

TEST(MarkersExample, UserMarkerOnAnotherThatIsOff)
{
    expect_example(second_on_first, {{521, 292, 87, 2}, {521, 334, 87, 2}, {521, 292, 2, 44}, {606, 292, 2, 44}},
                   {{817, 442, 162, 4}, {817, 520, 162, 4}, {817, 442, 4, 82}, {975, 442, 4, 82}});
}

/* ---- What the user sees in every picture ---- */

TEST(MarkersPlan, NothingChosenDrawsNothing)
{
    for (const auto &s : shown)
        EXPECT_TRUE(plan(s.picture, [](Settings &) {}).empty()) << s.name;
}

/* The thickness follows the height of the display in steps of 2; at 810 the exact value lies in the middle and goes up */
TEST(MarkersPlan, ThicknessGrowsWithTheDisplay)
{
    const std::map<uint32_t, int> expected = {{64, 2}, {540, 2}, {682, 2}, {809, 2}, {810, 4}, {1080, 4}, {1200, 4}, {1349, 4}, {1350, 6}};
    for (const auto &[high, thick] : expected) {
        const auto lines = places(plan({1600, high, 0, 0, 1600, high}, [](Settings &s) { s.horizontal = MARKERS_RED; }));
        const int middle = static_cast<int>(high / 2);
        EXPECT_EQ(lines, (std::vector<Rect>{{0, middle - thick / 2, 1600, thick}})) << high;
    }
}

/* The smallest shape is one step, also on a very low display */
TEST(MarkersPlan, SmallShapesNeverVanish)
{
    const Picture tiny = {64, 64, 0, 0, 64, 64};
    const auto dots = places(plan(tiny, [](Settings &s) { s.center = MARKERS_RED; s.center_type = MARKERS_DOT_1; }));
    EXPECT_EQ(dots, (std::vector<Rect>{{31, 31, 2, 2}}));
    expect_picture(tiny, [](Settings &s) { s.center = MARKERS_RED; s.center_type = MARKERS_CROSS_2; },
                   {{30, 31, 1, 2}, {33, 31, 1, 2}, {31, 30, 2, 1}, {31, 33, 2, 1}});
}

/* Every centre marker has the middle of the picture in its own middle */
TEST(MarkersPlan, CenterMarkerIsCentred)
{
    for (const auto &s : shown)
        for (uint16_t type = 0; type < MARKERS_CENTER_TYPES; type++) {
            const auto boxes = places(plan(s.picture, [type](Settings &c) { c.center = MARKERS_RED; c.center_type = type; }));
            int left = 9999, top = 9999, right = 0, bottom = 0;
            for (const auto &b : boxes) {
                left = std::min(left, b.x);
                top = std::min(top, b.y);
                right = std::max(right, b.x + b.w);
                bottom = std::max(bottom, b.y + b.h);
            }
            EXPECT_EQ(left + right, 2 * middle_x(s.picture)) << s.name << " type " << type;
            EXPECT_EQ(top + bottom, 2 * middle_y(s.picture)) << s.name << " type " << type;
        }
}

/* Nine fields of one size: each third differs from the exact one by less than two points */
TEST(MarkersPlan, GridDividesIntoThirds)
{
    for (const auto &s : shown) {
        const auto lines = places(plan(s.picture, [](Settings &c) { c.grid = MARKERS_RED; }));
        ASSERT_EQ(lines.size(), 4u);
        const int half = thickness(s.picture) / 2;
        std::vector<double> columns, rows;
        for (const auto &r : lines) {
            if (r.h == static_cast<int>(s.picture.h))
                columns.push_back(r.x + half - static_cast<double>(s.picture.x));
            else
                rows.push_back(r.y + half - static_cast<double>(s.picture.y));
        }
        std::sort(columns.begin(), columns.end());
        std::sort(rows.begin(), rows.end());
        ASSERT_EQ(columns.size(), 2u);
        ASSERT_EQ(rows.size(), 2u);
        for (int i = 0; i < 2; i++) {
            EXPECT_NEAR(columns[i], s.picture.w * (i + 1) / 3.0, 2.0) << s.name;
            EXPECT_NEAR(rows[i], s.picture.h * (i + 1) / 3.0, 2.0) << s.name;
        }
    }
}

/* ---- Aspect marker ---- */

/* The open part between two dark or two thin rectangles, and whether they stand left and right of it */
struct Window { bool upright; int from, to; };

Window window_between(const std::vector<Rect> &pair, const Picture &picture)
{
    EXPECT_EQ(pair.size(), 2u);
    if (pair.size() != 2)
        return {};
    Rect a = pair[0], b = pair[1];
    const bool upright = a.h == static_cast<int>(picture.h) && b.h == a.h;
    if (upright ? a.x > b.x : a.y > b.y)
        std::swap(a, b);
    return upright ? Window{true, a.x + a.w, b.x} : Window{false, a.y + a.h, b.y};
}

/* One ratio in one picture: the part between the lines has that ratio and the middle of the picture, and the mask leaves exactly it open */
void expect_ratio(const Shown &s, int ratio, const std::vector<Rect> &lines, const std::vector<Rect> &mask)
{
    ASSERT_EQ(lines.size(), 2u);
    ASSERT_EQ(mask.size(), 2u);
    const Picture &p = s.picture;
    const Window between = window_between(lines, p), open = window_between(mask, p);
    const bool narrower = 1000 * p.w / p.h > static_cast<uint32_t>(ratio);
    EXPECT_EQ(between.upright, narrower);
    const double exact = narrower ? p.h * ratio / 1000.0 : std::min<double>(p.h, p.w * 1000.0 / ratio);
    const int distance = between.to - between.from + thickness(p);      /* from the middle of one line to that of the other */
    EXPECT_LE(distance, exact);
    EXPECT_GT(distance, exact - 3.0);
    EXPECT_EQ(between.from + between.to, 2 * (narrower ? middle_x(p) : middle_y(p)));
    EXPECT_EQ(open.upright, between.upright);
    EXPECT_EQ(open.from, between.from);
    EXPECT_EQ(open.to, between.to);
    /* Mask and window together are the picture */
    const int dark = mask[0].w * mask[0].h + mask[1].w * mask[1].h;
    const int window = (open.to - open.from) * static_cast<int>(narrower ? p.h : p.w);
    EXPECT_EQ(dark + window, static_cast<int>(p.w * p.h));
}

TEST(MarkersPlan, AspectMarkerHasTheRatio)
{
    for (const auto &s : shown)
        for (size_t choice = 0; choice < list_ratios.size(); choice++) {
            SCOPED_TRACE(std::string(s.name) + ", ratio " + std::to_string(list_ratios[choice]));
            const auto lines = places(plan(s.picture, aspect(MARKERS_RED, static_cast<int>(choice))));
            const auto mask = places(plan(s.picture, aspect(MARKERS_MASK_75, static_cast<int>(choice))));
            if (list_ratios[choice] == s.own_ratio) {
                EXPECT_TRUE(lines.empty());
                EXPECT_TRUE(mask.empty());
            } else {
                expect_ratio(s, list_ratios[choice], lines, mask);
            }
        }
}

/* A picture that has the ratio already gets no lines, also when the user types the ratio; two hundredths more or less do */
TEST(MarkersPlan, TypedRatioOfThePictureDrawsNothing)
{
    for (const auto &s : shown) {
        const int typed = s.typed_ratio / 10;
        EXPECT_TRUE(plan(s.picture, aspect(MARKERS_RED, MARKERS_CUSTOM, typed, 100)).empty()) << s.name;
        EXPECT_FALSE(plan(s.picture, aspect(MARKERS_RED, MARKERS_CUSTOM, typed + 2, 100)).empty()) << s.name;
        EXPECT_FALSE(plan(s.picture, aspect(MARKERS_RED, MARKERS_CUSTOM, typed - 2, 100)).empty()) << s.name;
    }
}

/* Where one shape of picture ends and the next begins: only the ratio of its own shape draws nothing */
TEST(MarkersPlan, OnlyThePicturesOwnShapeHidesItsAspectLines)
{
    struct Limit { uint32_t w, h; int own; };
    const std::vector<Limit> limits = {{331, 180, MARKERS_190}, {330, 180, MARKERS_16_9}, {170, 100, MARKERS_16_9}, {169, 100, MARKERS_CUSTOM},
                                       {140, 100, MARKERS_CUSTOM}, {139, 100, MARKERS_4_3}, {120, 100, MARKERS_4_3}, {119, 100, MARKERS_1_1}};
    for (const auto &limit : limits)
        for (const int choice : {MARKERS_190, MARKERS_16_9, MARKERS_CUSTOM, MARKERS_4_3, MARKERS_1_1}) {
            const Picture p = {1024, 682, 10, 20, limit.w, limit.h};
            const auto boxes = plan(p, aspect(MARKERS_RED, choice, 150, 100));      /* Custom is 3:2 here */
            EXPECT_EQ(boxes.empty(), choice == limit.own) << limit.w << " x " << limit.h << ", choice " << choice;
        }
}

TEST(MarkersPlan, ExtremeCustomRatiosCanDarkenTheWholePicture)
{
    /* 0.01 : 9.99 leaves no window at all: everything is dark; the two lines lie on each other in the middle */
    expect_example(aspect(MARKERS_MASK_100, MARKERS_CUSTOM, 1, 999), {{0, 53, 1024, 576}}, {{0, 0, 1600, 1066}});
    expect_example(aspect(MARKERS_RED, MARKERS_CUSTOM, 1, 999), {{511, 53, 2, 576}}, {{798, 0, 4, 1066}});
    /* 9.99 : 0.01 is the other way round */
    expect_example(aspect(MARKERS_MASK_100, MARKERS_CUSTOM, 999, 1), {{0, 53, 1024, 576}}, {{0, 0, 1600, 1066}});
    expect_example(aspect(MARKERS_RED, MARKERS_CUSTOM, 999, 1), {{0, 340, 1024, 2}}, {{0, 531, 1600, 4}});
}

/* ---- Safe area ---- */

/* 1 minus the dark part: side percent of each side, or percent of the area */
TEST(MarkersPlan, SafeAreaHasThePercent)
{
    const std::array<uint32_t, 9> side = {800000, 880000, 900000, 930000, 950000, 894427, 948683, 961769, 974679};
    for (const auto &s : shown)
        for (uint16_t percent = 0; percent < MARKERS_PERCENTS; percent++) {
            SCOPED_TRACE(std::string(s.name) + ", percent " + std::to_string(percent));
            const Picture &p = s.picture;
            const int wide = p.w * side[percent] / 1000000, high = p.h * side[percent] / 1000000, thick = thickness(p);
            const int left = middle_x(p) - wide / 2, top = middle_y(p) - high / 2;
            /* lines: a frame right around the inner size */
            const auto lines = places(plan(p, [=](Settings &c) { c.safe = MARKERS_RED; c.safe_percent = percent; }));
            EXPECT_THAT(lines, testing::UnorderedElementsAre(Rect{left - thick, top - thick, wide + 2 * thick, thick},
                                                             Rect{left - thick, top + high, wide + 2 * thick, thick},
                                                             Rect{left - thick, top - thick, thick, high + 2 * thick},
                                                             Rect{left + wide, top - thick, thick, high + 2 * thick}));
            /* mask: what is not dark is the window */
            const auto mask = painted(p, places(plan(p, [=](Settings &c) { c.safe = MARKERS_MASK_50; c.safe_percent = percent; })));
            const auto dark = std::count(mask.begin(), mask.end(), true);
            EXPECT_EQ(dark + 4L * (wide / 2) * (high / 2), static_cast<long>(p.w) * p.h);
        }
}

/* The safe area counts from the aspect marker only when that is chosen and on; a mask counts like lines */
TEST(MarkersPlan, SafeAreaOfTheAspectMarkerNeedsBoth)
{
    const auto safe = [](int on_aspect, int aspect_colour, int choice) {
        auto boxes = plan(rear, [=](Settings &s) {
            s.safe = MARKERS_WHITE;
            s.safe_on_aspect = static_cast<uint16_t>(on_aspect);
            s.aspect = static_cast<uint16_t>(aspect_colour);
            s.ratio.choice = static_cast<uint16_t>(choice);
        });
        boxes.erase(std::remove_if(boxes.begin(), boxes.end(), [](const markers_box &b) { return b.colour != MARKERS_WHITE; }), boxes.end());
        return places(boxes);
    };
    const auto whole = safe(0, MARKERS_OFF, MARKERS_1_1);
    EXPECT_EQ(safe(0, MARKERS_RED, MARKERS_1_1), whole);
    EXPECT_EQ(safe(1, MARKERS_OFF, MARKERS_1_1), whole);
    EXPECT_EQ(safe(1, MARKERS_RED, MARKERS_16_9), whole);               /* 16:9 in 16:9: the marked part is the whole picture */
    const auto part = safe(1, MARKERS_RED, MARKERS_1_1);
    EXPECT_EQ(part, safe(1, MARKERS_MASK_25, MARKERS_1_1));
    ASSERT_EQ(part.size(), 4u);
    EXPECT_EQ(part[0].w, floor_of(576 * 0.95) + 4);                     /* as wide as it is high */
    EXPECT_EQ(part[3].h, floor_of(576 * 0.95) + 4);
}

/* ---- User markers ---- */

/* The outer edge of a user marker by the description: everything in the reference picture, then cut towards 0 */
Rect outer_edge(const Shown &s, int left, int top, int wide, int high)
{
    const Picture &p = s.picture;
    const double across = static_cast<double>(p.w) / s.reference, down = p.h / 1080.0;
    const auto cut = [](double value) { return static_cast<int>(value + (value < 0 ? -1e-9 : 1e-9)); };
    const int thick = thickness(p);
    return {static_cast<int>(p.x) + cut(left * across) - thick / 2, static_cast<int>(p.y) + cut(top * down) - thick / 2,
            cut(wide * across) + thick, cut(high * down) + thick};
}

/* The frame with that outer edge, cut at the picture, is all there is */
void expect_frame(const Shown &s, const Change &change, const Rect &outer)
{
    const Picture &p = s.picture;
    const int thick = thickness(p), right = outer.x + outer.w, bottom = outer.y + outer.h;
    std::vector<Rect> expected;
    for (const Rect &line : {Rect{outer.x, outer.y, outer.w, thick}, Rect{outer.x, bottom - thick, outer.w, thick},
                             Rect{outer.x, outer.y, thick, outer.h}, Rect{right - thick, outer.y, thick, outer.h}}) {
        const int x = std::max<int>(line.x, static_cast<int>(p.x)), y = std::max<int>(line.y, static_cast<int>(p.y));
        const int w = std::min<int>(line.x + line.w, static_cast<int>(p.x + p.w)) - x, h = std::min<int>(line.y + line.h, static_cast<int>(p.y + p.h)) - y;
        if (w > 0 && h > 0)
            expected.push_back({x, y, w, h});
    }
    SCOPED_TRACE(s.name);
    expect_picture(p, change, expected);
}

/* The user's place counts from the middle, to the right and upwards */
TEST(MarkersPlan, UserMarkerFromTheMiddle)
{
    for (const auto &s : shown)
        expect_frame(s, user_marker(1, [](User &u) { u.width = 300; u.height = 200; u.x = 120; u.y = 90; }),
                     outer_edge(s, s.reference / 2 + 120 - 150, 540 - 90 - 100, 300, 200));
}

/* Left and above the picture the corner is negative; it is cut towards 0, not down */
TEST(MarkersPlan, UserMarkerBeyondTheEdge)
{
    for (const auto &s : shown)
        for (const auto &[x, y] : {std::pair{-1024, 540}, std::pair{-801, 501}, std::pair{1024, -540}})
            expect_frame(s, user_marker(1, [x = x, y = y](User &u) {
                             u.width = 700;
                             u.height = 500;
                             u.x = static_cast<int16_t>(x);
                             u.y = static_cast<int16_t>(y);
                         }),
                         outer_edge(s, s.reference / 2 + x - 350, 540 - y - 250, 700, 500));
}

/* -264 in the reference picture is -140.8 on the display: -140 and 213 wide, so the right edge lies at 73 */
TEST(MarkersPlan, NegativePlaceIsCutTowardsZero)
{
    expect_picture(rear, user_marker(1, [](User &u) { u.width = 400; u.height = 400; u.x = -1024; }),
                   {{0, 233, 74, 2}, {0, 446, 74, 2}, {72, 233, 2, 215}});
}

TEST(MarkersPlan, UserMarkerFromTheUpperLeft)
{
    for (const auto &s : shown)
        for (const int left : {0, 333, 2048})
            for (const int top : {0, 444, 1080})
                expect_frame(s, user_marker(2, [=](User &u) {
                                 u.place_by = MARKERS_UPPER_LEFT;
                                 u.width = 2;
                                 u.height = 640;
                                 u.left = static_cast<int16_t>(left);
                                 u.top = static_cast<int16_t>(top);
                             }),
                             outer_edge(s, left, top, 2, 640));
}

/* A part of the reference picture: 150 % is wider than the picture and shows nothing, 50 % is half of it */
TEST(MarkersPlan, UserMarkerMagnified)
{
    for (const auto &s : shown)
        for (const int percent : {50, 95, 100, 150}) {
            const int wide = s.reference * percent / 100, high = 1080 * percent / 100;
            expect_frame(s, user_marker(3, [=](User &u) {
                             u.size_by = MARKERS_AREA_MAGNIFIED;
                             u.magnification = static_cast<uint16_t>(percent);
                         }),
                         outer_edge(s, s.reference / 2 - wide / 2, 540 - high / 2, wide, high));
        }
}

/* Marker 3 on 2, marker 2 on 1, only marker 3 is on. 400 x 300; half of it; the 2:1 part of that */
TEST(MarkersPlan, UserMarkersInAChain)
{
    const auto chain = [](uint16_t area, uint16_t place) {
        return [=](Settings &s) {
            second_on_first(s);
            s.user[0].width = 400;
            s.user[0].height = 300;
            s.user[1].colour = MARKERS_OFF;
            s.user[1].magnification = 50;
            s.user[1].place_by = MARKERS_CENTER;
            s.user[2].colour = MARKERS_RED;
            s.user[2].size_by = MARKERS_AREA_RATIO;
            s.user[2].ratio.choice = MARKERS_2_1;
            s.user[2].area = area;
            s.user[2].place_by = place;
        };
    };
    for (const auto &s : shown) {
        const int middle = s.reference / 2;
        expect_frame(s, chain(MARKERS_OF_2, MARKERS_ON_1), outer_edge(s, middle + 100 - 100, 490 - 50, 200, 100));
        expect_frame(s, chain(MARKERS_OF_2, MARKERS_ON_2), outer_edge(s, middle - 100, 540 - 50, 200, 100));
        expect_frame(s, chain(MARKERS_OF_1, MARKERS_ON_2), outer_edge(s, middle - 200, 540 - 100, 400, 200));
    }
}

/* A part never gets higher than its area: 108 x 1074 with 0.10 : 1.00 stays 1074 high */
TEST(MarkersPlan, RatioNeverLeavesTheArea)
{
    const auto narrow = [](Settings &s) {
        s.user[0].width = 108;
        s.user[0].height = 1074;
        s.user[1].colour = MARKERS_YELLOW;
        s.user[1].size_by = MARKERS_AREA_RATIO;
        s.user[1].area = MARKERS_OF_1;
        s.user[1].ratio = {MARKERS_CUSTOM, 10, 100};
    };
    for (const auto &s : shown)
        expect_frame(s, narrow, outer_edge(s, s.reference / 2 - 54, 540 - 537, 108, 1074));
}

/* Ratios that leave less than one point: the size is 1, so the four lines still make a small mark */
TEST(MarkersPlan, UserMarkerIsAtLeastOnePoint)
{
    const auto part = [](uint16_t wide, uint16_t high) {
        return [=](Settings &s) {
            s.user[1].colour = MARKERS_YELLOW;
            s.user[1].size_by = MARKERS_AREA_RATIO;
            s.user[1].area = MARKERS_OF_1;
            s.user[1].ratio = {MARKERS_CUSTOM, wide, high};
        };
    };
    for (const auto &s : shown) {
        expect_frame(s, part(1, 999), outer_edge(s, s.reference / 2, 540 - 50, 1, 100));
        expect_frame(s, part(999, 1), outer_edge(s, s.reference / 2 - 50, 540, 100, 1));
    }
}

/* ---- The list as a whole ---- */

/* The colours in the order in which they are painted, without repeats */
std::vector<int> order(const Change &change)
{
    std::vector<int> colours;
    for (const auto &b : plan(rear, change))
        if (colours.empty() || colours.back() != b.colour)
            colours.push_back(b.colour);
    return colours;
}

/* There are nine markers and seven colours, so in two parts; the centre marker is in both */
TEST(MarkersPlan, UserOneLiesAboveTheOtherFramesAndCenterAboveTheGrid)
{
    EXPECT_EQ(order([](Settings &s) {
                  s.aspect = MARKERS_WHITE;
                  s.safe = MARKERS_RED;
                  s.grid = MARKERS_BLUE;
                  s.horizontal = MARKERS_GRAY;
                  s.vertical = MARKERS_YELLOW;
                  s.center = MARKERS_BLACK;
              }),
              (std::vector<int>{MARKERS_WHITE, MARKERS_RED, MARKERS_BLUE, MARKERS_GRAY, MARKERS_YELLOW, MARKERS_BLACK}));
    EXPECT_EQ(order([](Settings &s) {
                  s.center = MARKERS_BLACK;
                  s.user[0].colour = MARKERS_WHITE;
                  s.user[1].colour = MARKERS_RED;
                  s.user[2].colour = MARKERS_GREEN;
              }),
              (std::vector<int>{MARKERS_BLACK, MARKERS_GREEN, MARKERS_RED, MARKERS_WHITE}));
}

void everything_on(Settings &s)
{
    s.center = s.horizontal = s.vertical = s.grid = s.aspect = s.safe = MARKERS_RED;
    s.center_type = MARKERS_CROSS_2;
    s.safe_percent = MARKERS_SIDE_80;
    for (auto &u : s.user) {
        u.colour = MARKERS_RED;
        u.width = u.height = 300;
    }
}

/* The picture may lie anywhere; every rectangle has a size, lies inside it and has a colour, a line is as thin as the drawing needs */
TEST(MarkersPlan, EverythingInsideThePicture)
{
    std::vector<Picture> pictures = {{64, 64, 0, 0, 64, 64}, {2048, 1200, 1984, 1136, 64, 64}, {2048, 1200, 0, 0, 2048, 1200},
                                     {1000, 1000, 101, 77, 333, 555}};
    for (const auto &s : shown)
        pictures.push_back(s.picture);
    for (const auto &p : pictures) {
        const auto boxes = plan(p, everything_on);
        EXPECT_GT(boxes.size(), 20u);
        for (const auto &b : boxes) {
            EXPECT_TRUE(b.w > 0 && b.h > 0);
            EXPECT_TRUE(b.x >= p.x && b.y >= p.y && b.x + b.w <= p.x + p.w && b.y + b.h <= p.y + p.h);
            EXPECT_LE(std::min(b.w, b.h), 4);
            EXPECT_EQ(b.colour, MARKERS_RED);
        }
    }
    EXPECT_EQ(plan(rear, everything_on).size(), MARKERS_BOXES);         /* the room that the callers have is needed and enough */
}

TEST(MarkersPlan, TheSameChoicesGiveTheSameList)
{
    const auto first = places(plan(finder, everything_on));
    (void)plan(rear, second_on_first);
    EXPECT_EQ(places(plan(finder, everything_on)), first);
}

/* ---- The check of the choices ---- */

bool same(const Settings &a, const Settings &b) { return std::memcmp(&a, &b, sizeof a) == 0; }

/* One value with the first and the last good number: both stay, one below and one above become the start value */
template <class Get> void expect_limits(const char *name, int least, int most, Get get)
{
    SCOPED_TRACE(name);
    using Value = std::remove_reference_t<decltype(get(std::declval<Settings &>()))>;
    for (const int good : {least, most}) {
        Settings s = markers_start;
        get(s) = static_cast<Value>(good);
        const Settings before = s;
        EXPECT_EQ(markers_check(&s), 0u) << good;
        EXPECT_TRUE(same(s, before)) << good;
    }
    for (const int bad : {least - 1, most + 1, 32767, -32768}) {        /* 0 - 1 is 65535 in a value without a sign */
        Settings s = markers_start;
        get(s) = static_cast<Value>(bad);
        EXPECT_EQ(markers_check(&s), 1u) << bad;
        EXPECT_TRUE(same(s, markers_start)) << bad;
    }
}

void expect_ratio_limits(const std::function<markers_ratio &(Settings &)> &ratio)
{
    expect_limits("ratio", 0, 15, [&](Settings &s) -> uint16_t & { return ratio(s).choice; });
    expect_limits("ratio wide", 1, 999, [&](Settings &s) -> uint16_t & { return ratio(s).wide; });
    expect_limits("ratio high", 1, 999, [&](Settings &s) -> uint16_t & { return ratio(s).high; });
}

TEST(MarkersCheck, AllMarkersStartOffOnBothDisplays)
{
    Settings s = markers_start;
    EXPECT_EQ(markers_check(&s), 0u);
    EXPECT_TRUE(same(s, markers_start));
    EXPECT_EQ(s.show, 3);
    EXPECT_EQ(s.center + s.horizontal + s.vertical + s.grid + s.aspect + s.safe, 0);
    EXPECT_EQ(s.center_type, MARKERS_CROSS_1);
    EXPECT_EQ(s.safe_on_aspect, 0);
    EXPECT_EQ(s.safe_percent, MARKERS_SIDE_95);
    EXPECT_EQ(s.ratio.choice, MARKERS_239);
    EXPECT_EQ(s.ratio.wide, 100);
    EXPECT_EQ(s.ratio.high, 100);
    const std::array<int, 3> side = {100, 100, 1000};
    for (int i = 0; i < 3; i++) {
        const std::array<int, 14> expected = {MARKERS_OFF, MARKERS_PIXEL, MARKERS_WHOLE, 95, side[i], side[i], MARKERS_239, 100, 100,
                                              MARKERS_CENTER, 0, 0, 0, 0};
        const User &u = s.user[i];
        const std::array<int, 14> got = {u.colour, u.size_by, u.area, u.magnification, u.width, u.height, u.ratio.choice, u.ratio.wide,
                                         u.ratio.high, u.place_by, u.x, u.y, u.left, u.top};
        EXPECT_EQ(got, expected) << "marker " << i + 1;
    }
}

TEST(MarkersCheck, InvalidPictureChoicesReturnToTheirStartValues)
{
    expect_limits("show", 0, 3, [](Settings &s) -> uint16_t & { return s.show; });
    expect_limits("center", 0, 7, [](Settings &s) -> uint16_t & { return s.center; });
    expect_limits("center type", 0, 3, [](Settings &s) -> uint16_t & { return s.center_type; });
    expect_limits("horizontal", 0, 7, [](Settings &s) -> uint16_t & { return s.horizontal; });
    expect_limits("vertical", 0, 7, [](Settings &s) -> uint16_t & { return s.vertical; });
    expect_limits("grid", 0, 7, [](Settings &s) -> uint16_t & { return s.grid; });
    expect_limits("safe on aspect", 0, 1, [](Settings &s) -> uint16_t & { return s.safe_on_aspect; });
    expect_limits("safe percent", 0, 8, [](Settings &s) -> uint16_t & { return s.safe_percent; });
    expect_ratio_limits([](Settings &s) -> markers_ratio & { return s.ratio; });
}

TEST(MarkersCheck, OnlyAspectAndSafeAreaCanDarkenThePicture)
{
    expect_limits("aspect", 0, 11, [](Settings &s) -> uint16_t & { return s.aspect; });
    expect_limits("safe", 0, 11, [](Settings &s) -> uint16_t & { return s.safe; });
}

TEST(MarkersCheck, InvalidUserChoicesReturnToTheirStartValues)
{
    for (int i = 0; i < 3; i++) {
        SCOPED_TRACE("marker " + std::to_string(i + 1));
        expect_limits("colour", 0, 7, [i](Settings &s) -> uint16_t & { return s.user[i].colour; });
        expect_limits("size by", 0, 2, [i](Settings &s) -> uint16_t & { return s.user[i].size_by; });
        expect_limits("area", 0, i, [i](Settings &s) -> uint16_t & { return s.user[i].area; });
        expect_limits("magnification", 50, 150, [i](Settings &s) -> uint16_t & { return s.user[i].magnification; });
        expect_limits("width", 2, 2048, [i](Settings &s) -> uint16_t & { return s.user[i].width; });
        expect_limits("height", 2, 1080, [i](Settings &s) -> uint16_t & { return s.user[i].height; });
        expect_limits("place by", 0, 1 + i, [i](Settings &s) -> uint16_t & { return s.user[i].place_by; });
        expect_limits("x", -1024, 1024, [i](Settings &s) -> int16_t & { return s.user[i].x; });
        expect_limits("y", -540, 540, [i](Settings &s) -> int16_t & { return s.user[i].y; });
        expect_limits("left", 0, 2048, [i](Settings &s) -> int16_t & { return s.user[i].left; });
        expect_limits("top", 0, 1080, [i](Settings &s) -> int16_t & { return s.user[i].top; });
        expect_ratio_limits([i](Settings &s) -> markers_ratio & { return s.user[i].ratio; });
    }
}

TEST(MarkersCheck, OddSizesBecomeEven)
{
    Settings s = markers_start;
    s.user[0].width = 3;
    s.user[1].height = 1079;
    s.user[2].width = 2047;
    EXPECT_EQ(markers_check(&s), 0u);
    EXPECT_EQ(s.user[0].width, 2);
    EXPECT_EQ(s.user[1].height, 1078);
    EXPECT_EQ(s.user[2].width, 2046);
}

/* An empty card file: 49 values are wrong, x = y = -1 are good ones */
TEST(MarkersCheck, ErasedSettingsKeepOnlyValidOffsets)
{
    Settings s = markers_start;
    std::memset(&s, 0xFF, sizeof s);
    EXPECT_EQ(markers_check(&s), 49u);
    Settings expected = markers_start;
    for (auto &u : expected.user)
        u.x = u.y = -1;
    EXPECT_TRUE(same(s, expected));
    EXPECT_EQ(markers_check(&s), 0u);
}

TEST(MarkersPlan, AllNineMarkersFitTogetherWithUserOneOnTopAndBothMasksUnderTheGrid)
{
    const std::vector<uint16_t> expected = {
        MARKERS_MASK_75, MARKERS_MASK_75,
        MARKERS_MASK_25, MARKERS_MASK_25, MARKERS_MASK_25, MARKERS_MASK_25,
        MARKERS_GREEN, MARKERS_GREEN, MARKERS_GREEN, MARKERS_GREEN,
        MARKERS_GRAY, MARKERS_WHITE,
        MARKERS_BLUE, MARKERS_BLUE, MARKERS_BLUE, MARKERS_BLUE,
        MARKERS_RED, MARKERS_RED, MARKERS_RED, MARKERS_RED,
        MARKERS_BLACK, MARKERS_BLACK, MARKERS_BLACK, MARKERS_BLACK,
        MARKERS_YELLOW, MARKERS_YELLOW, MARKERS_YELLOW, MARKERS_YELLOW,
    };
    for (const auto &view : shown) {
        const auto boxes = plan(view.picture, [](Settings &s) {
            everything_on(s);
            s.aspect = MARKERS_MASK_75;
            s.safe = MARKERS_MASK_25;
            s.grid = MARKERS_GREEN;
            s.horizontal = MARKERS_GRAY;
            s.vertical = MARKERS_WHITE;
            s.center = MARKERS_BLUE;
            s.user[1].colour = MARKERS_BLACK;
            s.user[0].colour = MARKERS_YELLOW;
        });
        std::vector<uint16_t> colours;
        for (const auto &box : boxes)
            colours.push_back(box.colour);
        EXPECT_EQ(colours, expected) << view.name;
    }
}

void try_user_sizes(const Picture &picture, int number, uint16_t area, uint16_t place)
{
    for (uint16_t method = 0; method < MARKERS_SIZE_METHODS; ++method) {
        const uint16_t ratios = method == MARKERS_AREA_RATIO ? MARKERS_RATIOS : 1;
        for (uint16_t choice = 0; choice < ratios; ++choice)
            plan(picture, user_marker(number, [=](User &u) {
                u.size_by = method;
                u.place_by = place;
                u.area = area;
                u.ratio = {choice, 1, 999};
            }));
    }
}

TEST(MarkersPlan, AllColoursMasksAndMethodsStayInsideEveryPicture)
{
    for (const auto &view : shown) {
        SCOPED_TRACE(view.name);
        for (uint16_t colour = MARKERS_OFF; colour < MARKERS_COLOURS; ++colour) {
            for (uint16_t choice = 0; choice < MARKERS_RATIOS; ++choice)
                plan(view.picture, aspect(colour, choice, 157, 99));
            for (uint16_t percent = 0; percent < MARKERS_PERCENTS; ++percent)
                for (uint16_t base : {0, 1})
                    plan(view.picture, [=](Settings &s) {
                        s.safe = colour;
                        s.safe_percent = percent;
                        s.safe_on_aspect = base;
                        s.aspect = MARKERS_MASK_75;
                    });
            if (colour > MARKERS_WHITE)
                continue;
            for (uint16_t type = 0; type < MARKERS_CENTER_TYPES; ++type)
                plan(view.picture, [=](Settings &s) {
                    s.center = s.horizontal = s.vertical = s.grid = colour;
                    s.center_type = type;
                    for (auto &u : s.user)
                        u.colour = colour;
                });
        }
        for (uint16_t i = 0; i < MARKERS_USERS; ++i)
            for (uint16_t area = 0; area <= i; ++area)
                for (uint16_t place = 0; place <= i + 1; ++place)
                    try_user_sizes(view.picture, i + 1, area, place);
    }
}

/* The largest and smallest sizes, each marker counted from the one before, at the ends of the places, over the narrowest and widest masks */
TEST(MarkersPlan, ChainsOfTheLargestAndSmallestSizesStayInsideThePicture)
{
    const std::pair<uint16_t, uint16_t> ratios[] = {{1, 999}, {999, 1}, {999, 999}};
    const std::pair<int16_t, int16_t> ends[] = {{-1024, -540}, {1024, 540}, {0, 0}};
    for (const auto &view : shown) {
        SCOPED_TRACE(view.name);
        for (const auto &[wide, high] : ratios)
            for (const auto &[x, y] : ends)
                for (uint16_t place : {MARKERS_CENTER, MARKERS_UPPER_LEFT})
                    for (uint16_t magnification : {50, 150})
                        for (uint16_t method = 0; method < MARKERS_SIZE_METHODS; ++method)
                            plan(view.picture, [=, wide = wide, high = high, x = x, y = y](Settings &s) {
                                s.center = s.horizontal = s.vertical = s.grid = MARKERS_RED;
                                s.center_type = MARKERS_CROSS_2;
                                s.aspect = s.safe = MARKERS_MASK_25;
                                s.safe_on_aspect = 1;
                                s.ratio = {MARKERS_CUSTOM, wide, high};
                                for (uint16_t i = 0; i < MARKERS_USERS; ++i)
                                    s.user[i] = {MARKERS_WHITE, method, i, magnification, 2048, 1080, s.ratio, place, x, y, 2048, 1080};
                            });
    }
}

#endif
} // namespace
