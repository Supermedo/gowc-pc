"""Paths as the game process sees them.

The games are Windows programs. On Linux they run under Wine / Proton, where the host's file system is the
drive Z: ("/home/me/x.bmp" is "Z:\\home\\me\\x.bmp"). Proton adds more drives that point into the host (X: is
the home folder, D: a mounted disk, ...): the prefix's dosdevices folder says where each one leads. On Windows
the two kinds of path are the same.
"""
from __future__ import annotations

import os
import sys

_WINDOWS = sys.platform in ("win32", "cygwin", "msys")
_REPO = os.path.dirname(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))


def _prefix() -> str:
    """The Wine prefix the harness runs the games in (runner.py makes it)."""
    override = os.environ.get("GOWC_HARNESS_PREFIX", "").strip()
    if override:
        return os.path.expanduser(override)
    return os.path.join(_REPO, "build", "harness", "prefix")


def _drive_root(letter: str, prefix: str | None = None) -> str | None:
    """The host folder a Wine drive letter leads to, or None when the prefix does not say."""
    if letter in "zZ":
        return "/"
    pfx = _prefix() if prefix is None else os.path.expanduser(prefix.strip())
    # umu-run places dosdevices directly under <prefix>/dosdevices; direct Proton uses <prefix>/pfx/dosdevices.
    for cand in (pfx, os.path.join(pfx, "pfx")):
        link = os.path.join(cand, "dosdevices", letter.lower() + ":")
        try:
            target = os.readlink(link)
        except OSError:
            continue
        if not os.path.isabs(target):  # "c:" is "../drive_c"
            target = os.path.normpath(os.path.join(os.path.dirname(link), target))
        return target
    return None


def _to_game_path(host_path: str, *, windows: bool | None = None) -> str:
    win = _WINDOWS if windows is None else windows
    expanded = os.path.expanduser(host_path)
    if win:
        return os.path.abspath(expanded)
    return "Z:" + os.path.abspath(expanded).replace("/", "\\")


def _to_host_path(game_path: str, *, windows: bool | None = None, prefix: str | None = None) -> str:
    win = _WINDOWS if windows is None else windows
    if win:
        return game_path
    p = game_path.replace("\\", "/")
    if len(p) >= 2 and p[1] == ":" and p[0].isascii() and p[0].isalpha():
        root = _drive_root(p[0], prefix=prefix)
        if root is not None:
            return os.path.join(root, p[2:].lstrip("/")) if p[2:].strip("/") else root
    return p


def to_game_path(host_path: str) -> str:
    """The path the game process sees for a file of this machine."""
    return _to_game_path(host_path)


def to_host_path(game_path: str) -> str:
    """This machine's path for a path the game process gave."""
    return _to_host_path(game_path)
