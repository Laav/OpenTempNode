#!/usr/bin/env python3
"""Tests for release_plan.py. Usage: python tools/test_release_plan.py"""
import unittest

from release_plan import plan

INI = "[common]\nfw_version = OTN-1.6.0\n"
LOG = "# Changelog\n\n## `OTN-1.6.0` (stable)\n\n## `OTN-1.5.4` (stable)\n"
TAGS = ["OTN-1.5.3", "OTN-1.5.4"]
MAIN = "refs/heads/main"


class ReleasePlanTest(unittest.TestCase):
    def test_merge_with_a_new_version_publishes(self):
        self.assertEqual(plan(MAIN, "OTN-1.6.0\n", INI, LOG, TAGS), (True, "OTN-1.6.0"))

    def test_existing_version_is_never_published_again(self):
        self.assertEqual(plan(MAIN, "OTN-1.5.4\n", INI, LOG, TAGS), (False, "OTN-1.5.4"))

    def test_tag_still_works(self):
        self.assertEqual(plan("refs/tags/OTN-1.6.0", "OTN-1.5.4", INI, LOG, TAGS + ["OTN-1.6.0"]),
                         (True, "OTN-1.6.0"))

    def test_prerelease(self):
        ini, log = INI.replace("1.6.0", "1.6.0-beta.1"), LOG.replace("1.6.0", "1.6.0-beta.1")
        self.assertEqual(plan(MAIN, "OTN-1.6.0-beta.1", ini, log, TAGS), (True, "OTN-1.6.0-beta.1"))

    def test_refused(self):
        for ref, release, ini, log in [
            (MAIN, "OTN-1.7.0", INI, LOG),                       # Not what the firmware says
            ("refs/tags/OTN-1.7.0", "OTN-1.6.0", INI, LOG),
            (MAIN, "OTN-1.6.0", INI, "# Changelog\n"),           # No release notes
            (MAIN, "", INI, LOG),
            (MAIN, "OTN-1.6.0\npublish=true", INI, LOG),
            ("refs/heads/feature", "OTN-1.6.0", INI, LOG),
        ]:
            with self.subTest(ref=ref, release=release), self.assertRaises(ValueError):
                plan(ref, release, ini, log, TAGS)


if __name__ == "__main__":
    unittest.main()
