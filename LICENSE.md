# Licensing

DOMCore is licensed under the GNU Lesser General Public License, version 2.1 or (at your option) any later version. The license text is [`COPYING.LGPL-2.1`](COPYING.LGPL-2.1).

Source written for this library (`src/`, `include/domcore.h`, `python/domcore/`, tests, scripts, and docs) carries `SPDX-License-Identifier: LGPL-2.1-or-later` and is copyright the DOMCore contributors.

## WebKit sources are not in this revision

An earlier revision imported WebKitGTK 2.54.3 and the Margen embedding layer built on it. Those files were WebCore, WTF, bmalloc, and vendored third-party code (including Skia), under the licenses in their own headers: mostly the GNU Library General Public License version 2 or later, the GNU Lesser General Public License version 2.1 or later, and the 2-clause BSD license used by Apple and by Skia.

That tree was removed. The DOM in WebCore is not separable from style, layout, and painting, and this project is a DOM library rather than a renderer. No WebKit, Skia, or other vendored-engine source remains in the tree, and the shared library does not link those components.

If you build an older revision, the WebKit licenses in that revision still apply to the files that were present there. This revision does not relicense anyone else's code; it no longer contains it.

## Distribution

The LGPL obligations depend on how you ship a combined work. Read `COPYING.LGPL-2.1` before distributing binaries, especially if you link statically. This file is a map, not legal advice.

See also [`NOTICE.md`](NOTICE.md).
