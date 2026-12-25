# test_build_trees.py
# SushiLog - https://github.com/SushiSystems/SushiLog
# Copyright (c) 2026-present Mustafa Garip & Sushi Systems
# Licensed under the Apache License 2.0. See LICENSE.
"""Tests the tree a build type and a sanitizer name."""

from __future__ import annotations

from pathlib import Path

import pytest

from sushilog.services import build_trees as build_trees_service
from sushilog.services.build_type import BuildType
from sushilog.services.sanitizer import Sanitizer

K_ROOT = Path("checkout")


@pytest.mark.small
class TestBuildDir:
    """The tree a build type and a sanitizer name."""

    @pytest.mark.parametrize("build_type", list(BuildType))
    def test_each_build_type_has_its_own_tree(self, build_type):
        expected = K_ROOT / "build" / f"default-{build_type.value}"

        assert build_trees_service.build_dir(K_ROOT, None, build_type) == expected

    def test_a_sanitizer_tree_is_named_by_sanitizer_and_type(self):
        tree = build_trees_service.build_dir(K_ROOT, Sanitizer.ADDRESS, BuildType.RELEASE)

        assert tree == K_ROOT / "build" / "asan-release"

    def test_an_explicit_build_dir_overrides_the_named_tree(self):
        tree = build_trees_service.build_dir(K_ROOT, None, BuildType.DEBUG, "build/pkg-x")

        assert tree == K_ROOT / "build" / "pkg-x"
