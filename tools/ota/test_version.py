"""Tests for tools/ota/version.py: the release version from configure.h, the release name and the check
that a stable release doesn't reuse a version. Run: python3 -m unittest discover -s tools/ota"""
import contextlib
import io
import pathlib
import re
import unittest

import version

CONFIGURE = pathlib.Path(__file__).resolve().parents[2] / "configure.h"


class VersionText(unittest.TestCase):
    def test_patch_only_when_set(self):
        self.assertEqual(version.version_text(0, 9, 0), "0.9")
        self.assertEqual(version.version_text(1, 1, 2), "1.1.2")
        self.assertEqual(version.version_text(1, 10, 0), "1.10")


class ReadConfigure(unittest.TestCase):
    def test_numbers(self):
        text = "#define FW_BUILD            102\n#define FW_MAJOR 0\n#define FW_MINOR 9\n#define FW_PATCH 0\n"
        self.assertEqual(version.read_configure(text), {"build": 102, "major": 0, "minor": 9, "patch": 0})

    def test_the_real_file(self):
        v = version.read_configure(CONFIGURE.read_text(encoding="utf-8"))
        self.assertGreater(v["build"], 100)
        self.assertEqual(sorted(v), ["build", "major", "minor", "patch"])

    def test_missing_number(self):
        with self.assertRaises(ValueError):
            version.read_configure("#define FW_BUILD 5\n")


class ReleaseName(unittest.TestCase):
    def test_names(self):
        self.assertEqual(version.release_name("1.1", 104, False), "v1.1 (Build 104)")
        self.assertEqual(version.release_name("1.1", 104, True), "v1.1 (Build 104, beta)")


class StableAllowed(unittest.TestCase):
    def test_new_or_old_style_previous(self):
        self.assertTrue(version.stable_allowed("1.0", ".63"))  # a release from before the version numbers
        self.assertTrue(version.stable_allowed("1.0", None))   # no stable release yet
        self.assertTrue(version.stable_allowed("1.10", "1.1"))

    def test_same_version_refused(self):
        self.assertFalse(version.stable_allowed("1.0", "1.0"))

    def test_lower_version_refused(self):
        self.assertFalse(version.stable_allowed("1.0", "1.1"))
        self.assertFalse(version.stable_allowed("1.1", "1.1.1"))
        self.assertFalse(version.stable_allowed("1.9", "1.10"))  # numbers, not text

    def test_parse(self):
        self.assertEqual(version.parse_version("1.10.2"), (1, 10, 2))
        self.assertEqual(version.parse_version("1.1"), (1, 1, 0))
        self.assertIsNone(version.parse_version(".63"))  # the old style: no version
        self.assertIsNone(version.parse_version(""))



class PromotedRelease(unittest.TestCase):
    """A promotion publishes files built earlier: the version inside that release counts, not the one
    configure.h has now."""

    def run_cli(self, *args):
        out = io.StringIO()
        with contextlib.redirect_stdout(out), contextlib.redirect_stderr(io.StringIO()):
            rc = version.main([str(CONFIGURE), *args])
        return rc, out.getvalue()

    def test_names_follow_the_release(self):
        rc, out = self.run_cli("--release-version", "0.8")
        self.assertEqual(rc, 0)
        self.assertIn("version=0.8\n", out)
        self.assertRegex(out, r"name_stable=v0\.8 \(Build \d+\)\n")

    def test_check_uses_the_release(self):
        rc, _ = self.run_cli("--release-version", "0.8", "--previous-stable", "0.8")
        self.assertEqual(rc, 1)
        rc, _ = self.run_cli("--release-version", "0.8", "--previous-stable", "0.7")
        self.assertEqual(rc, 0)


class WhatsNew(unittest.TestCase):
    """CI takes a build's "What's new" from the line starting with "<build>: "; a line without it is
    never used (the release then says only "Firmware v…")."""

    def test_every_line_names_its_build(self):
        path = CONFIGURE.parent / ".github" / "whats_new.txt"
        lines = [l for l in path.read_text(encoding="utf-8").splitlines() if l.strip() and not l.startswith("#")]
        bad = [l[:40] for l in lines if not re.match(r"^\d+: ", l)]
        self.assertEqual(bad, [])

    def test_the_current_build_has_a_line(self):
        build = version.read_configure(CONFIGURE.read_text(encoding="utf-8"))["build"]
        path = CONFIGURE.parent / ".github" / "whats_new.txt"
        self.assertIn("\n%d: " % build, "\n" + path.read_text(encoding="utf-8"))

if __name__ == "__main__":
    unittest.main()
