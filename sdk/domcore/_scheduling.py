# SPDX-License-Identifier: LGPL-2.1-or-later
"""Host scheduling for asynchronous document callbacks."""
import asyncio
import atexit
import itertools
import threading

from . import _web


_lock = threading.Lock()
_fallback = None


def fallback():
    """Provide a clock and awaitables for scripts without an active host loop."""
    global _fallback
    with _lock:
        if _fallback is not None:
            return _fallback
        loop = asyncio.new_event_loop()

        def run():
            try:
                loop.run_forever()
            finally:
                pending = asyncio.all_tasks(loop)
                for task in pending:
                    task.cancel()
                if pending:
                    loop.run_until_complete(asyncio.gather(*pending, return_exceptions=True))
                loop.run_until_complete(loop.shutdown_asyncgens())
                loop.close()

        thread = threading.Thread(target=run, name="DOMCore callbacks", daemon=True)
        thread.start()
        _fallback = loop

        @atexit.register
        def stop():
            if not loop.is_closed():
                loop.call_soon_threadsafe(loop.stop)
            if threading.current_thread() is not thread:
                thread.join(timeout=1)

        return loop


def later(delay, callback, *args):
    loop = _web._running_loop()
    if loop is None:
        loop = fallback()
        loop.call_soon_threadsafe(loop.call_later, delay, callback, *args)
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
