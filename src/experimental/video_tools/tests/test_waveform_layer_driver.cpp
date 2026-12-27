/* SPDX-License-Identifier: GPL-2.0-or-later */
/* The driver of the layer that shows the diagrams (waveform_layer_driver.c): the order of the calls, each refusal, and who is hidden on which display.
 * Built for an image without the menu and for one with it.
 * Real: waveform_layer_driver.c. Mocks: Canon's functions of the layer (support/scopes_canon.h) and the question whether the picture is still the same.
 * Limits: the first and the last map, the first refusal of each function, both displays, hiding twice. */
#include "support/scopes_canon.h"

extern "C" {
#include "waveform_driver.h"

struct scopes_state scopes_state;
}

using ::testing::InSequence;
using ::testing::Return;
using ::testing::StrictMock;

namespace {

constexpr uint32_t WHO = 998u, LAYER = 0x20u;

/* What differs between the images */
#ifdef R5_VIDEO_MENU
constexpr uint32_t OPACITY = 77u; /* the one of the plan */
uint32_t &hidden(uint32_t display) { return scopes_state.hidden[display]; }
uint32_t &last(uint32_t display) { return scopes_state.last[display]; }
#else
constexpr uint32_t OPACITY = SCOPES_OPACITY;
uint32_t &hidden(uint32_t) { return scopes_state.hidden; }
uint32_t &last(uint32_t) { return scopes_state.last; }
#endif

/* The functions of other files that this driver calls */
class Neighbours {
public:
    MOCK_METHOD(uint32_t, same_picture, ());
    Neighbours() { now = this; }
    static inline Neighbours *now = nullptr;
};

class WaveformLayerDriver : public ::testing::Test {
protected:
    void SetUp() override
    {
        canon_memory().clear();
        scopes_state = {};
        for (uint32_t i = 0u; i < 25u; ++i)
            scopes_state.plan.colour[i] = 100u + i;
        for (uint32_t i = 1u; i < 14u; ++i)
            scopes_state.plan.layer[i] = 200u + i;
#ifdef R5_VIDEO_MENU
        scopes_state.plan.opacity = OPACITY;
#endif
        scopes_state.scope = SCOPES_PARADE;
        EXPECT_CALL(other, same_picture).WillRepeatedly(Return(1u));
    }
    static Words layer_of(uint32_t map)
    {
        Words layer(scopes_state.plan.layer, scopes_state.plan.layer + 14);
        layer[2] = 0x6A000u + map * 0x1E000u;
        layer[3] = 2u;
        return layer;
    }
    static Words colours() { return Words(scopes_state.plan.colour, scopes_state.plan.colour + 25); }
    StrictMock<WaveformUnit> unit;
    StrictMock<Neighbours> other;
};

TEST_F(WaveformLayerDriver, TheFirstMapComesAfterItsColoursAndTheNextOnesAlone)
{
    scopes_state.trouble = SCOPES_FAULTY;
    InSequence order;
    EXPECT_CALL(unit, colour(colours())).WillOnce(Return(0));
    EXPECT_CALL(unit, opacity(0u, OPACITY)).WillOnce(Return(0));
    EXPECT_CALL(unit, show(layer_of(2u))).WillOnce(Return(0));
    EXPECT_EQ(waveform_layer_show(2u), 0u);
    EXPECT_EQ(scopes_state.shown, 1u);
    EXPECT_EQ(last(0u), 2u);
    EXPECT_EQ(scopes_state.trouble, 0u);
    EXPECT_CALL(unit, show(layer_of(3u))).WillOnce(Return(0));
    EXPECT_EQ(waveform_layer_show(3u), 0u);
    EXPECT_EQ(last(0u), 3u);
}

TEST_F(WaveformLayerDriver, EachMapIsShownFromItsOwnPlace)
{
    scopes_state.shown = 1u;
    for (uint32_t map = 0u; map < SCOPES_MAPS; ++map) {
        EXPECT_CALL(unit, show(layer_of(map))).WillOnce(Return(0));
        EXPECT_EQ(waveform_layer_show(map), 0u);
        EXPECT_EQ(last(0u), map);
    }
}

TEST_F(WaveformLayerDriver, ALayerThatWasHiddenComesBackBehindTheNewMap)
{
    scopes_state.shown = 1u;
    EXPECT_CALL(unit, hide(WHO, LAYER, 0u, 0u));
    waveform_layer_hide();
    EXPECT_EQ(scopes_state.shown, 0u);
    EXPECT_EQ(hidden(0u), 1u);
    waveform_layer_hide(); /* hidden already: Canon gets no second call, and it stays noted */
    EXPECT_EQ(hidden(0u), 1u);

    InSequence order;
    EXPECT_CALL(unit, colour).WillOnce(Return(0));
    EXPECT_CALL(unit, opacity).WillOnce(Return(0));
    EXPECT_CALL(unit, show).WillOnce(Return(0));
    EXPECT_CALL(unit, unhide(WHO, LAYER, 0u, 0u));
    EXPECT_EQ(waveform_layer_show(1u), 0u);
    EXPECT_EQ(hidden(0u), 0u);
}

TEST_F(WaveformLayerDriver, EachRefusalOfCanonsIsReportedAndChangesNothing)
{
    for (int error : {1, -1, INT32_MIN, INT32_MAX}) /* only 0 is no refusal */
        for (int refused = 0; refused < 3; ++refused) {
            hidden(0u) = 1u;
            InSequence order;
            EXPECT_CALL(unit, colour).WillOnce(Return(refused == 0 ? error : 0));
            if (refused > 0) {
                EXPECT_CALL(unit, opacity).WillOnce(Return(refused == 1 ? error : 0));
            }
            if (refused > 1) {
                EXPECT_CALL(unit, show).WillOnce(Return(error));
            }
            EXPECT_EQ(waveform_layer_show(1u), 1u) << refused << " " << error;
            EXPECT_EQ(scopes_state.shown, 0u);
            EXPECT_EQ(hidden(0u), 1u); /* so the layer stays hidden, and no old map is seen */
            EXPECT_EQ(last(0u), 0u);
            ::testing::Mock::VerifyAndClearExpectations(&unit);
        }
}

TEST_F(WaveformLayerDriver, AMapOfAnotherLiveViewIsNotShownAndThatIsNoFault)
{
    scopes_state.shown = 1u;
    scopes_state.trouble = SCOPES_FAULTY;
    EXPECT_CALL(other, same_picture).WillOnce(Return(0u));
    EXPECT_EQ(waveform_layer_show(1u), 0u);
    EXPECT_EQ(last(0u), 0u);
    EXPECT_EQ(scopes_state.trouble, static_cast<uint32_t>(SCOPES_FAULTY));
}

#ifdef R5_VIDEO_MENU
TEST_F(WaveformLayerDriver, TheViewfinderHasALayerOfItsOwn)
{
    scopes_state.plan.layer[0] = 1u;
    canon_memory()[CANON_DISPLAY_DEVICE] = 1u;
    scopes_state.shown = 1u;
    last(0u) = 2u;
    EXPECT_CALL(unit, finder_hide(WHO, LAYER, 0u, 0u));
    waveform_layer_hide();
    EXPECT_EQ(hidden(0u), 0u);
    EXPECT_EQ(hidden(1u), 1u);

    InSequence order;
    EXPECT_CALL(unit, colour).WillOnce(Return(0));
    EXPECT_CALL(unit, opacity(1u, OPACITY)).WillOnce(Return(0));
    EXPECT_CALL(unit, show(layer_of(3u))).WillOnce(Return(0));
    EXPECT_CALL(unit, finder_unhide(WHO, LAYER, 0u, 0u));
    EXPECT_EQ(waveform_layer_show(3u), 0u);
    EXPECT_EQ(last(0u), 2u);
    EXPECT_EQ(last(1u), 3u);
}

TEST_F(WaveformLayerDriver, NothingIsShownOnTheDisplayThatCanonHasLeft)
{
    scopes_state.shown = 1u;
    canon_memory()[CANON_DISPLAY_DEVICE] = 1u;
    EXPECT_EQ(waveform_layer_show(1u), 0u);
    canon_memory()[CANON_DISPLAY_DEVICE] = 0u;
    EXPECT_CALL(unit, show).WillOnce(Return(0));
    EXPECT_EQ(waveform_layer_show(1u), 0u);
    EXPECT_EQ(last(0u), 1u);
}
#endif

} // namespace

extern "C" {
uint32_t waveform_same_picture(void) { return Neighbours::now->same_picture(); }
}
