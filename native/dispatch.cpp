// SPDX-License-Identifier: LGPL-2.1-or-later
#include "dispatch.h"
#include <condition_variable>
#include <deque>
#include <mutex>
#include <thread>

namespace DomCore {
void* errorSlot();
void* switchErrorSlot(void*);
static thread_local bool onEngine;

struct Request {
    void (*call)(void*);
    void* payload;
    void* errors;
    bool done { false };
    std::condition_variable ready;
};

// WebCore's initialized thread must survive every page, including late releases.
// The library is linked NODELETE so a host dlclose cannot unmap a parked worker.
struct EngineThread {
    std::mutex mutex;
    std::condition_variable wake;
    std::deque<Request*> queue;

    EngineThread()
    {
        std::thread([this] {
            onEngine = true;
            std::unique_lock lock(mutex);
            for (;;) {
                wake.wait(lock, [&] { return !queue.empty(); });
                auto* task = queue.front();
                queue.pop_front();
                lock.unlock();
                void* previous = switchErrorSlot(task->errors);
                task->call(task->payload);
                switchErrorSlot(previous);
                lock.lock();
                task->done = true;
                task->ready.notify_one();
            }
        }).detach();
    }
};

void run(void (*call)(void*), void* payload)
{
    // Reentrant reads from listeners and filters must never wait on themselves.
    if (onEngine) {
        call(payload);
        return;
    }
    static auto* engine = new EngineThread;
    Request request { call, payload, errorSlot(), false, {} };
    std::unique_lock lock(engine->mutex);
    engine->queue.push_back(&request);
    engine->wake.notify_one();
    request.ready.wait(lock, [&] { return request.done; });
}
}
