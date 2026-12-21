# SPDX-License-Identifier: LGPL-2.1-or-later
from pathlib import Path
import subprocess
from shutil import copy2

from cffi import FFI
from setuptools import setup, Distribution
from setuptools.command.bdist_wheel import bdist_wheel
from setuptools.command.build_py import build_py

root = Path(__file__).resolve().parent


class Build(build_py):
    def run(self):
        super().run()
        dest = Path(self.build_lib) / "domcore"
        ffi = FFI()
        ffi.cdef((dest / "webapi.h").read_text() + (dest / "host.h").read_text())
        ffi.set_source("domcore._abi", None)
        ffi.emit_python_code(str(dest / "_abi.py"))
        library = root / "build/profile-core/sdk/libdomcore.so"
        subprocess.run(["bash", str(root / "scripts/build.sh")], check=True)
        copy2(library, dest)
        for name in ("NOTICE.md", "LICENSE.md", "COPYING.LGPL-2.1", "THIRD_PARTY_NOTICES.md"):
            copy2(root / name, dest)
        for pattern in ("LICENSE*", "COPYING*"):
            for source in (root / "webkit/Source").rglob(pattern):
                if source.is_file():
                    target = dest / "licenses" / source.relative_to(root)
                    target.parent.mkdir(parents=True, exist_ok=True)
                    copy2(source, target)


class NativeDistribution(Distribution):
    def has_ext_modules(self):
        # The CFFI loader needs libdomcore in platlib, even without a CPython extension.
        return True


class Wheel(bdist_wheel):
    def finalize_options(self):
        super().finalize_options()
        self.root_is_pure = False

    def get_tag(self):
        return "py3", "none", super().get_tag()[2]


setup(distclass=NativeDistribution, cmdclass={"build_py": Build, "bdist_wheel": Wheel})
