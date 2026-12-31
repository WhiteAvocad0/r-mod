/* SPDX-License-Identifier: GPL-2.0-or-later */
/* The camera for the framing lines, as a gmock object behind markers_api: its memory, whether the boot checks passed, and the choice of the menu. One
 * file of a test program includes it. */
#ifndef VIDEO_TOOLS_MARKERS_CANON_H
#define VIDEO_TOOLS_MARKERS_CANON_H
#include "support/canon_memory.h"

extern "C" {
#include "markers.h"
}

class Camera {
public:
    MOCK_METHOD(unsigned, active, ());
    MOCK_METHOD(uint32_t, choice, ());
    Camera()
    {
        now = this;
        ON_CALL(*this, active).WillByDefault(::testing::Return(1u));
        ON_CALL(*this, choice).WillByDefault(::testing::Return(+VIDEO_ON_WORD));
    }
    static constexpr uint32_t VIDEO_ON_WORD = 0x111u;
    static inline Camera *now = nullptr;
};

extern "C" const struct markers_api markers_api = {
    [](uint32_t address) { return canon_memory().read(address); },
    [](uint32_t address, uint32_t value) { canon_memory().write(address, value); },
    [] { return Camera::now->active(); },
};
#endif
