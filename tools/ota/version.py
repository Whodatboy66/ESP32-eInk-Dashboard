#!/usr/bin/env python3
"""The release version from configure.h, for CI (.github/workflows/compile.yml).

The version people see is "<major>.<minor>", plus ".<patch>" when it isn't 0 (FW_MAJOR, FW_MINOR,
FW_PATCH); the build number (FW_BUILD) orders the updates and names the release tag
("firmware-.<build>").

  python3 tools/ota/version.py configure.h
      prints build=, version=, tag=, name_beta=, name_stable= (lines for $GITHUB_OUTPUT)
  python3 tools/ota/version.py configure.h --previous-stable 1.0
      exits 1 unless this version is higher than the latest stable release's
  --release-version 0.9
      the version of an existing release (a promotion publishes files built earlier): used for the
      names and the check instead of configure.h's
"""
import argparse
import re
import sys

NAMES = {"build": "FW_BUILD", "major": "FW_MAJOR", "minor": "FW_MINOR", "patch": "FW_PATCH"}


def read_configure(text):
    """The four numbers of configure.h as ints; ValueError if one is missing."""
    out = {}
    for key, macro in NAMES.items():
        m = re.search(r"^#define\s+%s\s+(\d+)\b" % macro, text, re.M)
        if not m:
            raise ValueError("%s not found in configure.h" % macro)
        out[key] = int(m.group(1))
    return out


def version_text(major, minor, patch):
    return "%d.%d.%d" % (major, minor, patch) if patch else "%d.%d" % (major, minor)


def release_name(version, build, beta):
    return "v%s (Build %d%s)" % (version, build, ", beta" if beta else "")


def parse_version(text):
    """(major, minor, patch) of "1.10" / "1.10.2"; None for anything else (e.g. ".63", a release from
    before the version numbers)."""
    m = re.fullmatch(r"(\d+)\.(\d+)(?:\.(\d+))?", (text or "").strip())
    return (int(m.group(1)), int(m.group(2)), int(m.group(3) or 0)) if m else None


def stable_allowed(version, previous_stable):
    """True when version is higher than the previous stable release's (or that one has none)."""
    prev = parse_version(previous_stable)
    new = parse_version(version)
    return prev is None or (new is not None and new > prev)


def main(argv=None):
    p = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    p.add_argument("configure", help="path to configure.h")
    p.add_argument("--previous-stable", help="the version of the latest stable release")
    p.add_argument("--release-version", help="the version inside the release (a promotion)")
    a = p.parse_args(argv)
    try:
        v = read_configure(open(a.configure, encoding="utf-8").read())
    except (OSError, ValueError) as e:
        print("version.py: %s" % e, file=sys.stderr)
        return 1
    text = a.release_version or version_text(v["major"], v["minor"], v["patch"])
    if a.previous_stable is not None:
        if not stable_allowed(text, a.previous_stable):
            print("v%s is not higher than the latest stable release (v%s): raise FW_MINOR or FW_PATCH and "
                  "FW_BUILD, let the new beta publish, then promote that one" % (text, a.previous_stable), file=sys.stderr)
            return 1
        return 0
    print("build=%d" % v["build"])
    print("version=%s" % text)
    print("tag=firmware-.%d" % v["build"])
    print("name_beta=%s" % release_name(text, v["build"], True))
    print("name_stable=%s" % release_name(text, v["build"], False))
    return 0


if __name__ == "__main__":
    sys.exit(main())
