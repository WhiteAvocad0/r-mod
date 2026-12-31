/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Canon's functions for the objects on the layer of the AF frames, as a gmock object behind scopes_marks_api. One file of a test program includes it. */
#ifndef VIDEO_TOOLS_SCOPES_MARKS_CANON_H
#define VIDEO_TOOLS_SCOPES_MARKS_CANON_H
#include "support/canon_memory.h"

extern "C" {
#include "scopes_marks.h"
}

class FrameObjects {
public:
    MOCK_METHOD(uint32_t, make, (uint32_t kind));
    MOCK_METHOD(void, set, (uint32_t object, uint32_t property, uint32_t value));
    MOCK_METHOD(void, show, (uint32_t object, uint32_t visible));
    FrameObjects() { now = this; }
    static inline FrameObjects *now = nullptr;
};

extern "C" const struct scopes_marks_api scopes_marks_api = {
    [](uint32_t kind) { return FrameObjects::now->make(kind); },
    [](uint32_t object, uint32_t property, uint32_t value) { FrameObjects::now->set(object, property, value); },
    [](uint32_t object, uint32_t visible) { FrameObjects::now->show(object, visible); },
};
#endif
