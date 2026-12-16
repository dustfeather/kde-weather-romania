# Security policy

## Reporting a vulnerability

**Do not open a public issue** for anything security-sensitive. Use GitHub's
private vulnerability reporting instead:

1. Go to <https://github.com/dustfeather/kde-weather-romania/security/advisories/new>.
2. Describe the issue, the affected version or commit, and how to reproduce it.

You should get an acknowledgement within 7 days. Once a fix is released, the
advisory is published with credit to you, unless you ask not to be named.

Ordinary bugs, including a crash that has no security impact, belong in a
regular issue.

## Supported versions

Only the latest commit on `main` gets fixes. There are no release branches.

## Threat model

The plugin runs inside `plasmashell`, which has the full privileges of your
desktop session. Its only input is the network: two HTTPS endpoints on
`www.meteoromania.ro`, fetched with KIO.

In scope:

- Anything a hostile or compromised response from those endpoints can make the
  plugin do: crash or hang `plasmashell`, read out of bounds, use unbounded
  memory, or inject markup into the widget.
- The plugin contacting a host other than `www.meteoromania.ro`, or fetching
  over plain HTTP.
- `scripts/check.sh`, `.githooks/pre-push` and the CI workflow running code
  they should not, for example from a crafted file name or branch name.

Out of scope:

- The accuracy of ANM's weather data. Report wrong forecasts to ANM.
- Vulnerabilities in Qt, KDE Frameworks, Plasma or the weather widget itself.
  Report those to [KDE](https://kde.org/info/security/).
- Attacks that already require write access to your home directory or to
  `/usr/lib`. Anyone with that access can replace the plugin outright.

## Handling of data

The plugin sends no personal data. Its requests carry no cookies and no
location: it downloads the whole station list and picks your station locally.
It stores nothing on disk beyond the widget's normal settings.
