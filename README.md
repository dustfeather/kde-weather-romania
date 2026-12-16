# kde-weather-romania

A weather provider for the KDE Plasma 6 **Weather Report** widget that uses
data from the Romanian National Meteorological Administration
([ANM, meteoromania.ro](https://www.meteoromania.ro/)).

Once it is installed, **ANM Romania** shows up in the widget's provider list
next to BBC, DWD and the other built-in providers.

## What it shows

| Data | ANM feed | Notes |
|---|---|---|
| Current conditions | `starea-vremii` | Updated hourly from 163 stations: temperature, humidity, pressure and its trend, wind, cloud cover, weather phenomenon. |
| 5-day forecast | `prognoza-orase` | Daily low and high with a description. ANM publishes it only for a few cities, so the plugin uses the one closest to your station. The credit line names that city. |

Condition text is shown in Romanian, as ANM publishes it. Shared labels such
as "Today" and "Rising" use the stock widget's translations.

ANM does not document these feeds, so they may change without notice.

## Requirements

Plasma 6.7 (built and tested on 6.7.5). It uses the typed weather ion API
from `plasma-widgets-addons-dev`; Plasma releases with the older
data-engine API cannot load it. On Kubuntu:

```sh
sudo apt install cmake extra-cmake-modules g++ plasma-widgets-addons-dev \
  libkf6kio-dev libkf6i18n-dev libkf6unitconversion-dev libkf6coreaddons-dev \
  libkf6holidays-dev qt6-declarative-dev
```

## Build and install

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=/usr -DBUILD_TESTING=OFF
cmake --build build -j6
sudo cmake --install build
```

Then log out and back in, or restart Plasma with
`systemctl --user restart plasma-plasmashell`.

To use it, open the widget's settings and go to **Location**. Under
**Select weather services providers**, tick **ANM Romania**, then search for
your town or station name (for example `baneasa` or `sibiu`).

Plasma updates can change the plugin ABI. If the provider disappears after an
upgrade, rebuild and reinstall it.

To uninstall:

```sh
sudo rm /usr/lib/x86_64-linux-gnu/qt6/plugins/plasma/weather_ions/anm.so
```

## Development

The feed parsing lives in `src/anmdata.*` and has no network or Plasma state,
so it is unit-tested against responses saved in `tests/data/`. `src/ion_anm.*`
handles the network requests and the conversion to Plasma's types.

Run the full quality gate (clang-format, shellcheck, actionlint, a `-Werror`
build, clang-tidy and the tests) with the commands below. It also needs
`sudo apt install clang-format clang-tidy shellcheck qt6-base-dev` and the
[actionlint](https://github.com/rhysd/actionlint/releases) binary. See
[CONTRIBUTING.md](CONTRIBUTING.md) for the full workflow.

```sh
scripts/check.sh
ANM_LIVE_TESTS=1 scripts/check.sh   # also queries meteoromania.ro
```

The same gate runs as a pre-push hook. Enable it once per clone:

```sh
git config core.hooksPath .githooks
```

Format the sources in place with `cmake --build build --target clang-format`.

Debug logging: `QT_LOGGING_RULES="org.kde.weather.ion.anm.debug=true"`.

## License

GPL-3.0-or-later. Weather data copyright ANM.
