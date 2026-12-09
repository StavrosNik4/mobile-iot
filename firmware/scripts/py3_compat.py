"""
PlatformIO pre-build script: lets the Mbed OS 5.15 build tools run on Python 3.12+.

The Mbed OS 5 tooling (and the old `future` package it bundles) imports
`imp` and `distutils`, both removed from the standard library in Python 3.12.
We register small stand-ins in sys.modules before the framework script runs.
Nothing outside this project is modified.
"""

import importlib
import importlib.util
import re
import shutil
import sys
import types

Import("env")  # noqa: F821  (provided by PlatformIO/SCons)


def _install_imp():
    try:
        import imp  # noqa: F401
        return
    except ImportError:
        pass

    imp = types.ModuleType("imp")
    imp.PY_SOURCE, imp.PY_COMPILED, imp.C_EXTENSION = 1, 2, 3
    imp.PKG_DIRECTORY, imp.C_BUILTIN, imp.PY_FROZEN = 5, 6, 7
    imp.reload = importlib.reload
    imp.new_module = types.ModuleType
    imp.cache_from_source = importlib.util.cache_from_source

    def find_module(name, path=None):
        spec = importlib.util.find_spec(name)
        if spec is None:
            raise ImportError("No module named %s" % name)
        return None, spec.origin, ("", "", imp.PY_SOURCE)

    def load_source(name, pathname, _file=None):
        spec = importlib.util.spec_from_file_location(name, pathname)
        module = importlib.util.module_from_spec(spec)
        sys.modules[name] = module
        spec.loader.exec_module(module)
        return module

    imp.find_module = find_module
    imp.load_source = load_source
    sys.modules["imp"] = imp


class LooseVersion:
    """Minimal replacement for distutils.version.LooseVersion."""

    _component_re = re.compile(r"(\d+|[a-z]+|\.)", re.VERBOSE)

    def __init__(self, vstring=None):
        if vstring:
            self.parse(vstring)

    def parse(self, vstring):
        self.vstring = vstring
        parts = [p for p in self._component_re.split(vstring) if p and p != "."]
        self.version = [int(p) if p.isdigit() else p for p in parts]

    def _cmp(self, other):
        if isinstance(other, str):
            other = LooseVersion(other)
        return (self.version > other.version) - (self.version < other.version)

    def __eq__(self, other): return self._cmp(other) == 0
    def __lt__(self, other): return self._cmp(other) < 0
    def __le__(self, other): return self._cmp(other) <= 0
    def __gt__(self, other): return self._cmp(other) > 0
    def __ge__(self, other): return self._cmp(other) >= 0
    def __str__(self): return self.vstring
    def __repr__(self): return "LooseVersion('%s')" % self.vstring


def _install_distutils():
    try:
        import distutils.version  # noqa: F401
        import distutils.spawn  # noqa: F401
        return
    except ImportError:
        pass

    distutils = types.ModuleType("distutils")
    version = types.ModuleType("distutils.version")
    spawn = types.ModuleType("distutils.spawn")
    version.LooseVersion = LooseVersion
    spawn.find_executable = lambda name, path=None: shutil.which(name, path=path)
    distutils.version, distutils.spawn = version, spawn
    sys.modules.update({
        "distutils": distutils,
        "distutils.version": version,
        "distutils.spawn": spawn,
    })


_install_imp()
_install_distutils()
