/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Canon's window system for a test: the functions behind live_dialog_api as a gmock object. A timer that Canon has given is kept, so that a test decides when
 * Canon's task calls it, or that it never does. One file of a test program includes this one. */
#ifndef VIDEO_TOOLS_LIVE_DIALOG_CANON_H
#define VIDEO_TOOLS_LIVE_DIALOG_CANON_H
#include "support/canon_memory.h"

#include <deque>

extern "C" {
#include "live_dialog.h"
}

class WindowSystem {
public:
    MOCK_METHOD(void, log, (uint32_t number, uint32_t asked, uint32_t dialog, uint32_t why, uint32_t made));
    MOCK_METHOD(uint32_t, count, (uint32_t queue, uint32_t *messages));
    MOCK_METHOD(uint32_t, timer, (uint32_t ms, uint32_t request));
    MOCK_METHOD(uint32_t, create, (uint32_t zero, uint32_t zero_too, live_dialog_handler event, uint32_t number, uint32_t context));
    MOCK_METHOD(void, pass_keys, (uint32_t dialog, uint32_t zero));
    MOCK_METHOD(void, place, (uint32_t dialog, uint32_t display));
    MOCK_METHOD(void, show, (uint32_t dialog));
    MOCK_METHOD(void, draw, (uint32_t dialog));
    MOCK_METHOD(void, destroy, (uint32_t dialog));

    static constexpr uint32_t QUEUE = 0x30000u;

    /* As a camera in good order: 20 timers are free, and each timer is given */
    WindowSystem()
    {
        now = this;
        ON_CALL(*this, count).WillByDefault([this](uint32_t queue, uint32_t *messages) {
            EXPECT_EQ(queue, QUEUE);
            *messages = free_timers;
            return 0u;
        });
        ON_CALL(*this, timer).WillByDefault(::testing::Return(0x100u));
    }
    ~WindowSystem() { now = nullptr; }

    struct Timer {
        live_dialog_call run, cancelled;
        uint32_t request;
    };
    /* A timer is asked for; it is kept when Canon gives a real one */
    uint32_t keep_timer(uint32_t ms, const Timer &timer)
    {
        const uint32_t given = this->timer(ms, timer.request);
        if (given && !(given & 1u))
            timers.push_back(timer);
        return given;
    }
    /* Canon's task calls the oldest timer, or says that it does not come. false: there is none */
    bool run_timer(bool cancel = false)
    {
        if (timers.empty())
            return false;
        const Timer timer = timers.front();
        timers.pop_front();
        (cancel ? timer.cancelled : timer.run)(0u, timer.request);
        return true;
    }
    std::deque<Timer> timers;
    uint32_t free_timers = 20u;
    static inline WindowSystem *now = nullptr;
};

extern "C" const struct live_dialog_api live_dialog_api = {
    [](uint32_t address) { return canon_memory().read(address); },
    [](uint32_t address, uint32_t value) { canon_memory().write(address, value); },
    [](uint32_t number, uint32_t asked, uint32_t dialog, uint32_t why, uint32_t made) { WindowSystem::now->log(number, asked, dialog, why, made); },
    [](uint32_t queue, uint32_t *messages) { return WindowSystem::now->count(queue, messages); },
    [](uint32_t ms, live_dialog_call run, live_dialog_call cancelled, uint32_t request) { return WindowSystem::now->keep_timer(ms, {run, cancelled, request}); },
    [](uint32_t zero, uint32_t zero_too, live_dialog_handler event, uint32_t number, uint32_t context) {
        return WindowSystem::now->create(zero, zero_too, event, number, context);
    },
    [](uint32_t dialog, uint32_t zero) { WindowSystem::now->pass_keys(dialog, zero); },
    [](uint32_t dialog, uint32_t display) { WindowSystem::now->place(dialog, display); },
    [](uint32_t dialog) { WindowSystem::now->show(dialog); },
    [](uint32_t dialog) { WindowSystem::now->draw(dialog); },
    [](uint32_t dialog) { WindowSystem::now->destroy(dialog); },
};
#endif
