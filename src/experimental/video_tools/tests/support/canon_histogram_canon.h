/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Canon's dialog with its histogram for a test: the function behind canon_histogram_api as a gmock object. As Canon's, it may be called on Canon's own task
 * only, and only while the dialog is there. One file of a test program includes it. */
#ifndef VIDEO_TOOLS_HISTOGRAM_CANON_H
#define VIDEO_TOOLS_HISTOGRAM_CANON_H
#include "support/canon_memory.h"

extern "C" {
#include "canon_histogram.h"
}

class CanonsDialog {
public:
    static constexpr uint32_t WINDOW = 0x60000u, TAG = 0x44494C47u; /* the window of the dialog; how a dialog begins */
    MOCK_METHOD(void, show, (uint32_t on));
    CanonsDialog()
    {
        now = this;
        ON_CALL(*this, show).WillByDefault([this](uint32_t on) {
            EXPECT_TRUE(on_canons_task);
            EXPECT_EQ(canon_memory()[canon_memory()[CANON_HISTOGRAM_DIALOG]], +TAG) << "there is no dialog";
            canon_memory()[WINDOW + 4u] = on;
        });
    }
    ~CanonsDialog() { now = nullptr; }
    bool on_canons_task = false;
    static inline CanonsDialog *now = nullptr;
};

extern "C" const struct canon_histogram_api canon_histogram_api = {[](uint32_t on) { CanonsDialog::now->show(on); }};
#endif
