/* SPDX-License-Identifier: GPL-2.0-or-later */
/* The diagram with all its files together: the look at the camera, the question of the hook, the drivers of the unit and of its layer, and scopes.c over them.
 * Below them stands a small camera whose unit stops it, as the real one does, at a call that must not be: for a closed unit, without the right to write
 * into the memory, into the map on the screen, or with a map that is not finished. Canon does its worst at each single moment of the way.
 * Built for an image without the menu and for one with it.
 * Real: the seven files named above, with the menu also scopes_look.c, scopes_trace.c and video_line.c. Mocks: Canon's functions and memory, with the small
 * camera behind them (support/scopes_canon.h). Limits: every single call and every read on the way, before and after which Canon can act; each word of
 * Canon's wrong for ever and right again. */
#include "support/scopes_canon.h"

#include <algorithm>
#include <cstring>
#ifdef R5_VIDEO_MENU
#include "support/chosen_settings.h"
#endif

extern "C" {
#include "scopes_trace.h"
#include "video_menu.h"
}
struct video_choice_state video_choice_state;

using ::testing::_;
using ::testing::ElementsAre;
using ::testing::NiceMock;
using ::testing::Return;

namespace {

constexpr uint32_t PARAMETERS = 0x40000u, WAITS = PARAMETERS + 0x5Cu, SETTINGS = 0x20000u, MODE = SETTINGS + 0x1F8u, MOVIE = 0x14u;
constexpr uint32_t UNIT = CANON_LIVE_UNITS + 8u, UNIT_OPEN = 1u << 25, JOINED = CANON_LIVE_UNITS + 0x58u, RIGHT = 0x00010100u;
constexpr uint32_t NOWHERE = 0u, FIRST_MAP = 0x6A000u, MAP_STEP = 0x1E000u, LAYER = 998u, ITS_BIT = 0x20u, UNIT_CORE = 1u;

using Change = std::function<void()>;

class Camera {
public:
    Camera()
    {
        canon_memory().clear();
        scopes_state = {};
        scopes_opening = {};
        video_choice_state = {};
#ifdef R5_VIDEO_MENU
        chosen = ChosenSettings();
        video_settings_state = {};
        scopes_trace_state = {};
        chosen.value[VIDEO_SET_SCOPE_FINDER] = VIDEO_OFF;
#endif
        choose(SCOPES_WAVEFORM);
        CanonMemory &m = canon_memory();
        m[CANON_GUI_SETTINGS] = SETTINGS;
        m[MODE] = MOVIE;
        m[CANON_LIVE_VIEW_MAGNIFICATION] = m[CANON_MEMORY_CONFIG] = 1u;
        m[CANON_WAVEFORM_MEMORY_RIGHT] = RIGHT;
        m[CANON_LIVE_PARAMETERS] = PARAMETERS;
        m[CANON_LIVE_TRIGGER] = CANON_LIVE_TRIGGER_REGISTER;
        m[CANON_INFO_PAGES] = 1u;
        m[CANON_INFO_PAGES + 4u] = 7u;
        for (const uint32_t user : {3u, 4u, 8u, 9u})
            m[CANON_UNIT_USERS + 4u * user] = 1u;
        m[PARAMETERS + 0x10u] = 0x57u;
        m[PARAMETERS + 0x14u] = m[PARAMETERS + 0x3Cu] = 13u;
        m[PARAMETERS + 0x1Cu] = 3u;
        size(2048u, 1080u);
        m.before_read = [this](uint32_t address) {
            if (address == CANON_LIVE_UNITS || address >= 0x1000u)
                moment();
        };
        m.before_write = [this](uint32_t address, uint32_t) {
            EXPECT_EQ(address, WAITS);
            EXPECT_TRUE(alone()) << "Canon may come between the question and the write";
        };
        behave();
    }

