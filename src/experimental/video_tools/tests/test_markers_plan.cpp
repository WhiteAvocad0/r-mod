/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Where the framing lines go (markers_plan.c). Which lines there are is fixed when the image is built, so this file is built once for each kind of them:
 * R5_MARKER_LINES (1 cross, 2 thirds) and R5_MARKER_FRAME (width : height in thousandths). */
#include "support/camera_pictures.h"

#include <gmock/gmock.h>

using Box = std::vector<int>; /* x, y, w, h */

namespace {

constexpr size_t CROSS = R5_MARKER_LINES & MARKERS_CENTER ? 2u : 0u, THIRDS = R5_MARKER_LINES & MARKERS_GRID ? 4u : 0u;

std::vector<Box> plan(const markers_picture &picture)
{
    markers_box boxes[MARKERS_BOXES + 1u] = {};
    boxes[MARKERS_BOXES].x = 4711u;
    const uint32_t count = markers_plan(&picture, boxes);
    EXPECT_LE(count, MARKERS_BOXES);
    EXPECT_EQ(boxes[MARKERS_BOXES].x, 4711u);
    std::vector<Box> lines;
    for (uint32_t i = 0u; i < count; ++i)
        lines.push_back({boxes[i].x, boxes[i].y, boxes[i].w, boxes[i].h});
    return lines;
}

TEST(MarkersPlan, TheLinesOfAPhotoOnTheRearScreen)
{
    std::vector<Box> lines;
    if (R5_MARKER_FRAME)
        lines = {{0, 126, 1024, 2}, {0, 554, 1024, 2}};
    if (THIRDS)
        lines.insert(lines.end(), {{341, 0, 2, 682}, {681, 0, 2, 682}, {0, 227, 1024, 2}, {0, 453, 1024, 2}});
    if (CROSS)
        lines.insert(lines.end(), {{493, 340, 38, 2}, {511, 322, 2, 38}});
    if (R5_MARKER_FRAME == 0 || R5_MARKER_FRAME == 2390) {
        EXPECT_EQ(plan(camera_pictures[0].place), lines);
    }
}

TEST(MarkersPlan, TheCrossIsLargerInTheViewfinderAndInTheMiddleOfThePicture)
{
    if (!CROSS)
        GTEST_SKIP() << "an image without a cross";
    auto lines = plan(camera_pictures[5].place);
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
        if (std::abs(have / ratio - 1.0) <= 0.02) { /* the picture has it already */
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

/* Lines on the very edge of the picture would say nothing, so there are none up to two percent, on either side of the ratio */
TEST(MarkersPlan, APictureThatNearlyHasTheRatioGetsNoFrame)
{
    if (!R5_MARKER_FRAME)
        GTEST_SKIP() << "an image without a frame";
    const std::pair<double, size_t> cases[] = {{0.95, 2u}, {0.97, 2u}, {0.985, 0u}, {0.995, 0u}, {1.0, 0u}, {1.005, 0u}, {1.015, 0u}, {1.03, 2u}, {1.05, 2u}};
    for (const auto &[part, frame] : cases) {
        const uint32_t h = 400u, w = static_cast<uint32_t>(h * R5_MARKER_FRAME / 1000.0 * part + 0.5);
        EXPECT_EQ(plan({1600u, 1200u, 0u, 0u, w, h}).size(), frame + CROSS + THIRDS) << part;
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

TEST(MarkersPlan, ALineIsNeverThinnerThanTwoPixels)
{
    for (const Box &line : plan({320u, 200u, 0u, 0u, 320u, 200u}))
        EXPECT_EQ(std::min(line[2], line[3]), 2);
}

TEST(MarkersPlan, APictureWithoutSizeHasNoLines)
{
    EXPECT_TRUE(plan({1024u, 682u, 10u, 10u, 0u, 0u}).empty());
    EXPECT_TRUE(plan({1024u, 682u, 10u, 10u, 0u, 500u}).empty());
    EXPECT_TRUE(plan({1024u, 682u, 10u, 10u, 500u, 0u}).empty());
}

} // namespace
