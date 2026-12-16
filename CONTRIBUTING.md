# Contributing

Thanks for helping. Bug reports, feed-change reports and pull requests are all
welcome. Please follow the [code of conduct](CODE_OF_CONDUCT.md).

## Before you start

- **Bugs and ideas:** open an issue with the matching template first. For a
  small, obvious fix you can go straight to a pull request.
- **ANM changed its feed:** use the "ANM feed changed" template and attach the
  response you got. That is the most likely way for this plugin to break.
- **Security issues:** never in a public issue. See [SECURITY.md](SECURITY.md).

## Setting up

You need Plasma 6.7's development headers and the lint tools. On Kubuntu:

```sh
sudo apt install cmake extra-cmake-modules g++ plasma-widgets-addons-dev \
  libkf6kio-dev libkf6i18n-dev libkf6unitconversion-dev libkf6coreaddons-dev \
  libkf6holidays-dev qt6-base-dev qt6-declarative-dev \
  clang-format clang-tidy shellcheck
# actionlint is not packaged: install the release binary from
# https://github.com/rhysd/actionlint/releases
git config core.hooksPath .githooks
```

The last command turns on the pre-push hook, which runs the full check before
every push. CI runs the same check inside the image built from `ci/Dockerfile`.
If you add a dependency, add it there and to the list above in the same commit.

## The check

```sh
scripts/check.sh                    # what CI and the pre-push hook run
ANM_LIVE_TESTS=1 scripts/check.sh   # also queries meteoromania.ro
```

It runs, in order:

1. clang-format, in KDE style (`.clang-format`)
2. shellcheck on `scripts/` and `.githooks/`
3. actionlint on `.github/workflows/`
4. a build with warnings treated as errors
5. clang-tidy (`.clang-tidy`)
6. the tests

To fix formatting in place, run `cmake --build build --target clang-format`.

Never skip the hook with `--no-verify`. If it is wrong, fix the hook in the
same pull request.

## Where things live

| Path | What it does |
|---|---|
| `src/anmdata.*` | Parses the ANM feeds. No network and no Plasma state. |
| `src/ion_anm.*` | The plugin: network requests and conversion to Plasma's weather types. |
| `tests/anmdatatest.cpp` | Parser tests against the saved responses in `tests/data/`. |
| `tests/plugintest.cpp` | Loads the built plugin; with `ANM_LIVE_TESTS=1`, also searches and fetches live. |

Put parsing changes in `anmdata` and test them there. Keep `ion_anm` as thin
glue.

## Common changes

- **A new forecast city in ANM's feed.** Add its coordinates to
  `forecastCities()` in `src/anmdata.cpp`. Until then the plugin cannot rank
  that city by distance, so stations near it get another city's forecast.
- **New condition wording.** Add the phrase to `conditionFor()` and a row to
  `conditionFor_data()` in the test. The order of the checks decides which
  phenomenon wins, so put the new phrase where its icon should rank.
- **Refreshing the fixtures.** Download both endpoints into `tests/data/` and
  update the expected values in `anmdatatest.cpp` in the same commit. The tests
  pin exact numbers from the saved responses on purpose.

## Pull requests

- Keep one change per pull request, and make sure `scripts/check.sh` passes.
- Add or update a test for every behaviour change.
- Write commit messages in the imperative ("Map hail to the hail icon"). Use
  the body to say why the change is needed.
- Fill in the pull request template. Say whether you ran the live test.

By contributing, you agree that your work is licensed under
[GPL-3.0-or-later](LICENSE).