    /* ---- Canon ---- */
    static uint32_t &word(uint32_t address) { return canon_memory()[address]; }
    static void size(uint32_t width, uint32_t height)
    {
        word(CANON_LIVE_PICTURE_SIZE + 8u) = width;
        word(CANON_LIVE_PICTURE_SIZE + 16u + 8u) = height;
    }
    static void choose(uint32_t scope) { video_choice_state.choice = VIDEO_CHOSEN | scope; }
    /* A live view begins; the hook asks. The first setting of the unit takes two pictures */
    uint32_t open()
    {
        close();
        const uint32_t before = std::exchange(core, UNIT_CORE); /* Canon's own task asks */
        const uint32_t may = scopes_may_open(PARAMETERS, 0u, 1u);
        core = before;
        if (may) {
            word(WAITS) = 1u;
            word(UNIT) = UNIT_OPEN;
            word(JOINED) = 1u << 4;
            word(CANON_WAVEFORM_INPUT) = 1u;
            first = 2u;
        }
        return may;
    }
    void close()
    {
        word(WAITS) = word(UNIT) = word(JOINED) = word(CANON_WAVEFORM_INPUT) = 0u;
        address = at_work = NOWHERE;
        done = nullptr; /* each opening has to be told anew who counts the maps */
    }
    /* "change" comes at the so-manieth time from now on that our code looks into the memory or calls the unit */
    void at_moment(uint32_t n, const Change &what)
    {
        left = n;
        change = what;
    }
    bool has_come() const { return !change; }

    void run(uint32_t ticks = 1u)
    {
        while (ticks--) {
            if (++tick % 2u == 0u && pictures_run)
                picture();
            if (counts && at_work != NOWHERE)
                counts(memory_of(at_work));
            scopes_step();
            EXPECT_TRUE(at_home()) << "the worker stays on core 0, with the interrupts on";
        }
    }
    bool on_the_screen() const { return scopes_state.state == SCOPES_COUNTING && on_screen[display] != NOWHERE && !muted[display]; }
    /* And it was counted in this live view, not in the one before */
    bool seen() const { return on_the_screen() && of_opening == scopes_opening.given; }
    /* How many ticks until the diagram is there, at most so many */
    uint32_t until_seen(uint32_t most)
    {
        uint32_t n = 0u;
        while (n < most && !seen()) {
            run();
            ++n;
        }
        EXPECT_TRUE(seen()) << "state " << scopes_state.state << " why " << scopes_state.why;
        return n;
    }
    void start()
    {
        run();
        ASSERT_EQ(open(), 1u) << scopes_opening.refused;
        until_seen(40u);
    }

    NiceMock<WaveformUnit> unit;
    std::vector<std::string> calls;
    /* What the unit counts into the map at work. Without it the maps stay as they are */
    std::function<void(uint32_t *map)> counts;
    static uint32_t *memory_of(uint32_t map) { return waveform_maps[(map - FIRST_MAP) / MAP_STEP]; }
    bool pictures_run = true, maps_run = true, layer_refuses = false;
    bool core_refuses = false; /* Canon's function leaves the worker where it is */
    bool at_home() const { return core == 0u && !quiet; }
    uint32_t display = 0u; /* of the last map */
    uint32_t on_screen[2] = {NOWHERE, NOWHERE};
    bool muted[2] = {false, false};
    uint32_t cells = 512u;
    uint32_t shows = 0u, stops = 0u; /* how often a map came to the screen, and how often the unit was told to stop */

