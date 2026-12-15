"""Unit tests for tools/harness/gowc_harness/paths.py."""
from __future__ import annotations

import os
import sys
import tempfile
import unittest
from pathlib import Path
from unittest import mock

HARNESS_ROOT = Path(__file__).resolve().parents[1]
if str(HARNESS_ROOT) not in sys.path:
    sys.path.insert(0, str(HARNESS_ROOT))

from gowc_harness import paths  # noqa: E402


class TestPathsLinux(unittest.TestCase):
    def setUp(self) -> None:
        self._tmp = tempfile.TemporaryDirectory(prefix="gowc_paths_test_")
        self.tmp = Path(self._tmp.name)
        self._win_patch = mock.patch.object(paths, "_WINDOWS", False)
        self._win_patch.start()

    def tearDown(self) -> None:
        self._win_patch.stop()
        self._tmp.cleanup()

    def test_z_drive_round_trip(self) -> None:
        self.assertEqual(paths.to_game_path("/tmp/some/file.bmp"), r"Z:\tmp\some\file.bmp")
        self.assertEqual(paths.to_host_path(r"Z:\tmp\some\file.bmp"), "/tmp/some/file.bmp")
        self.assertEqual(paths.to_host_path("z:/tmp/some/file.bmp"), "/tmp/some/file.bmp")
        self.assertEqual(paths.to_host_path("Z:\\"), "/")

    @unittest.skipIf(sys.platform == "win32", "POSIX symlinks test")
    def test_x_drive_via_direct_dosdevices(self) -> None:
        pfx = self.tmp / "prefix"
        dos = pfx / "dosdevices"
        dos.mkdir(parents=True)
        os.symlink("/home/testuser", dos / "x:")

        with mock.patch.dict(os.environ, {"GOWC_HARNESS_PREFIX": str(pfx)}):
            self.assertEqual(paths.to_host_path(r"X:\gow1.exe"), "/home/testuser/gow1.exe")
            self.assertEqual(paths.to_host_path(r"x:\Games\BCUS98229"), "/home/testuser/Games/BCUS98229")
            self.assertEqual(paths.to_host_path("X:\\"), "/home/testuser")

    @unittest.skipIf(sys.platform == "win32", "POSIX symlinks test")
    def test_x_drive_via_proton_pfx_dosdevices(self) -> None:
        # Direct Proton puts dosdevices under <prefix>/pfx/dosdevices/.
        pfx = self.tmp / "prefix"
        dos = pfx / "pfx" / "dosdevices"
        dos.mkdir(parents=True)
        os.symlink("/home/testuser", dos / "x:")

        with mock.patch.dict(os.environ, {"GOWC_HARNESS_PREFIX": str(pfx)}):
            self.assertEqual(paths.to_host_path(r"X:\gow1.exe"), "/home/testuser/gow1.exe")
            self.assertEqual(paths.to_host_path(r"X:\sub\dir\shot.bmp"), "/home/testuser/sub/dir/shot.bmp")

    @unittest.skipIf(sys.platform == "win32", "POSIX symlinks test")
    def test_relative_dosdevices_symlink_in_pfx(self) -> None:
        pfx = self.tmp / "prefix"
        dos = pfx / "pfx" / "dosdevices"
        dos.mkdir(parents=True)
        os.symlink("../drive_c", dos / "c:")

        with mock.patch.dict(os.environ, {"GOWC_HARNESS_PREFIX": str(pfx)}):
            expected = os.path.normpath(str(pfx / "pfx" / "drive_c" / "users" / "steamuser" / "a.txt"))
            self.assertEqual(paths.to_host_path(r"C:\users\steamuser\a.txt"), expected)

    @unittest.skipIf(sys.platform == "win32", "POSIX symlinks test")
    def test_prefix_env_strips_whitespace_and_expands_user(self) -> None:
        fake_home = self.tmp / "home"
        pfx = fake_home / "my_pfx"
        dos = pfx / "dosdevices"
        dos.mkdir(parents=True)
        os.symlink("/mnt/data", dos / "d:")

        with mock.patch.dict(os.environ, {"HOME": str(fake_home), "GOWC_HARNESS_PREFIX": "  ~/my_pfx  "}):
            self.assertEqual(paths._prefix(), str(pfx))
            self.assertEqual(paths.to_host_path(r"D:\disc\PS3_GAME"), "/mnt/data/disc/PS3_GAME")

    def test_unmapped_drive_passthrough(self) -> None:
        pfx = self.tmp / "empty_prefix"
        pfx.mkdir(parents=True)
        with mock.patch.dict(os.environ, {"GOWC_HARNESS_PREFIX": str(pfx)}):
            self.assertEqual(paths.to_host_path(r"Q:\missing\file.exe"), "Q:/missing/file.exe")

    def test_non_ascii_letter_not_treated_as_drive(self) -> None:
        self.assertEqual(paths.to_host_path("é:\\foo\\bar"), "é:/foo/bar")


class TestPathsWindows(unittest.TestCase):
    def test_windows_mode_passthrough(self) -> None:
        with mock.patch.object(paths, "_WINDOWS", True):
            self.assertEqual(paths.to_host_path(r"C:\Games\gow1.exe"), r"C:\Games\gow1.exe")
            self.assertEqual(paths.to_game_path("/tmp/foo"), os.path.abspath("/tmp/foo"))


if __name__ == "__main__":
    unittest.main()
