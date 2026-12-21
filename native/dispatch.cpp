// SPDX-License-Identifier: LGPL-2.1-or-later
#include "dispatch.h"
#include <atomic>
#include <condition_variable>
#include <deque>
#include <mutex>
#include <thread>

namespace DomCore {
void* errorSlot();
void* switchErrorSlot(void*);

struct Request {
    void (*call)(void*);
    void* payload;
    void* errors;
    void* (*switchSlot)(void*);
    std::condition_variable* waitingEngine { nullptr };
    bool done { false };
    std::condition_variable ready;
};

struct Engine {
    std::condition_variable wake;
    std::deque<Request*> calls;
    std::deque<Request*> nested;
    bool started { false };
};

// Every image keeps its own WebCore state. The images use the primary
// dispatcher's thread-local current engine and share only queue bookkeeping.
static thread_local Engine* active;
static auto& queueMutex()
{
    static auto* mutex = new std::mutex;
    return *mutex;
}

static void execute(Request& request, std::unique_lock<std::mutex>& lock)
{
    lock.unlock();
    void* previous = request.switchSlot(request.errors);
    request.call(request.payload);
    request.switchSlot(previous);
    lock.lock();
    request.done = true;
    if (request.waitingEngine)
        request.waitingEngine->notify_one();
    else
        request.ready.notify_one();
}

static void worker(Engine* engine)
{
    active = engine;
    std::unique_lock lock(queueMutex());
    for (;;) {
        engine->wake.wait(lock, [&] { return !engine->nested.empty() || !engine->calls.empty(); });
        auto& queue = engine->nested.empty() ? engine->calls : engine->nested;
        auto* task = queue.front();
        queue.pop_front();
        execute(*task, lock);
    }
}

static void dispatch(Engine* engine, Request& request)
{
    if (active == engine) {
        request.call(request.payload);
        return;
    }
    std::unique_lock lock(queueMutex());
    if (!engine->started) {
        std::thread(worker, engine).detach();
        engine->started = true;
    }
    (active ? engine->nested : engine->calls).push_back(&request);
    engine->wake.notify_one();
    if (!active) {
        request.ready.wait(lock, [&] { return request.done; });
        return;
    }

    // While A waits for B, B can call back into A. Service only reentrant
    // engine requests here. Ordinary callers still wait for the outer turn.
    auto* caller = active;
    request.waitingEngine = &caller->wake;
    while (!request.done) {
        // Register the wakeup under the same mutex as both queues.
        caller->wake.wait(lock, [&] { return request.done || !caller->nested.empty(); });
        if (!request.done) {
            auto* nested = caller->nested.front();
            caller->nested.pop_front();
            execute(*nested, lock);
        }
    }
}

struct Dispatcher {
    void (*submit)(Engine*, Request&);
};
static Dispatcher primary { dispatch };
static std::atomic<Dispatcher*> selected { nullptr };

// Called only between two images of the identical binary before the second
// image's first call. Both images stay mapped for the lifetime of the process.
extern "C" __attribute__((visibility("default"))) void* dc_dispatch_group(void* group)
{
    Dispatcher* empty = nullptr;
    selected.compare_exchange_strong(empty, group ? static_cast<Dispatcher*>(group) : &primary);
    return selected.load();
}

void run(void (*call)(void*), void* payload)
{
    static auto* engine = new Engine;
    static auto* group = static_cast<Dispatcher*>(dc_dispatch_group(nullptr));
    Request request { call, payload, errorSlot(), switchErrorSlot, nullptr, false, {} };
    group->submit(engine, request);
}
}