    /* A call for the unit. The question and the call are one piece, in which Canon can do nothing */
    void call_unit(const char *name)
    {
        calls.emplace_back(name);
        EXPECT_TRUE(alone()) << name << ": Canon can close the unit right before this call";
        EXPECT_EQ(word(UNIT), UNIT_OPEN) << name << ": the unit is closed, and Canon stops the camera";
        EXPECT_EQ(scopes_state.opening, scopes_opening.given) << name << ": meant for the live view before";
    }

private:
    std::map<uint32_t, uint32_t> counted_in; /* the live view in which a map was finished last */
    uint32_t of_opening = 0u;                /* the one of the map on the screen */
    uint32_t tick = 0u, first = 0u, left = 0u;
    uint32_t address = NOWHERE, at_work = NOWHERE; /* the map for the next picture, and the one that is written now */
    uint32_t core = 0u; /* of the worker, or of Canon's task while the hook is asked */
    bool quiet = false;
    Change change;
    void (*done)(uint32_t) = nullptr;

    /* Canon opens and closes the unit on this core, so it cannot while our code is there with the interrupts off */
    bool alone() const { return core == UNIT_CORE && quiet; }
    void moment()
    {
        if (change && !alone() && --left == 0u) {
            const Change now = std::exchange(change, nullptr);
            now();
        }
    }
    /* The end of one picture and the start of the next */
    void picture()
    {
        word(CANON_LIVE_UNITS) = (word(CANON_LIVE_UNITS) + 1u) % 3u;
        if (first && !--first)
            word(JOINED) = word(CANON_WAVEFORM_INPUT) = 0u;
        if (at_work != NOWHERE && maps_run) {
            counted_in[at_work] = scopes_opening.given;
            if (done)
                done(0u);
        }
        at_work = address;
    }
    void start_map(const Words &map)
    {
        call_unit("start");
        address = map[2];
        if (address == NOWHERE) {
            ++stops;
            return;
        }
        EXPECT_TRUE(word(CANON_WAVEFORM_MEMORY_RIGHT) == RIGHT && word(CANON_MEMORY_CONFIG) == 1u) << "no right to write: Canon stops the camera";
        EXPECT_EQ(map[0], cells);
        EXPECT_TRUE(address >= FIRST_MAP && (address - FIRST_MAP) % MAP_STEP == 0u && (address - FIRST_MAP) / MAP_STEP < SCOPES_MAPS);
        for (uint32_t d = 0u; d < 2u; ++d)
            EXPECT_TRUE(address != on_screen[d] || muted[d]) << "the map on the screen is written";
    }
    int show_map(const Words &layer)
    {
        calls.emplace_back("show");
        if (!layer_refuses) {
            EXPECT_NE(layer[2], at_work) << "a map is shown before its last picture has ended";
            display = layer[0];
            on_screen[display & 1u] = layer[2];
            of_opening = counted_in[layer[2]];
            ++shows;
        }
        moment();
        return layer_refuses;
    }
    uint32_t mute(const char *name, uint32_t which, bool on, uint32_t who, uint32_t layers)
    {
        calls.emplace_back(name);
        EXPECT_EQ(who, LAYER);
        EXPECT_EQ(layers, ITS_BIT);
        muted[which] = on;
        moment();
        return 0u;
    }
    void behave()
    {
        ON_CALL(unit, active).WillByDefault(Return(1u));
        ON_CALL(unit, core).WillByDefault([this] { return core; });
        ON_CALL(unit, to_core).WillByDefault([this](uint32_t to) {
            EXPECT_FALSE(quiet) << "Canon's function stops the camera with the interrupts off";
            moment();
            core = core_refuses ? core : to;
        });
        ON_CALL(unit, quiet).WillByDefault([this] {
            moment();
            return std::exchange(quiet, true) ? 1u : 0u;
        });
        ON_CALL(unit, loud).WillByDefault([this](uint32_t before) {
            quiet = before;
            moment();
        });
        ON_CALL(unit, on_done).WillByDefault([this](void (*receiver)(uint32_t), uint32_t) {
            call_unit("on_done");
            done = receiver;
        });
        ON_CALL(unit, area).WillByDefault([this](const Words &) { call_unit("area"); });
        ON_CALL(unit, levels).WillByDefault([this](const Words &) { call_unit("levels"); });
        ON_CALL(unit, matrix).WillByDefault([this](uint32_t, const Words &) { call_unit("matrix"); });
        ON_CALL(unit, spot).WillByDefault([this](uint32_t, const uint32_t *) { call_unit("spot"); });
        ON_CALL(unit, line).WillByDefault([this](uint32_t) { call_unit("line"); });
        ON_CALL(unit, start).WillByDefault([this](const Words &map) { start_map(map); });
        ON_CALL(unit, colour).WillByDefault([this](const Words &) {
            calls.emplace_back("colour");
            moment();
            return 0;
        });
        ON_CALL(unit, opacity).WillByDefault([this](uint32_t, uint32_t) {
            calls.emplace_back("opacity");
            moment();
            return 0;
        });
        ON_CALL(unit, show).WillByDefault([this](const Words &layer) { return show_map(layer); });
        ON_CALL(unit, hide).WillByDefault([this](uint32_t who, uint32_t layers, uint32_t, uint32_t) { return mute("hide", 0u, true, who, layers); });
        ON_CALL(unit, unhide).WillByDefault([this](uint32_t who, uint32_t layers, uint32_t, uint32_t) { return mute("unhide", 0u, false, who, layers); });
#ifdef R5_VIDEO_MENU
        ON_CALL(unit, finder_hide).WillByDefault([this](uint32_t who, uint32_t layers, uint32_t, uint32_t) { return mute("finder_hide", 1u, true, who, layers); });
        ON_CALL(unit, finder_unhide).WillByDefault([this](uint32_t who, uint32_t layers, uint32_t, uint32_t) {
            return mute("finder_unhide", 1u, false, who, layers);
        });
#endif
    }
};

/* What Canon can do at any moment, and what makes it good again */
struct Event {
    const char *name;
    std::function<void(Camera &)> comes, repaired;
};
void PrintTo(const Event &event, std::ostream *out) { *out << event.name; }
const Event events[] = {
    {"TheUnitIsClosed", [](Camera &c) { c.close(); }, [](Camera &c) { c.open(); }},
    {"AnotherLiveView", [](Camera &c) { c.open(); }, [](Camera &) {}},
    {"ALiveViewWithoutTheUnit",
     [](Camera &c) {
         c.word(CANON_JOB_STATE_MAIN) = 1u;
         EXPECT_EQ(c.open(), 0u);
     },
     [](Camera &c) {
         c.word(CANON_JOB_STATE_MAIN) = 0u;
         c.open();
     }},
    {"TheRightToWriteGoes", [](Camera &c) { c.word(CANON_WAVEFORM_MEMORY_RIGHT) = 0u; }, [](Camera &c) { c.word(CANON_WAVEFORM_MEMORY_RIGHT) = RIGHT; }},
    {"AnotherMemoryConfiguration", [](Camera &c) { c.word(CANON_MEMORY_CONFIG) = 2u; }, [](Camera &c) { c.word(CANON_MEMORY_CONFIG) = 1u; }},
    {"AnotherSize", [](Camera &c) { c.size(4096u, 2160u); }, [](Camera &) {}},
    {"OtherParameters", [](Camera &c) { c.word(CANON_LIVE_PARAMETERS) = 0x50000u; }, [](Camera &c) { c.word(CANON_LIVE_PARAMETERS) = PARAMETERS; }},
    {"AMenu", [](Camera &c) { c.word(CANON_GUI_MODE) = 1u; }, [](Camera &c) { c.word(CANON_GUI_MODE) = 0u; }},
};

class ScopesCamera : public ::testing::Test {
protected:
    void SetUp() override { again(); }
    void again()
    {
        cam.reset();
        cam = std::make_unique<Camera>();
    }
    std::unique_ptr<Camera> cam;
};
class ScopesCameraAtEachMoment : public ScopesCamera, public ::testing::WithParamInterface<Event> {
protected:
    /* The camera of a test at each of its moments, until the way of so many ticks is shorter than the moment. "begin" brings it to the place where the
     * moments count, and "reached" says whether the way without the event led to what the test is about */
    void at_each_moment(uint32_t ticks, const std::function<void()> &begin, const std::function<bool()> &reached)
    {
        const Event &event = GetParam();
        uint32_t n = 1u;
        for (;; ++n) {
            SCOPED_TRACE(::testing::Message() << "moment " << n);
            again();
            begin();
            cam->at_moment(n, [&] { event.comes(*cam); });
            cam->run(ticks);
            if (!cam->has_come()) {
                EXPECT_TRUE(reached()) << "the moments end too early";
                break;
            }
            if (cam->word(WAITS) == 0u && cam->word(UNIT)) {
                EXPECT_EQ(scopes_state.left, 1u) << "Canon's word is gone, and nobody knows that it was us";
            }
            event.repaired(*cam);
            cam->maps_run = true;
            cam->choose(SCOPES_WAVEFORM);
            cam->until_seen(700u);
            if (HasFailure())
                return;
        }
        EXPECT_GT(n, 20u) << "that were hardly all moments";
    }
};
INSTANTIATE_TEST_SUITE_P(Each, ScopesCameraAtEachMoment, ::testing::ValuesIn(events), [](const auto &info) { return std::string(info.param.name); });

TEST_F(ScopesCamera, FromTheOpeningToTheScreen)
{
    cam->start();
    ASSERT_GE(cam->calls.size(), 11u);
    EXPECT_THAT(std::vector<std::string>(cam->calls.begin(), cam->calls.begin() + 11),
                ElementsAre("on_done", "area", "levels", "matrix", "spot", "line", "start", "start", "colour", "opacity", "show"));
    EXPECT_EQ(cam->word(WAITS), 0u) << "Canon does not wait for the unit any more";
}

TEST_F(ScopesCamera, EachDiagramRunsWithoutAFault)
{
    cam->start();
    for (const uint32_t scope : {SCOPES_PARADE, SCOPES_VECTORSCOPE, SCOPES_WAVEFORM}) {
        const uint32_t kind = scope == SCOPES_PARADE ? 4u : scope == SCOPES_VECTORSCOPE ? 8u : 0u;
#ifdef R5_VIDEO_MENU
        chosen.value[VIDEO_SET_WAVEFORM_TYPE] = scope == SCOPES_PARADE ? VIDEO_TYPE_RGB : VIDEO_TYPE_LINE;
#endif
        EXPECT_CALL(cam->unit, area(_)).WillOnce([&](const Words &area) {
            EXPECT_EQ(area[6], kind);
            cam->cells = area[7];
            cam->call_unit("area");
        });
        cam->choose(scope);
        cam->run(500u);
        EXPECT_TRUE(cam->seen());
        EXPECT_EQ(scopes_state.tries, 0u);
        ::testing::Mock::VerifyAndClearExpectations(&cam->unit);
    }
}

TEST_F(ScopesCamera, SwitchedOffTheNextLiveViewHasNoUnit)
{
    cam->start();
    cam->choose(0u);
    cam->run(40u);
    EXPECT_TRUE(cam->muted[0]);
    EXPECT_EQ(cam->open(), 0u);
    cam->calls.clear();
    cam->run(500u);
    EXPECT_TRUE(cam->calls.empty());
    cam->choose(SCOPES_WAVEFORM);
    cam->start();
}

TEST_F(ScopesCamera, BeforeTheChoiceIsKnownTheUnitIsOpenedAndNothingShown)
{
    video_choice_state.choice = 0u; /* Canon opens the live view before the card is ready */
    cam->run();
    EXPECT_EQ(cam->open(), 1u);
    cam->run(100u);
    EXPECT_EQ(scopes_state.state, SCOPES_READY);
    EXPECT_EQ(cam->on_screen[0], NOWHERE);
    cam->choose(SCOPES_WAVEFORM);
    cam->until_seen(40u);
}

TEST_F(ScopesCamera, TheOldMapIsNotSeenForAMomentWhenTheDiagramComesBack)
{
    cam->start();
    cam->word(CANON_GUI_MODE) = 1u;
    cam->run(500u);
    EXPECT_TRUE(cam->muted[0]);
    cam->calls.clear();
    cam->word(CANON_GUI_MODE) = 0u;
    cam->until_seen(40u);
    ASSERT_FALSE(cam->calls.empty());
    EXPECT_EQ(cam->calls.back(), "unhide") << "behind the new map";
    EXPECT_EQ(cam->calls[cam->calls.size() - 2u], "show");
}

TEST_F(ScopesCamera, WhatIsWrongForEverKeepsTheDiagramAwayAndItComesBackAfterIt)
{
    const struct {
        const char *name;
        uint32_t why;
        std::function<void(Camera &)> breaks, repaired;
    } faults[] = {
        {"the right to write", SCOPES_NO_RIGHT, events[3].comes, events[3].repaired},
        {"another right", SCOPES_NO_RIGHT, [](Camera &c) { c.word(CANON_WAVEFORM_MEMORY_RIGHT) = 0x0200u; }, events[3].repaired},
        {"the memory configuration", SCOPES_NO_RIGHT, events[4].comes, events[4].repaired},
        {"the size", SCOPES_SIZE, [](Camera &c) { c.size(8192u, 4320u); }, [](Camera &c) { c.size(2048u, 1080u); }},
        {"no map is finished", SCOPES_NO_MAP, [](Camera &c) { c.maps_run = false; }, [](Camera &c) { c.maps_run = true; }},
        {"the layer refuses", SCOPES_NO_LAYER, [](Camera &c) { c.layer_refuses = true; }, [](Camera &c) { c.layer_refuses = false; }},
    };
    for (const auto &fault : faults) {
        SCOPED_TRACE(fault.name);
        again();
        cam->start();
        fault.breaks(*cam);
        cam->run(10u);
        for (int i = 0; i < 3000; ++i) { /* a minute */
            cam->run();
            ASSERT_FALSE(cam->seen());
            ASSERT_TRUE(cam->muted[0]);
            ASSERT_TRUE(scopes_state.why == SCOPES_FINE || scopes_state.why == fault.why) << scopes_state.why;
        }
        fault.repaired(*cam);
        cam->until_seen(600u);
        cam->run(500u);
        EXPECT_EQ(scopes_state.tries, 0u);
    }
}

/* Canon's function that binds the worker to a core has no effect, for a minute */
TEST_F(ScopesCamera, WithoutTheCoreOfTheUnitNoCallGoesToIt)
{
    std::vector<Words> rows;
    ON_CALL(cam->unit, log).WillByDefault([&](const Words &row) { rows.push_back(row); });
    cam->start();
    cam->core_refuses = true;
    cam->run();
    cam->calls.clear();
    for (int i = 0; i < 3000; ++i) {
        cam->run();
        ASSERT_TRUE(i < 60 || (!cam->seen() && cam->muted[0]));
    }
    for (const char *const call : {"on_done", "area", "levels", "matrix", "spot", "line", "start"})
        EXPECT_THAT(cam->calls, ::testing::Not(::testing::Contains(call)));
    EXPECT_GT(scopes_state.elsewhere, 10u);
    ASSERT_FALSE(rows.empty());
    EXPECT_EQ(rows.back()[6], 1u) << "the log says why";
    cam->core_refuses = false;
    cam->until_seen(600u);
}

TEST_F(ScopesCamera, AnUnknownWordOfCanonsIsNeverOverwritten)
{
    cam->run();
    cam->open();
    cam->word(WAITS) = 2u;
    cam->run(3000u);
    EXPECT_EQ(cam->word(WAITS), 2u);
    EXPECT_TRUE(canon_memory().written.empty());
    EXPECT_TRUE(cam->calls.empty());
    cam->word(WAITS) = 1u;
    cam->until_seen(600u);
}

TEST_F(ScopesCamera, ARunningDiagramWritesNoRowsAndANewLiveViewDoesNotGetTheFaultOfTheLastOne)
{
    std::vector<Words> rows;
    ON_CALL(cam->unit, log).WillByDefault([&](const Words &row) { rows.push_back(row); });
    cam->start();
    cam->run(100u);
    rows.clear();
    cam->run(3000u);
    EXPECT_TRUE(rows.empty());
    cam->word(CANON_WAVEFORM_MEMORY_RIGHT) = 0u;
    cam->run(60u);
    EXPECT_EQ(scopes_state.why, static_cast<uint32_t>(SCOPES_NO_RIGHT));
    cam->word(CANON_WAVEFORM_MEMORY_RIGHT) = RIGHT;
    rows.clear();
    cam->open();
    cam->run(500u);
    EXPECT_TRUE(cam->seen());
    for (const Words &row : rows)
        if (row[5] == scopes_opening.given) {
            EXPECT_EQ(row[1], static_cast<uint32_t>(SCOPES_FINE));
        }
}

/* ---- at each single moment ---- */
TEST_P(ScopesCameraAtEachMoment, OnTheWayToTheScreen)
{
    at_each_moment(
        24u,
        [this] {
            cam->run();
            cam->open();
        },
        [this] { return cam->seen(); });
}

TEST_P(ScopesCameraAtEachMoment, WhileTheDiagramRuns)
{
    uint32_t before = 0u;
    at_each_moment(
        4u,
        [&] {
            cam->start();
            before = cam->shows;
        },
        [&] { return cam->shows > before; });
}

TEST_P(ScopesCameraAtEachMoment, WhileTheUnitIsAboutToBeStopped)
{
    uint32_t before = 0u;
    for (const bool maps_stop : {false, true}) { /* another diagram, or no map for too long */
        SCOPED_TRACE(maps_stop ? "no map" : "another diagram");
        at_each_moment(
            maps_stop ? 12u : 4u,
            [&] {
                cam->start();
                cam->maps_run = !maps_stop;
                if (!maps_stop)
                    cam->choose(SCOPES_VECTORSCOPE);
                before = cam->stops;
            },
            [&] { return cam->stops > before; });
    }
}

#ifdef R5_VIDEO_MENU
/* ---- what the processor adds to a map ---- */
class ScopesCameraMaps : public ScopesCamera {
protected:
    void SetUp() override
    {
        ScopesCamera::SetUp();
        std::memset(waveform_maps, 0, sizeof waveform_maps);
    }
    /* The first cell of each new map has this count, and nothing else is in it */
    void light(uint32_t count)
    {
        cam->counts = [count](uint32_t *map) {
            std::fill_n(map, SCOPES_MAP_BYTES / 4u, 0u);
            map[0] = count << 2;
        };
    }
    const uint32_t *shown() const { return Camera::memory_of(cam->on_screen[0]); }
    uint32_t cell() const { return shown()[0] >> 2 & 0xFFu; }
    bool empty() const
    {
        return std::all_of(shown(), shown() + SCOPES_MAP_BYTES / 4u, [](uint32_t word) { return word == 0u; });
    }
    /* A setting that the user changes, as video_settings.c passes it on */
    static void change(uint32_t setting, uint32_t value)
    {
        chosen.value[setting] = value;
        ++video_settings_state.changes;
    }
};

TEST_F(ScopesCameraMaps, AttackMakesFewPointsBrighter)
{
    for (const auto &[attack, bright] : {std::pair<uint32_t, uint32_t>{2u, 129u}, {0u, 1u}}) {
        change(VIDEO_SET_WAVEFORM_SCALE, VIDEO_OFF);
        change(VIDEO_SET_TRACE_ATTACK, attack);
        light(1u);
        cam->start();
        cam->run(20u);
        EXPECT_EQ(cell(), bright);
        again();
    }
}

TEST_F(ScopesCameraMaps, ATraceFadesFromMapToMapAndNotIntoAnotherDiagram)
{
    change(VIDEO_SET_WAVEFORM_SCALE, VIDEO_OFF);
    change(VIDEO_SET_TRACE_PERSISTENCE, 1u);
    light(200u);
    cam->start();
    cam->run(20u);
    light(0u);
    std::vector<uint32_t> cells{cell()};
    for (int i = 0; i < 60; ++i) {
        cam->run();
        if (cell() != cells.back())
            cells.push_back(cell());
    }
    EXPECT_THAT(cells, ElementsAre(200u, 100u, 50u, 25u, 12u, 6u, 3u, 1u, 0u));
    light(200u);
    cam->run(20u);
    EXPECT_EQ(cell(), 200u);
    light(0u);
    change(VIDEO_SET_WAVEFORM_TYPE, VIDEO_TYPE_RGB);
    cam->choose(SCOPES_PARADE);
    cam->cells = 512u;
    cam->run(2u);
    cam->calls.clear();
    cam->until_seen(40u);
    EXPECT_EQ(cell(), 0u) << "the parade does not begin with the trace of the waveform";
}

TEST_F(ScopesCameraMaps, TheLinesCanBeSwitchedOffAndLeaveNoShadow)
{
    change(VIDEO_SET_TRACE_PERSISTENCE, 2u);
    light(0u);
    for (const uint32_t scale : {VIDEO_ON, VIDEO_OFF, VIDEO_ON, VIDEO_OFF}) {
        change(VIDEO_SET_WAVEFORM_SCALE, scale);
        cam->calls.empty() ? cam->start() : cam->run(60u);
        EXPECT_TRUE(cam->seen());
        EXPECT_EQ(empty(), scale == VIDEO_OFF);
    }
}

/* ---- two displays ---- */
TEST_F(ScopesCamera, FromOneDisplayToTheOther)
{
    chosen.value[VIDEO_SET_SCOPE_FINDER] = VIDEO_ON;
    cam->start();
    const struct {
        uint32_t display;
        std::vector<std::string> mutes;
    } ways[] = {{1u, {"hide"}}, {0u, {"finder_hide", "unhide"}}, {1u, {"hide", "finder_unhide"}}};
    for (const auto &way : ways) {
        cam->calls.clear();
        cam->word(CANON_DISPLAY_DEVICE) = cam->word(CANON_DISPLAY_OUTPUT) = way.display;
        cam->run(30u);
        EXPECT_TRUE(cam->seen());
        EXPECT_EQ(cam->display, way.display);
        std::vector<std::string> mutes;
        for (const std::string &name : cam->calls)
            if (name.find("hide") != std::string::npos)
                mutes.push_back(name);
        EXPECT_EQ(mutes, way.mutes);
    }
}

TEST_F(ScopesCamera, TheOtherDisplayAtEachMoment)
{
    for (const uint32_t finder : {VIDEO_ON, VIDEO_OFF})
        for (uint32_t n = 1u; n < 200u; ++n) {
            SCOPED_TRACE(n);
            again();
            chosen.value[VIDEO_SET_SCOPE_FINDER] = finder;
            cam->start();
            cam->at_moment(n, [this] { cam->word(CANON_DISPLAY_DEVICE) = cam->word(CANON_DISPLAY_OUTPUT) = 1u; });
            cam->run(30u);
            ASSERT_TRUE(cam->has_come());
            EXPECT_TRUE(cam->muted[0]);
            EXPECT_EQ(cam->on_screen[1] != NOWHERE, finder == VIDEO_ON) << "nothing is shown on a display where the diagram is off";
        }
}
#endif

} // namespace

extern "C" {
uint32_t video_choice(void) { return video_choice_state.choice; }
}
