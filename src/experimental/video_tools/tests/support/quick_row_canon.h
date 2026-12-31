/* SPDX-License-Identifier: GPL-2.0-or-later */

/* What the quick row needs from outside, as a gmock object behind quick_row_api: Canon's memory, whether the boot checks passed, Canon's log and the keys
 * that are given to Canon's GUI. One file of a test program includes it. */
#ifndef VIDEO_TOOLS_QUICK_ROW_CANON_H
#define VIDEO_TOOLS_QUICK_ROW_CANON_H
#include "support/canon_memory.h"

extern "C" {
#include "quick_row.h"
}

class CanonKeys {
public:
    MOCK_METHOD(unsigned, active, ());
    MOCK_METHOD(void, log, (uint32_t button, uint32_t look, uint32_t contact));
    MOCK_METHOD(void, post, (uint32_t event_class, uint32_t code, uint32_t zero, uint32_t one));
    MOCK_METHOD(void, handle, (const uint32_t *slot)); /* Canon's own function for an event of its GUI */
    CanonKeys()
    {
        now = this;
        ON_CALL(*this, active).WillByDefault(::testing::Return(1u));
    }
    ~CanonKeys() { now = nullptr; }
    static inline CanonKeys *now = nullptr;
};

extern "C" const struct quick_row_api quick_row_api = {
    [](uint32_t address) { return canon_memory().read(address); },
    [] { return CanonKeys::now->active(); },
    [](uint32_t button, uint32_t look, uint32_t contact) { CanonKeys::now->log(button, look, contact); },
    [](uint32_t event_class, uint32_t code, uint32_t zero, uint32_t one) { CanonKeys::now->post(event_class, code, zero, one); },
    [](const uint32_t *slot) { CanonKeys::now->handle(slot); },
};
#endif
