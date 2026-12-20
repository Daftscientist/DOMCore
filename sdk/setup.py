# SPDX-License-Identifier: LGPL-2.1-or-later
from pathlib import Path
from shutil import copy2

from setuptools import setup
from setuptools.command.bdist_wheel import bdist_wheel
from setuptools.command.build_py import build_py

root = Path(__file__).resolve().parents[1]


class Build(build_py):
    def run(self):
        super().run()
        dest = Path(self.build_lib) / "domcore"
        library = root / "build/profile-core/sdk/libdomcore.so"
        if not library.is_file():
            raise RuntimeError("Build the native target first with scripts/build-sdk.sh")
        copy2(library, dest)
        for name in ("NOTICE.md", "LICENSE.md", "COPYING.LGPL-2.1"):
            copy2(root / name, dest)


class Wheel(bdist_wheel):
    def finalize_options(self):
        super().finalize_options()
        self.root_is_pure = False

    def get_tag(self):
        return "py3", "none", super().get_tag()[2]


setup(cmdclass={"build_py": Build, "bdist_wheel": Wheel})
