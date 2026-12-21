# SPDX-License-Identifier: LGPL-2.1-or-later
"""Bounded engine images. Each image owns WebCore's thread and C++ statics."""
import os
import threading
from ._abi import ffi

_lock = threading.Lock()
_local = threading.local()
_images = []
_next = 0


def _load(path):
    # Distinct files give the loader independent writable state while the
    # process shares Python, libc and the already-loaded system dependencies.
    import fcntl
    fd = os.memfd_create("domcore", os.MFD_CLOEXEC | os.MFD_ALLOW_SEALING)
    try:
        with path.open("rb") as src:
            remaining = os.fstat(src.fileno()).st_size
            while remaining:
                n = os.sendfile(fd, src.fileno(), None, remaining)
                if not n:
                    raise OSError("Incomplete engine image")
                remaining -= n
        # Linux UAPI constants, also on Python builds with older libc headers.
        fcntl.fcntl(fd, getattr(fcntl, "F_ADD_SEALS", 1033), 0x0F)
        return ffi.dlopen(f"/proc/self/fd/{fd}")
    finally:
        os.close(fd)


def acquire(primary, path):
    global _next
    if threading.current_thread() is threading.main_thread() or not hasattr(os, "memfd_create"):
        return primary
    if hasattr(_local, "engine"):
        return _local.engine
    with _lock:
        if not _images:
            # Only one additional image. Its engine thread survives all pages.
            try:
                other = _load(path)
                group = primary.dc_dispatch_group(ffi.NULL)
                if other.dc_dispatch_group(group) != group:
                    raise OSError("Engine already attached to another dispatcher")
            except OSError:
                other = primary
            _images.extend((other, primary))
        _local.engine = _images[_next]
        _next = (_next + 1) % len(_images)
        return _local.engine
