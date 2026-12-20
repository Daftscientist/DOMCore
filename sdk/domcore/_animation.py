# SPDX-License-Identifier: LGPL-2.1-or-later
"""Convert keyframe dictionaries for the WebCore animation engine."""
import math
from . import _web as web
from ._web import ffi, lib

ffi.cdef("""
typedef struct { const char *name; const char *value; } dc_property;
typedef struct { double offset; const char *easing; const dc_property *properties; size_t count; } dc_frame;
margen_keyframe_effect *dc_effect(margen_element *);
int dc_set_frames(margen_keyframe_effect *, const dc_frame *, size_t);
margen_animation *dc_animation(margen_document *, margen_animation_effect *);
void dc_frames(margen_keyframe_effect *, void (*)(double, double, const char*, const char*));
""")


def set_frames(self, frames):
    web.main_thread()
    if isinstance(frames, dict):
        by_offset = {}
        for name, values in frames.items():
            if name in ("offset", "easing", "composite"):
                continue
            if not isinstance(values, (tuple, list)):
                values = [values]
            for i, value in enumerate(values):
                offset = i / (len(values) - 1) if len(values) > 1 else 1
                by_offset.setdefault(offset, {"offset": offset})[name] = value
        rows = [by_offset[k] for k in sorted(by_offset)]
        for name in ("offset", "easing"):
            values = frames.get(name, [])
            if not isinstance(values, (tuple, list)):
                values = [values]
            for i, row in enumerate(rows):
                if values and (i < len(values) or name == "easing"):
                    row[name] = values[i % len(values)]
        frames = rows
    frames = list(frames or [])
    keep = []

    def encode(value):
        keep.append(ffi.new("char[]", str(value).encode()))
        return keep[-1]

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
    if not lib.dc_set_frames(self._ptr, native, len(frames)):
        raise TypeError("Invalid keyframe offsets, easing or target")


def get_frames(self):
    web.main_thread()
    frames = []

    @ffi.callback("void(double, double, const char*, const char*)")
    def emit(offset, computed, key, value):
        if not key:
            frames.append(dict(offset=None if math.isnan(offset) else offset,
                               computedOffset=computed, easing=ffi.string(value).decode()))
        else:
            frames[-1][ffi.string(key).decode()] = ffi.string(value).decode()

    lib.dc_frames(self._ptr, emit)
    return frames


def effect_new(cls, target, keyframes=None, options=None):
    web.main_thread()
    if isinstance(target, cls):
        return web.invoke(target._ctx, None, "KeyframeEffect", "constructor", (target,))
    if not isinstance(target, web.types["margen_element"]):
        raise TypeError("Expected an Element")
    effect = web.wrap(target._ctx, lib.dc_effect(ffi.cast("margen_element*", target._ptr)))
    effect.setKeyframes(keyframes)
    if options is not None:
        effect.updateTiming(options if isinstance(options, dict) else {"duration": options})
    return effect


def animation_new(cls, effect=None, timeline=None):
    web.main_thread()
    if effect is not None and not isinstance(effect, web.types["margen_animation_effect"]):
        raise TypeError("Expected an AnimationEffect")
    ctx = effect._ctx if effect is not None else web.current and web.current()
    if ctx is None:
        raise RuntimeError("Create a document first")
    ptr = ffi.cast("margen_animation_effect*", effect._ptr) if effect is not None else ffi.NULL
    animation = web.wrap(ctx, lib.dc_animation(ctx.document, ptr))
    if timeline is not None:
        animation.timeline = timeline
    return animation


def animate(self, keyframes, options=None):
    effect = Effect(self, keyframes, options)
    animation = Animation(effect)
    if isinstance(options, dict) and "id" in options:
        animation.id = options["id"]
    animation.play()
    return animation


Effect = web.types["margen_keyframe_effect"]
Animation = web.types["margen_animation"]
Effect.__new__ = staticmethod(effect_new)
Effect.setKeyframes = set_frames
Effect.getKeyframes = get_frames
Animation.__new__ = staticmethod(animation_new)
web.types["margen_element"].animate = animate
