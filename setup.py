# SPDX-License-Identifier: LGPL-2.1-or-later
# Copyright (c) 2026 DOMCore contributors.

"""Build libdomcore and install the domcore Python package."""

import os
import shutil
import subprocess
import sys
from pathlib import Path

from setuptools import setup
from setuptools.command.build_py import build_py

ROOT = Path(__file__).resolve().parent


def _library_name() -> str:
    if sys.platform == "win32":
        return "domcore.dll"
    if sys.platform == "darwin":
        return "libdomcore.dylib"
    return "libdomcore.so"


class BuildPy(build_py):
    def run(self) -> None:
        self._build_native()
        super().run()

    def _build_native(self) -> None:
        build = ROOT / "build" / "python-wheel"
        compiler = os.environ.get("CXX")
        if not compiler:
            compiler = "g++" if shutil.which("g++") else "c++"
        subprocess.check_call(
            [
                "cmake",
                "-S",
                str(ROOT),
                "-B",
                str(build),
                "-DCMAKE_BUILD_TYPE=Release",
                f"-DCMAKE_CXX_COMPILER={compiler}",
            ]
        )
        subprocess.check_call(["cmake", "--build", str(build)])
        produced = sorted(build.glob(_library_name() + "*"))
        if not produced:
            raise RuntimeError(f"cmake did not produce {_library_name()} in {build}")
        # Copy the real file. A versioned soname symlink would dangle in the wheel.
        source = produced[-1].resolve()
        destination = ROOT / "python" / "domcore" / _library_name()
        shutil.copy2(source, destination)


setup(cmdclass={"build_py": BuildPy})
