# test_tier_table.py
# SushiLog - https://github.com/SushiSystems/SushiLog
# Copyright (c) 2026-present Mustafa Garip & Sushi Systems
# Licensed under the Apache License 2.0. See LICENSE.
"""Tests that the checkers' tier order in tools/settings.py matches cmake/SushiLogTiers.cmake."""

from __future__ import annotations

import re
import sys
import unittest
from pathlib import Path

K_ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(K_ROOT / "tools"))

import settings  # noqa: E402

K_TEST_SIZE = "medium"
K_TIERS_FILE = K_ROOT / "cmake" / "SushiLogTiers.cmake"
K_COMMENT = re.compile(r"#[^\n]*")


def _read_cmake_list(text: str, name: str) -> list[str]:
    """Returns the items of the CMake list *name* that a ``set(...)`` call in *text* writes.

    Raises:
        ValueError: when no live ``set(...)`` call writes *name*.
    """
    found = re.search(rf"\bset\(\s*{re.escape(name)}\s+([^)]*)\)", K_COMMENT.sub("", text))
    if found is None:
        raise ValueError(f"no set({name} ...) in the text")
    return found.group(1).split()


def _pair_items(items: list[str]) -> list[tuple[str, str]]:
    """Returns the items of a module table as consecutive pairs, module first and tier second."""
    return list(zip(items[0::2], items[1::2], strict=True))


class CmakeListTest(unittest.TestCase):
    """Checks how one named list is read out of the text of a CMake file."""

    K_TEST_SIZE = "small"

    def test_read_cmake_list_reads_only_the_named_list(self) -> None:
        """Returns the items of the list it names, and not those of another list in the text."""
        text = "set(SUSHILOG_TIER_ORDER\n    core\n    foundation)\nset(OTHER a b)\n"
        self.assertEqual(_read_cmake_list(text, "SUSHILOG_TIER_ORDER"), ["core", "foundation"])

    def test_read_cmake_list_ignores_a_set_call_in_a_comment(self) -> None:
        """Skips a commented set(...) call, so only the live list is read."""
        self.assertEqual(_read_cmake_list("# set(LIST ghost)\nset(LIST real)\n", "LIST"), ["real"])

    def test_read_cmake_list_refuses_a_text_without_the_list(self) -> None:
        """Raises ValueError for a name the text does not set."""
        with self.assertRaises(ValueError):
            _read_cmake_list("set(OTHER a)\n", "SUSHILOG_TIER_ORDER")

    def test_pair_items_reads_module_and_tier_as_consecutive_pairs(self) -> None:
        """Pairs the items two by two, module first and tier second."""
        self.assertEqual(_pair_items(["text", "core", "log", "foundation"]),
                         [("text", "core"), ("log", "foundation")])


class TierTableTest(unittest.TestCase):
    """Checks the tier order in settings.py and the module folders against the CMake file."""

    K_TEST_SIZE = "medium"

    def test_tier_order_matches_the_cmake_table(self) -> None:
        """Holds the tiers of SUSHILOG_TIER_ORDER in the same order."""
        text = K_TIERS_FILE.read_text(encoding="utf-8")
        declared = _read_cmake_list(text, "SUSHILOG_TIER_ORDER")
        self.assertEqual(list(settings.K_TIER_ORDER), declared)

    def test_module_folders_match_the_cmake_table(self) -> None:
        """Finds each module of SUSHILOG_MODULE_TIERS under its tier, and no other folder."""
        text = K_TIERS_FILE.read_text(encoding="utf-8")
        items = _read_cmake_list(text, "SUSHILOG_MODULE_TIERS")
        declared = {f"{tier}/{module}" for module, tier in _pair_items(items)}
        folders = {
            f"{folder.parent.name}/{folder.name}"
            for folder in (K_ROOT / "modules").glob("*/*") if folder.is_dir()
        }
        self.assertEqual(folders, declared)


if __name__ == "__main__":
    unittest.main()
