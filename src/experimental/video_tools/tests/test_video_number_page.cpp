// SPDX-License-Identifier: GPL-2.0-or-later
// The page on which the line of the picture is set digit by digit (video_number_page.c): opening, keys, fingers, OK and Cancel.
// Real: video_number_page.c, video_line.c. Mocks: Canon's functions for a page and what is seen of it, the settings (support/number_screen.h).
// Limits: each movie size (the highest line is 719, 1079, 2158 or 4318; from 2160 lines on only even ones, because the picture has half as many
// lines as the movie), the first and the last line, the first and the last digit, codes beside each key, answers of Canon's functions that are not known,
// the first and the last address at which Canon's settings can lie.
#include "support/number_screen.h"

#include <algorithm>
#include <cstring>

namespace {

using ::testing::_;
using ::testing::ElementsAre;
using ::testing::IsEmpty;
using ::testing::IsSupersetOf;
using ::testing::NiceMock;
using ::testing::Return;

constexpr uint32_t kUsed = 101, kNotOurs = 100;
constexpr uint32_t kSettings = 0x01230000, kMovieSize = kSettings + 0xF60;
constexpr uint32_t kUp = 0x80E, kDown = 0x810, kRight = 0x80A, kLeft = 0x80C, kSet = 0x83C, kDialRight = 0x81C, kDialLeft = 0x81D;
constexpr uint32_t kDigits[] = {NUMBER_DIGIT, NUMBER_DIGIT + 1, NUMBER_DIGIT + 2, NUMBER_DIGIT_4};
constexpr uint32_t kFields[] = {NUMBER_FIELD, NUMBER_FIELD + 1, NUMBER_FIELD + 2, NUMBER_FIELD_4};
constexpr uint32_t kDigitHighest = 0x000C2300, kDigitValue = 0x000C2400;
constexpr uint32_t kFullHd = 0, kHd = 1, k4K = 5, k8K = 9; // Canon's numbers of the movie sizes
constexpr struct { uint32_t size, lines, last; } kSizes[] = {{kHd, 720, 719}, {kFullHd, 1080, 1079}, {k4K, 2160, 2158}, {k8K, 4320, 4318}};

class NumberPage : public ::testing::Test {
protected:
    void SetUp() override
    {
        std::memset(&video_number_state, 0xEE, sizeof video_number_state); // whatever was there before
        canon_memory()[CANON_GUI_SETTINGS] = kSettings;
        movie(kFullHd);
    }
    void movie(uint32_t size) { canon_memory()[kMovieSize] = 0xABCDEF00 | size; }
    void open(uint32_t number = VIDEO_NUMBER_OF_LINE, const char *title = "Select Line")
    {
        video_number_open(number, title);
        ASSERT_TRUE(screen.shown);
    }
    uint32_t number() const
    {
        uint32_t got = 0;
        for (const uint32_t digit : kDigits)
            got = 10 * got + screen.numbers.at({digit, kDigitValue});
        return got;
    }
    void press(std::initializer_list<uint32_t> keys)
    {
        for (const uint32_t key : keys)
            ASSERT_EQ(screen.event(key), kUsed) << std::hex << key;
    }
    std::map<uint32_t, std::pair<uint32_t, uint32_t>> arrows() const /* where they are; the sign, which some images have, is no part of them */
    {
        auto places = screen.places;
        places.erase(NUMBER_SIGN);
        return places;
    }
    uint32_t line() const { return video_line_number(screen.line, 1080); }

