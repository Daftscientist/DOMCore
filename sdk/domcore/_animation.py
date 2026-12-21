# SPDX-License-Identifier: LGPL-2.1-or-later
"""Convert keyframe dictionaries for the WebCore animation engine."""
import math
from . import _web as web
from ._web import ffi, lib

def set_frames(self, frames):
    keep = []

    def encode(value):
        keep.append(ffi.new("char[]", str(value).encode()))
        return keep[-1]

    if isinstance(frames, dict):
        def seq(values):
            return values if isinstance(values, (tuple, list)) else [values]

        def strings(values):
            keep.append(ffi.new("char*[]", [encode(v) for v in values]))
            return keep[-1]

        tracks = []
        for name, values in frames.items():
            if name not in ("offset", "easing", "composite", "computedOffset"):
                values = seq(values)
                tracks.append((encode(web.property_name(name)), strings(values), len(values)))
        offsets = seq(frames.get("offset", []))
        if any(v is not None and not math.isfinite(v) for v in offsets):
            raise TypeError("Non-finite keyframe offset")
        offsets = [math.nan if v is None else v for v in offsets]
        easing = seq(frames.get("easing", []))
        if not self._ctx.lib.dc_set_tracks(self._ptr, ffi.new("dc_track[]", tracks), len(tracks),
                                            ffi.new("double[]", offsets), len(offsets),
                                            strings(easing), len(easing)):
            raise TypeError("Invalid keyframe offsets, easing or target")
        return

    frames = list(frames or [])
    native = ffi.new("dc_frame[]", len(frames))
    for i, frame in enumerate(frames):
        offset = frame.get("offset")
        if offset is not None and not math.isfinite(offset):
            raise TypeError("Non-finite keyframe offset")
        native[i].offset = math.nan if offset is None else offset
        native[i].easing = encode(frame.get("easing", "linear"))
        properties = [(encode(web.property_name(k)), encode(v)) for k, v in frame.items()
                      if k not in ("offset", "easing", "composite", "computedOffset")]
        keep.append(ffi.new("dc_property[]", properties))
        native[i].properties = keep[-1]
        native[i].count = len(properties)
    if not self._ctx.lib.dc_set_frames(self._ptr, native, len(frames)):
        raise TypeError("Invalid keyframe offsets, easing or target")


def get_frames(self):
    frames = []

    @ffi.callback("void(double, double, const char*, const char*)")
    def emit(offset, computed, key, value):
        if not key:
            frames.append(dict(offset=None if math.isnan(offset) else offset,
                               computedOffset=computed, easing=ffi.string(value).decode()))
        else:
            frames[-1][ffi.string(key).decode()] = ffi.string(value).decode()

    self._ctx.lib.dc_frames(self._ptr, emit)
    return frames


def effect_new(cls, target, keyframes=None, options=None):
    if isinstance(target, cls):
        return web.invoke(target._ctx, None, "KeyframeEffect", "constructor", (target,))
    if not isinstance(target, web.types["margen_element"]):
        raise TypeError("Expected an Element")
    effect = web.wrap(target._ctx, target._ctx.lib.dc_effect(ffi.cast("margen_element*", target._ptr)))
    effect.setKeyframes(keyframes)
    if options is not None:
        effect.updateTiming(options if isinstance(options, dict) else {"duration": options})
    return effect


def animation_new(ctx, effect=None, timeline=None):
    if effect is not None and not isinstance(effect, web.types["margen_animation_effect"]):
        raise TypeError("Expected an AnimationEffect")
    if effect is not None and effect._ctx is not ctx:
        raise web.DOMException("WrongDocumentError")
    ptr = ffi.cast("margen_animation_effect*", effect._ptr) if effect is not None else ffi.NULL
    animation = web.wrap(ctx, ctx.lib.dc_animation(ctx.document, ptr))
    if timeline is not None:
        animation.timeline = timeline
    return animation


def animate(self, keyframes, options=None):
    effect = effect_new(Effect, self, keyframes, options)
    animation = animation_new(self._ctx, effect)
    if isinstance(options, dict) and "id" in options:
        animation.id = options["id"]
    animation.play()
    return animation


Effect = web.types["margen_keyframe_effect"]
Animation = web.types["margen_animation"]
Effect.setKeyframes = set_frames
Effect.getKeyframes = get_frames
web.types["margen_element"].animate = animate


def _timeline_time(self):
    ms = ffi.new("double *")
    return ms[0] if self._ctx.lib.dc_timeline_time(self._ptr, ms) else None


class _Milestone:
    """Drive WebCore only while a host awaits the animation."""
    def __init__(self, animation, finished):
        self.animation = animation
        self.finished = finished
        self.cancelled = False
        self.resolved = False

    def __await__(self):
        return self.wait().__await__()

    async def wait(self):
        import asyncio
        animation = self.animation
        while not self.resolved:
            if self.cancelled:
                raise web.DOMException("AbortError")
            animation._ctx.lib.dc_sample_animation(animation._ctx.page, ffi.cast("margen_animation*", animation._ptr))
            if (animation.playState == "finished" if self.finished else not animation.pending):
                self.resolved = True
                break
            await asyncio.sleep(1 / 60)
        return animation


def _milestone(animation, finished):
    key = "_finished" if finished else "_ready"
    previous = getattr(animation, key, None)
    reached = animation.playState == "finished" if finished else not animation.pending
    if previous is None or previous.cancelled or (previous.resolved and not reached):
        previous = _Milestone(animation, finished)
        setattr(animation, key, previous)
    if reached:
        previous.resolved = True
    return previous


_cancel = Animation.cancel


def _cancel_animation(self):
    _cancel(self)
    for key in ("_ready", "_finished"):
        promise = getattr(self, key, None)
        if promise and not promise.resolved:
            promise.cancelled = True


Animation.cancel = _cancel_animation
Animation.ready = property(lambda self: _milestone(self, False))
Animation.finished = property(lambda self: _milestone(self, True))
web.types["margen_animation_timeline"].currentTime = property(_timeline_time)
