#!/usr/bin/env bash
# SPDX-FileCopyrightText: 2026 Catalin Teodorescu
# SPDX-License-Identifier: GPL-3.0-or-later
#
# Full quality gate: formatting, static analysis, warning-free build, tests.
# Run by the pre-push hook; safe to run by hand.
#   ANM_LIVE_TESTS=1 scripts/check.sh   also queries meteoromania.ro

set -euo pipefail

root="$(git rev-parse --show-toplevel)"
cd "$root"
build="$root/build-check"
jobs=6

step() { printf '\n==> %s\n' "$*"; }

mapfile -t cxx < <(git ls-files --cached --others --exclude-standard 'src/*.cpp' 'src/*.h' 'tests/*.cpp' 'tests/*.h')
mapfile -t shell < <(git ls-files --cached --others --exclude-standard 'scripts/*.sh' '.githooks/*')

step "clang-format"
clang-format --dry-run --Werror "${cxx[@]}"

step "shellcheck"
shellcheck "${shell[@]}"

step "actionlint"
# actionlint quietly skips its shell checks when shellcheck is missing; the step above already required it.
actionlint

step "configure"
cmake -S . -B "$build" -DCMAKE_BUILD_TYPE=Debug -DANM_WERROR=ON -DBUILD_TESTING=ON >/dev/null

step "build (-Werror)"
cmake --build "$build" -j"$jobs"

step "clang-tidy"
mapfile -t units < <(git ls-files --cached --others --exclude-standard 'src/*.cpp' 'tests/*.cpp')
if ! tidy_out="$(clang-tidy -p "$build" --quiet --extra-arg=-Wno-unknown-warning-option "${units[@]}" 2>&1)"; then
    grep -v 'warnings generated' <<<"$tidy_out" >&2
    exit 1
fi

step "tests"
ctest --test-dir "$build" --output-on-failure -j"$jobs"

printf '\nAll checks passed.\n'
