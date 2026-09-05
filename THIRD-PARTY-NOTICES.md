# Third-party notices

This project includes code from the following third parties:

## qtermwidget (vendored in `src/lib/`)

- Source: https://github.com/lxqt/qtermwidget
- License: GNU General Public License version 2 or later (GPL-2.0-or-later)
  with an exception allowing use under the LGPL as documented in the header
  of each file (`src/lib/qtermwidget.h`).
- The library is compiled into the application; its keyboard layouts and
  color schemes are installed under
  `<datadir>/totalcommander/qtermwidget/`.

Note: because the vendored qtermwidget is GPL-2.0-or-later, this project's
own code is effectively distributed under GPL-compatible terms despite
`LICENSE.md` describing MIT for the project's original code. Verify the
combined licensing before any distribution.