    NiceMock<NumberScreen> screen;
};

// ---- opening ----

TEST_F(NumberPage, opens_in_the_order_that_canon_needs)
{
    open();
    EXPECT_THAT(screen.steps, ElementsAre("make", "frames", "ready", "title", "touch 16", "touch 9", "touch 0", "touch more", "only touch", "focus", "show"));
    EXPECT_THAT(screen.frames, ElementsAre(ElementsAre(NUMBER_FRAME, 0, 10, 1), ElementsAre(NUMBER_FRAME + 1, 0, 11, 1), ElementsAre(NUMBER_FRAME + 2, 0, 12, 1),
                                           ElementsAre(NUMBER_FRAME_4, 0, NUMBER_DIGIT_4, 1), ElementsAre(NUMBER_OK, 0, NUMBER_OK, 0),
                                           ElementsAre(NUMBER_CANCEL, 0, NUMBER_CANCEL, 0)));
    EXPECT_EQ(screen.title, "Select Line");
    EXPECT_EQ(screen.texts[NUMBER_RANGE], "Available Range : 0~1079");
    EXPECT_EQ(number(), 540u);
    EXPECT_EQ(screen.focus, kDigits[0]);
}

TEST_F(NumberPage, tells_canon_where_a_finger_can_be)
{
    open();
    EXPECT_THAT(screen.targets, ElementsAre(ElementsAre(kFields[0], 16, 0), ElementsAre(kFields[1], 16, 0), ElementsAre(kFields[2], 16, 0),
                                            ElementsAre(kFields[3], 16, 0), ElementsAre(NUMBER_DOWN_FIELD, 9, 1), ElementsAre(NUMBER_UP_FIELD, 9, 1),
                                            ElementsAre(NUMBER_CANCEL, 0, 2), ElementsAre(NUMBER_OK, 0, 2)));
}

TEST_F(NumberPage, has_the_colours_of_the_other_pages_at_each_key)
{
    open();
    const uint32_t before = screen.colours;
    screen.event(0x815u); /* Canon's */
    EXPECT_EQ(screen.colours, before + 1u);
}

TEST_F(NumberPage, without_touch_shows_nothing_for_a_finger)
{
    screen.touch = false;
    EXPECT_CALL(screen, finger).Times(0);
    EXPECT_CALL(screen, arrow).Times(0);
    open();
    EXPECT_THAT(screen.steps, ElementsAre("make", "frames", "ready", "title", "only touch", "focus", "show"));
    EXPECT_THAT(screen.hidden, IsSupersetOf({kFields[0], kFields[1], kFields[2], kFields[3], uint32_t{NUMBER_FRAME}, uint32_t{NUMBER_FRAME_4},
                                             uint32_t{NUMBER_UP_FIELD}, uint32_t{NUMBER_UP_PATCH}, uint32_t{NUMBER_DOWN_FIELD}, uint32_t{NUMBER_DOWN_PATCH}}));
    EXPECT_EQ(arrows(), (std::map<uint32_t, std::pair<uint32_t, uint32_t>>{{NUMBER_UP_ARROW, {235, 184}}, {NUMBER_DOWN_ARROW, {235, 282}}}));
    EXPECT_FALSE(screen.hidden.count(NUMBER_UP_ARROW) || screen.hidden.count(NUMBER_DOWN_ARROW));
    for (const uint32_t item : {uint32_t{NUMBER_OK}, uint32_t{NUMBER_CANCEL}, kFields[1], uint32_t{NUMBER_UP_FIELD}}) // a late event of a finger
        EXPECT_EQ(screen.event(item, 1, 1), kUsed);
    EXPECT_TRUE(screen.there);
    EXPECT_EQ(number(), 540u);
}

TEST_F(NumberPage, that_canon_does_not_make_changes_nothing)
{
    screen.refuses = true;
    video_number_open(VIDEO_NUMBER_OF_LINE, "Select Line");
    EXPECT_THAT(screen.steps, IsEmpty());
    screen.refuses = false;
    open();
}

TEST_F(NumberPage, offers_the_lines_of_the_movie_size)
{
    struct { uint32_t size, middle; const char *range; uint32_t first_digit; } const sizes[] = {
        {kHd, 360, "0~719", 0}, {kFullHd, 540, "0~1079", 1}, {k4K, 1080, "0~2158", 2}, {k8K, 2160, "0~4318", 4}};
    for (const auto &size : sizes) {
        movie(size.size);
        open();
        EXPECT_EQ(number(), size.middle);
        EXPECT_EQ(screen.texts[NUMBER_RANGE], std::string("Available Range : ") + size.range);
        EXPECT_EQ((screen.numbers[{kDigits[0], kDigitHighest}]), size.first_digit);
        screen.canon_closes_it();
    }
}

TEST_F(NumberPage, takes_full_hd_while_the_movie_size_is_not_known)
{
    const struct { uint32_t size, lines; } sizes[] = {{0, 1080}, {1, 720}, {3, 2160}, {5, 2160}, {8, 4320}, {9, 4320}, {10, 4320}, {2, 1080},
                                                           {4, 1080}, {6, 1080}, {7, 1080}, {11, 1080}, {255, 1080}};
    for (const auto &size : sizes) {
        movie(size.size);
        EXPECT_EQ(video_movie_lines(), size.lines) << size.size;
    }
    movie(k4K);
    for (const uint32_t settings : {0u, kSettings + 2, 0xE0000000u, 0x3FFFFFF0u}) { // Canon has not made it yet, or it is no address
        canon_memory()[CANON_GUI_SETTINGS] = settings;
        EXPECT_EQ(video_movie_lines(), 1080u);
        canon_memory()[CANON_GUI_SETTINGS] = kSettings;
        EXPECT_EQ(video_movie_lines(), 2160u);
    }
}

/* Another task writes the size, so it can be another one at each look. The page has the lines of one size from its opening to its end */
TEST_F(NumberPage, has_the_lines_of_one_size_when_it_changes_while_the_page_opens)
{
    const std::map<std::string, std::vector<uint32_t>> pages = {{"0~719", {360, 0}}, {"0~4318", {2160, 4}}}; // the range: the line in the middle, the highest first digit
    for (const auto &[before, after] : {std::pair{kHd, k8K}, std::pair{k8K, kHd}})
        for (uint32_t looks = 0; looks < 4; ++looks) {
            SCOPED_TRACE(::testing::Message() << before << " for " << looks << " looks");
            movie(before);
            uint32_t seen = 0;
            canon_memory().before_read = [&, after = after](uint32_t address) {
                if (address == kMovieSize && seen++ == looks)
                    movie(after);
            };
            open();
            canon_memory().before_read = nullptr;
            const std::string range = screen.texts[NUMBER_RANGE].substr(std::strlen("Available Range : "));
            ASSERT_TRUE(pages.count(range)) << range;
            EXPECT_THAT(pages.at(range), ElementsAre(number(), screen.numbers[{kDigits[0], kDigitHighest}]));
            screen.canon_closes_it();
        }
}

TEST_F(NumberPage, keeps_the_line_that_it_shows_when_the_size_has_changed_meanwhile)
{
    const std::pair<uint32_t, uint32_t> sizes[] = {{kHd, 720}, {kFullHd, 1080}, {k4K, 2160}, {k8K, 4320}};
    for (const auto &[size, lines] : sizes)
        for (const auto &[later, other] : sizes)
            for (const uint32_t key : {kUp, kDown}) {
                SCOPED_TRACE(::testing::Message() << lines << " then " << other);
                screen.line = VIDEO_LINE_MIDDLE;
                movie(size);
                open();
                press({kRight, kRight, key}); // the tens
                movie(later);
                press({key});
                const uint32_t want = lines / 2 + (key == kUp ? 20 : -20);
                EXPECT_EQ(number(), want);
                press({uint32_t{NUMBER_OK}});
                EXPECT_EQ(video_line_number(screen.line, lines), want);
            }
}

/* So no page has to ask whether there are any */
TEST_F(NumberPage, has_lines_for_each_number_of_a_size)
{
    for (uint32_t size = 0; size < 256; ++size) {
        movie(size);
        EXPECT_GE(video_movie_lines(), 720u) << size;
    }
}

TEST_F(NumberPage, finds_the_movie_size_at_both_ends_of_the_memory)
{
    constexpr uint32_t kRamEnd = 0x40000000, kLastPlace = kRamEnd - 0xF60 - 8;
    for (const uint32_t settings : {0x1000u, kLastPlace}) {
        canon_memory()[CANON_GUI_SETTINGS] = settings;
        canon_memory()[settings + 0xF60] = k8K;
        EXPECT_EQ(video_movie_lines(), 4320u) << std::hex << settings;
    }
    canon_memory().before_read = [](uint32_t address) { EXPECT_EQ(address, static_cast<uint32_t>(CANON_GUI_SETTINGS)) << "the size is not looked for there"; };
    // One word before kRamEnd - 0xF60 the size would just fit. The code refuses that too, but no test asks for it: Canon's settings go on behind the size
    // (scopes_view.c reads them up to byte 0x108C), so they cannot begin there
    for (const uint32_t settings : {0xFFCu, 0x1001u, kRamEnd - 0xF60, kRamEnd, 0xFFFFFFFCu}) {
        canon_memory()[CANON_GUI_SETTINGS] = settings;
        EXPECT_EQ(video_movie_lines(), 1080u) << std::hex << settings;
    }
    canon_memory().before_read = nullptr;
}

TEST_F(NumberPage, shows_the_first_and_the_last_line_with_all_four_digits)
{
    for (const auto &size : kSizes) {
        movie(size.size);
        for (const auto &[part, want] : {std::make_pair(0u, 0u), {VIDEO_LINE_PARTS - 1u, size.last}}) {
            screen.line = part;
            open();
            EXPECT_EQ(number(), want);
            for (const uint32_t digit : kDigits)
                EXPECT_LE((screen.numbers.at({digit, kDigitValue})), 9u);
            screen.canon_closes_it();
        }
    }
}

// ---- the arrows ----

TEST_F(NumberPage, without_touch_has_the_arrows_alone_nearer_to_each_digit)
{
    screen.touch = false;
    open();
    for (uint32_t digit = 0; digit < VIDEO_DIGITS; ++digit) {
        const uint32_t x = 224 + 74 * digit + 11;
        EXPECT_EQ(arrows(), (std::map<uint32_t, std::pair<uint32_t, uint32_t>>{{NUMBER_UP_ARROW, {x, 184}}, {NUMBER_DOWN_ARROW, {x, 282}}}));
        press({kRight});
    }
    for (int button = 0; button < 2; ++button) {
        EXPECT_TRUE(screen.hidden.count(NUMBER_UP_ARROW) && screen.hidden.count(NUMBER_DOWN_ARROW));
        press({kRight});
    }
    EXPECT_FALSE(screen.hidden.count(NUMBER_UP_ARROW) || screen.hidden.count(NUMBER_DOWN_ARROW));
}

TEST_F(NumberPage, has_its_arrows_at_the_digit_with_the_focus)
{
    open();
    for (uint32_t digit = 0; digit < VIDEO_DIGITS; ++digit) {
        const uint32_t x = 224 + 74 * digit;
        EXPECT_EQ(screen.focus, kDigits[digit]);
        EXPECT_EQ(arrows(), (std::map<uint32_t, std::pair<uint32_t, uint32_t>>{
                                     {NUMBER_UP_FIELD, {x - 61, 88}}, {NUMBER_UP_PATCH, {x - 19, 138}}, {NUMBER_UP_ARROW, {x + 11, 159}},
                                     {NUMBER_DOWN_FIELD, {x - 61, 280}}, {NUMBER_DOWN_PATCH, {x - 19, 286}}, {NUMBER_DOWN_ARROW, {x + 11, 307}}}));
        EXPECT_THAT(screen.hidden, IsEmpty());
        press({kRight});
    }
    for (const uint32_t button : {NUMBER_OK, NUMBER_CANCEL}) {
        EXPECT_EQ(screen.focus, button);
        for (uint32_t item = NUMBER_DOWN_FIELD; item <= NUMBER_UP_ARROW; ++item)
            EXPECT_TRUE(screen.hidden.count(item)) << item;
        press({kRight});
    }
    EXPECT_EQ(screen.focus, kDigits[0]);
    EXPECT_THAT(screen.hidden, IsEmpty());
}

// ---- keys ----

TEST_F(NumberPage, changes_the_digit_with_the_focus)
{
    open();
    press({kUp});
    EXPECT_EQ(number(), 1079u);
    press({kRight, kDown, kDown});
    EXPECT_EQ(number(), 879u);
    press({kSet, kDialRight, kDialLeft, kDialLeft}); // SET goes on to the next digit
    EXPECT_EQ(number(), 869u);
    press({kRight, kDialLeft});
    EXPECT_EQ(number(), 868u);
    EXPECT_EQ(screen.draws, 10u); // once for each key
}

// The last digit: one line in HD and Full HD, two from 4K on
TEST_F(NumberPage, ends_at_the_first_and_at_the_last_line_of_each_movie_size)
{
    for (const auto &size : kSizes) {
        const uint32_t step = size.lines < 2160 ? 1 : 2;
        movie(size.size);
        screen.line = VIDEO_LINE_PARTS - 1u;
        open();
        press({kLeft, kLeft, kLeft, kUp}); // Cancel, OK, the last digit
        EXPECT_EQ(number(), size.last);
        press({kDown});
        EXPECT_EQ(number(), size.last - step);
        press({kUp});
        EXPECT_EQ(number(), size.last);
        for (int digit = 0; digit < 4; ++digit) { // no digit goes over the end
            press({kUp});
            EXPECT_LE(number(), size.last);
            press({kLeft});
        }
        screen.canon_closes_it();
        screen.line = 0;
        open();
        press({kLeft, kLeft, kLeft, kDown});
        EXPECT_EQ(number(), 0u);
        press({kUp});
        EXPECT_EQ(number(), step);
        press({kDown, kDown});
        EXPECT_EQ(number(), 0u);
        screen.canon_closes_it();
    }
}

TEST_F(NumberPage, knows_all_keys_for_a_direction)
{
    open();
    press({kRight, kRight, kRight});
    for (const uint32_t key : {0x80E, 0x815, 0x826, 0x81C, 0x81E, 0x820, 0x825}) { // cross keys, joystick, another button; dials, the last one is the main dial
        const uint32_t before = number();
        press({key});
        EXPECT_EQ(number(), before + 1) << std::hex << key;
    }
    for (const uint32_t key : {0x810, 0x817, 0x82A, 0x81D, 0x81F, 0x821, 0x824}) {
        const uint32_t before = number();
        press({key});
        EXPECT_EQ(number(), before - 1) << std::hex << key;
    }
    for (const uint32_t key : {0x80A, 0x819, 0x828, 0x816}) { // to the right; and the pressed joystick
        press({key});
        EXPECT_EQ(screen.focus, static_cast<uint32_t>(NUMBER_OK)) << std::hex << key;
        press({kLeft});
    }
    for (const uint32_t key : {0x80C, 0x813, 0x82C}) {
        press({key});
        EXPECT_EQ(screen.focus, kDigits[2]) << std::hex << key;
        press({kRight});
    }
}

TEST_F(NumberPage, goes_on_with_a_dial_on_a_button)
{
    open();
    press({kLeft});
    EXPECT_EQ(screen.focus, static_cast<uint32_t>(NUMBER_CANCEL));
    press({kDialLeft});
    EXPECT_EQ(screen.focus, static_cast<uint32_t>(NUMBER_OK));
    press({kUp, kDown}); // nothing to change there
    EXPECT_EQ(number(), 540u);
    press({kDialRight, kDialRight});
    EXPECT_EQ(screen.focus, kDigits[0]);
}

TEST_F(NumberPage, takes_each_dial_as_a_step_on_a_button)
{
    open();
    press({kLeft}); // Cancel, and OK is at its left
    const std::pair<uint32_t, uint32_t> dials[] = {{0x81D, 0x81C}, {0x81F, 0x81E}, {0x821, 0x820}, {0x824, 0x825}}; // back, on; the main dial counts the other way round
    for (const auto &[dial, on] : dials) {
        press({dial});
        EXPECT_EQ(screen.focus, static_cast<uint32_t>(NUMBER_OK)) << std::hex << dial;
        press({on});
        EXPECT_EQ(screen.focus, static_cast<uint32_t>(NUMBER_CANCEL)) << std::hex << dial;
    }
    press({kUp, kDown});
    EXPECT_EQ(number(), 540u);
}

TEST_F(NumberPage, leaves_all_else_to_canon)
{
    open();
    for (const uint32_t event : {0x000u, 0x001u, 0x007u, 0x00Cu, 0x016u, 0x800u, 0x804u, 0x805u, 0x809u, 0x80Bu, 0x80Du, 0x80Fu, 0x811u, 0x812u, 0x814u,
                                 0x818u, 0x81Au, 0x81Bu, 0x822u, 0x823u, 0x827u, 0x829u, 0x82Bu, 0x82Du, 0x83Bu, 0x83Du, 0x10400001u, 0xFFFFFFFFu})
        EXPECT_EQ(screen.event(event), kNotOurs) << std::hex << event;
    EXPECT_EQ(number(), 540u);
    EXPECT_TRUE(screen.there);
}

TEST_F(NumberPage, leaves_a_finger_on_any_other_item_to_canon)
{
    open();
    EXPECT_CALL(screen, finger).Times(0);
    EXPECT_CALL(screen, arrow).Times(0);
    const std::set<uint32_t> ours = {kFields[0], kFields[1], kFields[2], kFields[3], NUMBER_OK, NUMBER_CANCEL, NUMBER_UP_FIELD, NUMBER_DOWN_FIELD};
    for (uint32_t item = 0; item < 40; ++item)
        if (!ours.count(item)) {
            EXPECT_EQ(screen.event(item, 1, 1), kNotOurs) << item;
        }
}

TEST_F(NumberPage, that_is_closed_does_nothing_more)
{
    open();
    press({kUp});
    screen.canon_closes_it(); // as MENU does
    for (const uint32_t event : {kUp, kSet, uint32_t{NUMBER_OK}})
        EXPECT_EQ(screen.event(event, 1, 1), kNotOurs);
    EXPECT_EQ(screen.chosen, 0u);
}

// ---- OK and Cancel ----

TEST_F(NumberPage, keeps_the_number_with_ok_only)
{
    struct { std::vector<uint32_t> keys; uint32_t want; } const ways[] = {
        {{kLeft, kLeft, kSet}, 1079}, {{uint32_t{NUMBER_OK}}, 1079}, {{kLeft, kSet}, 540}, {{uint32_t{NUMBER_CANCEL}}, 540}};
    for (const auto &way : ways) {
        screen.line = VIDEO_LINE_MIDDLE;
        open();
        press({kUp});
        screen.steps.clear();
        for (const uint32_t key : way.keys)
            press({key});
        screen.steps.erase(std::remove(screen.steps.begin(), screen.steps.end(), "focus"), screen.steps.end());
        EXPECT_THAT(screen.steps, ElementsAre("lock", "hold", "remove", "unlock", "resume")); // the last one has no effect inside the lock
        EXPECT_FALSE(screen.there);
        EXPECT_EQ(line(), way.want);
    }
}

TEST_F(NumberPage, keeps_the_exact_place_of_a_line_that_was_not_changed)
{
    screen.line = 32800; // between two lines of a Full HD movie
    open();
    press({uint32_t{NUMBER_OK}});
    EXPECT_EQ(screen.line, 32800u);
    EXPECT_EQ(screen.chosen, 0u);
}

// ---- fingers ----

class Finger : public NumberPage {
protected:
    enum { kTapped = 1, kTakeFocus = 2, kNothing = 0, kArrowPressed = 1, kArrowFree = 4, kArrowRepeats = 6 }; // what Canon's functions answer
    void SetUp() override
    {
        NumberPage::SetUp();
        open();
    }
    void touch(uint32_t item, uint32_t action = 1) { ASSERT_EQ(screen.event(item, action, 1), kUsed); }
    std::vector<uint32_t> looks() { return {screen.looks[NUMBER_UP_PATCH], screen.looks[NUMBER_DOWN_PATCH]}; }
};

TEST_F(Finger, on_a_digit_gives_it_the_focus)
{
    uint32_t before = kFields[0];
    for (const uint32_t digit : {1, 3, 0, 2}) {
        EXPECT_CALL(screen, finger(NumberScreen::kDigitFunction, before, kFields[digit], 1)).WillOnce(Return(kTakeFocus));
        touch(kFields[digit]);
        EXPECT_EQ(screen.focus, kDigits[digit]);
        before = kFields[digit];
    }
    EXPECT_CALL(screen, finger(_, before, kFields[0], 2)).WillOnce(Return(kNothing));
    touch(kFields[0], 2);
    EXPECT_EQ(screen.focus, kDigits[2]);
}

TEST_F(Finger, on_an_arrow_changes_the_digit_at_once_and_again_while_it_is_held)
{
    EXPECT_THAT(looks(), ElementsAre(1, 1));
    EXPECT_CALL(screen, arrow(NumberScreen::kArrowFunction, 1)).WillRepeatedly(Return(kArrowPressed));
    EXPECT_CALL(screen, arrow(NumberScreen::kArrowFunction, 0x40)).WillRepeatedly(Return(kArrowRepeats));
    EXPECT_CALL(screen, arrow(NumberScreen::kArrowFunction, 2)).WillRepeatedly(Return(kArrowFree));
    EXPECT_CALL(screen, arrow(NumberScreen::kArrowFunction, 0x10)).WillRepeatedly(Return(kNothing));
    press({kRight, kRight, kRight});
    touch(NUMBER_UP_FIELD);
    EXPECT_EQ(number(), 541u);
    EXPECT_THAT(looks(), ElementsAre(0, 1));
    for (const uint32_t action : {0x40, 0x40, 0x10})
        touch(NUMBER_UP_FIELD, action);
    EXPECT_EQ(number(), 543u);
    EXPECT_THAT(looks(), ElementsAre(0, 1));
    touch(NUMBER_UP_FIELD, 2);
    EXPECT_THAT(looks(), ElementsAre(1, 1));
    touch(NUMBER_DOWN_FIELD);
    EXPECT_EQ(number(), 542u);
    EXPECT_THAT(looks(), ElementsAre(1, 0));
    press({kRight}); // a key takes the focus to OK while the finger is still there: no digit, no change
    touch(NUMBER_DOWN_FIELD, 0x40);
    EXPECT_EQ(number(), 542u);
}

TEST_F(Finger, with_an_answer_that_nobody_knows_changes_nothing)
{
    for (const uint32_t answer : {2u, 3u, 5u, 7u, 0xFFFFFFFFu}) {
        const uint32_t draws = screen.draws;
        EXPECT_CALL(screen, arrow).WillOnce(Return(answer));
        touch(NUMBER_UP_FIELD);
        EXPECT_THAT(looks(), ElementsAre(1, 1)) << answer;
        EXPECT_EQ(screen.draws, draws + 1);
    }
    for (const uint32_t answer : {0u, 1u, 3u, 0xFFFFFFFFu}) {
        EXPECT_CALL(screen, finger).WillOnce(Return(answer));
        touch(kFields[2]);
        EXPECT_EQ(screen.focus, kDigits[0]) << answer;
    }
    for (const uint32_t answer : {0u, 2u, 3u, 0xFFFFFFFFu}) {
        EXPECT_CALL(screen, finger).WillOnce(Return(answer));
        touch(NUMBER_OK);
        EXPECT_TRUE(screen.there) << answer;
    }
    EXPECT_EQ(number(), 540u);
}

TEST_F(Finger, on_a_button_works_when_it_is_tapped)
{
    press({kUp});
    EXPECT_CALL(screen, finger(NumberScreen::kButtonFunction, kFields[0], NUMBER_OK, 1)).WillOnce(Return(2)); // pressed, and that is no focus here
    touch(NUMBER_OK);
    EXPECT_EQ(screen.focus, kDigits[0]);
    EXPECT_TRUE(screen.there);
    EXPECT_CALL(screen, finger(NumberScreen::kButtonFunction, kFields[0], NUMBER_OK, 2)).WillOnce(Return(kTapped));
    touch(NUMBER_OK, 2);
    EXPECT_FALSE(screen.there);
    EXPECT_EQ(line(), 1079u);

    open();
    press({kDown});
    EXPECT_CALL(screen, finger(NumberScreen::kButtonFunction, kFields[0], NUMBER_CANCEL, 2)).WillOnce(Return(kTapped));
    touch(NUMBER_CANCEL, 2);
    EXPECT_FALSE(screen.there);
    EXPECT_EQ(line(), 1079u);
}

TEST_F(Finger, on_an_arrow_or_a_digit_is_no_key)
{
    for (const uint32_t item : {kFields[1], uint32_t{NUMBER_UP_FIELD}, uint32_t{NUMBER_DOWN_FIELD}})
        EXPECT_EQ(screen.event(item, 0, 0), kUsed);
    EXPECT_EQ(number(), 540u);
    EXPECT_EQ(screen.focus, kDigits[0]);
}

TEST_F(Finger, without_a_function_of_canon_s_calls_nothing)
{
    EXPECT_CALL(screen, finger).Times(0);
    EXPECT_CALL(screen, arrow).Times(0);
    for (const uint32_t function : {0u, 0xE0C00010u, 0x1001u, 0xDFFFFFFFu, 0xE0000000u}) {
        for (auto &state : video_number_state.touch)
            state[5] = function;
        for (const uint32_t item : {kFields[1], uint32_t{NUMBER_UP_FIELD}, uint32_t{NUMBER_OK}})
            touch(item);
    }
    EXPECT_TRUE(screen.there);
}

#ifdef R5_MARKERS
/* ---- sizes and places of the markers ---- */
class MarkerNumber : public NumberPage {
protected:
    void SetUp() override
    {
        NumberPage::SetUp();
        video_settings_state = {};
        video_marker_state = {};
    }
    std::string sign() const { return screen.texts.at(NUMBER_SIGN); }
    using Place = std::pair<uint32_t, uint32_t>;
};

TEST_F(MarkerNumber, says_its_name_and_its_range)
{
    const struct { uint32_t number; const char *title, *range, *sign; uint32_t digits, first_digit; Place place; } pages[] = {
        {VIDEO_MARKER_WIDE, "Custom Ratio W", "0.01~9.99", ".", 100, 0, {348, 220}},
        {VIDEO_MARKER_WIDTH, "Width", "2~2048", "", 100, 2, {200, 220}},
        {VIDEO_MARKER_MAGNIFICATION, "Magnification (%)", "50~150", "", 95, 0, {200, 220}},
        {VIDEO_MARKER_X, "Horizontal", "-1024~1024", "", 0, 1, {200, 220}},
        {VIDEO_MARKER_Y + 2 * VIDEO_MARKER_OF_USER, "Vertical", "-540~540", "", 0, 0, {200, 220}},
        {VIDEO_MARKER_HEIGHT + 2 * VIDEO_MARKER_OF_USER, "Height", "2~1080", "", 1000, 1, {200, 220}}};
    for (const auto &page : pages) {
        SCOPED_TRACE(page.title);
        open(page.number, page.title);
        EXPECT_EQ(screen.title, page.title);
        EXPECT_EQ(screen.texts[NUMBER_RANGE], std::string("Available Range : ") + page.range);
        EXPECT_EQ(number(), page.digits);
        EXPECT_EQ(sign(), page.sign);
        EXPECT_EQ(screen.places[NUMBER_SIGN], page.place);
        EXPECT_EQ((screen.numbers[{kDigits[0], kDigitHighest}]), page.first_digit);
        screen.canon_closes_it();
    }
}

TEST_F(MarkerNumber, shows_the_sign_of_the_number)
{
    open(VIDEO_MARKER_X, "Horizontal");
    press({kRight, kDown});
    EXPECT_EQ(std::make_pair(sign(), number()), std::make_pair(std::string("-"), 100u));
    press({kRight, kUp, kUp});
    EXPECT_EQ(std::make_pair(sign(), number()), std::make_pair(std::string("-"), 80u));
    press({kLeft, kUp});
    EXPECT_EQ(std::make_pair(sign(), number()), std::make_pair(std::string(""), 20u));
}

TEST_F(MarkerNumber, is_kept_with_ok_only_and_alone)
{
    const uint32_t of = VIDEO_MARKER_X + VIDEO_MARKER_OF_USER;
    for (const uint32_t button : {uint32_t{NUMBER_CANCEL}, uint32_t{NUMBER_OK}}) {
        open(of, "Horizontal");
        press({kDown, button});
        EXPECT_FALSE(screen.there);
        for (uint32_t n = 0; n < VIDEO_MARKER_NUMBERS; ++n)
            EXPECT_EQ(video_marker_state.menu[n] != 0, n == of && button == NUMBER_OK) << n;
        EXPECT_EQ(video_marker_chosen(of), button == NUMBER_OK ? -1000 : 0);
    }
    EXPECT_EQ(screen.chosen, 0u) << "the line of the picture stays";
}
#endif

} // namespace
