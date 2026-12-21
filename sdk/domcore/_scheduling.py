# SPDX-License-Identifier: LGPL-2.1-or-later
"""Host scheduling for asynchronous document callbacks."""
import heapq
import itertools
import threading
import time

from . import _web


class _Timers:
    """One lazy clock for synchronous Python hosts. No thread per timeout."""
    def __init__(self):
        self.queue = []
        self.changed = threading.Condition()
        self.ids = itertools.count()
        self.running = False

    def schedule(self, delay, callback, args):
        with self.changed:
            heapq.heappush(self.queue, (time.monotonic() + delay, next(self.ids), callback, args))
            if not self.running:
                threading.Thread(target=self._run, daemon=True, name="DOMCore clock").start()
                self.running = True
            self.changed.notify()

    def _run(self):
        while True:
            with self.changed:
                if not self.queue:
                    self.running = False
                    return
                deadline, _, fn, args = self.queue[0]
                delay = deadline - time.monotonic()
                if delay > 0:
                    self.changed.wait(min(delay, threading.TIMEOUT_MAX))
                    continue
                heapq.heappop(self.queue)
            _web.notify(fn, *args)
            del fn, args


_timers = _Timers()


def later(delay, callback, *args):
    loop = _web._running_loop()
    if loop is None:
        _timers.schedule(delay, callback, args)
    else:
        loop.call_later(delay, callback, *args)


class Frames:
    def __init__(self):
        self.lock = threading.Lock()
        self.callbacks = {}
        self.pending = set()
        self.ids = itertools.count(1)

    def request(self, window, callback):
        if not callable(callback):
            raise TypeError("Expected a frame callback")
        loop = _web._running_loop()
        with self.lock:
            handle = next(self.ids)
            self.callbacks[handle] = (loop, callback)
            if loop not in self.pending:
                self.pending.add(loop)
                later(1 / 60, self._deliver, window, loop)
            return handle

    def cancel(self, handle):
        with self.lock:
            self.callbacks.pop(handle, None)

    def _deliver(self, window, loop):
        with self.lock:
            self.pending.discard(loop)
            batch = [i for i, (owner, _) in self.callbacks.items() if owner is loop]
        if not batch:
            return
        timestamp = window.document.timeline.currentTime
        for handle in batch:
            with self.lock:
                record = self.callbacks.pop(handle, None)
            if record:
                _web.notify(record[1], timestamp)
