#!/usr/bin/env python3
"""Translate simulator compiler commands for the desktop preparer.

The inherited browser build is available in the v1.0.0 source snapshot.
"""

import os
import shlex
import pathlib
import subprocess

REPO = pathlib.Path(__file__).resolve().parents[2]
OBJ = pathlib.Path(os.environ.get("CROSSPLAY_WASM_BUILD_DIR", str(REPO / ".pio" / "build" / "wasm"))).resolve()
STUBS = REPO / "tools_local" / "wasm" / "stubs"

def split_command(command):
    if os.name != "nt":
        return shlex.split(command)
    # PlatformIO writes native Windows command lines, including backslash paths.
    import ctypes

    split = ctypes.windll.shell32.CommandLineToArgvW
    split.argtypes = [ctypes.c_wchar_p, ctypes.POINTER(ctypes.c_int)]
    split.restype = ctypes.POINTER(ctypes.c_wchar_p)
    count = ctypes.c_int()
    argv = split(command, ctypes.byref(count))
    if not argv:
        raise ctypes.WinError()
    try:
        return [argv[i] for i in range(count.value)]
    finally:
        free = ctypes.windll.kernel32.LocalFree
        free.argtypes = [ctypes.c_void_p]
        free.restype = ctypes.c_void_p
        free(ctypes.cast(argv, ctypes.c_void_p))


def translate(args, obj_path, is_c):
    """Rewrite one g++/gcc command line for em++/emcc."""
    out = ["emcc" if is_c else "em++"]
    out.append(f"-I{STUBS}")
    if any(pathlib.Path(a).name == "AnimatedGIF.cpp" for a in args):
        # Select the codec's host path; its Arduino animation clock is unused.
        out.append("-D__LINUX__")
    skip_next = False
    for i, a in enumerate(args[1:], start=1):
        if skip_next:
            skip_next = False
            continue
        if a == "-o":
            skip_next = True
            continue
        if a == "-c":
            continue
        # Host SDL2 headers. There is no SDL in this build at all; stubs/SDL.h
        # is what the simulator's HAL sees, and it must not be shadowed.
        if a.startswith("-I") and "SDL2" in a:
            continue
        if a.startswith("-l") and "SDL2" in a:
            continue
        # The source file itself is the last argument; re-added by the caller.
        if a.endswith((".cpp", ".c", ".cc")):
            continue
        if a.startswith("-D_THREAD_SAFE"):
            continue
        if out[0] == "emcc" and a.startswith("-std=gnu++"):
            continue
        out.append(a)
    out += [
        "-pthread",
        # `char` is unsigned on both targets this firmware really runs on --
        # ESP32-C3 (RISC-V) and Apple Silicon -- and signed on wasm32. Code that
        # does arithmetic on a byte above 127 therefore came out negative here
        # only, and the renderer rejected every row it was asked to draw at a
        # negative y. This makes wasm agree with both real targets.
        "-fno-signed-char",
        "-Wno-unused-command-line-argument",
        # -Oz throughout: this build is a download before it is a hot loop, and
        # an e-ink frame takes about a millisecond either way.
        "-Oz",
        "-c",
        "-o",
        str(obj_path),
    ]
    return out


def deps_unchanged(dep, obj_mtime):
    """True if every header in the .d file is older than the object.

    A missing .d means this object predates dependency tracking, so it cannot
    be trusted and is rebuilt. Same for a header that has since been deleted --
    unreadable is treated as changed, never as fine.
    """
    if not dep.exists():
        return False
    try:
        text = dep.read_text()
    except OSError:
        return False
    # "obj: src a.h b.h \" across continuation lines. Drop the target and the
    # line continuations; everything left is a real path.
    words = text.replace("\\\n", " ").split()
    for w in words[1:] if words and words[0].endswith(":") else words:
        if w.endswith(":"):
            continue
        try:
            if os.stat(w).st_mtime > obj_mtime:
                return False
        except OSError:
            return False
    return True


def compile_one(job):
    src, args = job
    rel = src.relative_to(REPO) if src.is_relative_to(REPO) else pathlib.Path(src.name)
    obj = OBJ / (rel.as_posix().replace("/", "_") + ".o")
    obj.parent.mkdir(parents=True, exist_ok=True)
    dep = obj.with_suffix(obj.suffix + ".d")
    cmd = translate(args, obj, src.suffix == ".c") + ["-MMD", "-MF", str(dep), str(src)]
    # Skip work the object is already newer than -- but only if it was built by
    # this exact command line AND no header it includes has changed since.
    #
    # Timestamps on the .cpp alone are not enough, twice over. Adding a flag to
    # translate() leaves every object untouched and newer than its source, so
    # the next run silently relinks the old ones; that is how -fno-signed-char
    # was added, "tested", and written off as not the fix, when no object had
    # ever seen it. The command-line stamp fixed that half.
    #
    # The other half went unnoticed until 2026-08-11: editing only a HEADER also
    # left every object "fresh", because nothing compared against headers at
    # all. A change to a struct's default member value in a .h shipped a browser
    # build where one .cpp had been recompiled and its neighbour had not -- the
    # map picker took the fix and the screen reading the same struct did not.
    # That is worse than not rebuilding, because the artifact looks rebuilt and
    # only disagrees with itself. -MMD now records every header actually opened,
    # and all of them are checked.
    stamp = obj.with_suffix(obj.suffix + ".cmd")
    want = " ".join(cmd)
    fresh = (
        obj.exists()
        and obj.stat().st_mtime > src.stat().st_mtime
        and stamp.exists()
        and stamp.read_text() == want
        and deps_unchanged(dep, obj.stat().st_mtime)
    )
    if fresh:
        return (src, obj, 0, "")
    p = subprocess.run(cmd, capture_output=True, text=True)
    if p.returncode == 0:
        stamp.write_text(want)
    return (src, obj, p.returncode, p.stderr)
