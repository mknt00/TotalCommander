# Development Guide for Total Commander

This document provides information for developers working on the Total Commander project.

## Project Structure

```
totalcommander/
├── src/                 # Source code (src/lib contains the vendored qtermwidget)
├── resources/           # Resource files (translations, icons, .desktop)
├── docs/                # Documentation
├── tests/               # Qt Test unit tests
├── .github/workflows/   # CI (build + ctest)
├── CMakeLists.txt       # CMake build configuration
├── README.md            # Project overview
├── LICENSE.md           # License information
└── THIRD-PARTY-NOTICES.md  # Licensing of vendored code
```

## Building the Project

### Prerequisites

- Qt 6 (Core, Widgets, Network, LinguistTools)
- QuaZip-Qt6 (package `libquazip1-qt6-dev` on Debian/Ubuntu)
- CMake 3.16 or newer
- C++17 compiler (GCC or Clang)

### Build Steps

1. Configure:
   ```
   cmake -S . -B build
   ```

2. Compile:
   ```
   cmake --build build
   ```

3. Run from the build directory:
   ```
   ./build/TotalCommander/bin/TotalCommander   # or build/TotalCommander
   ```

4. Install (optional):
   ```
   sudo cmake --install build
   ```

### Options

- `-DTOTALCOMMANDER_BUILD_TESTS=ON` (default: ON) — build the unit tests
- `-DTOTALCOMMANDER_WARNINGS_AS_ERRORS=ON` — fail the build on compiler warnings

The app-code sources compile with `-Wall -Wextra -Wpedantic` (warnings are
not errors by default). The vendored qtermwidget under `src/lib` is excluded
from the warning flags.

## Code Organization

### Core Components

1. **MainWindow**: Main window with dual-panel interface, menus, command bar
2. **PanelWidget**: One file panel (model/view listing, background file
   operations, trash, clipboard, directory sizes). Each tab in a side hosts a
   PanelWidget.
3. **PanelTabWidget**: Tabbed container for panels; emits `panelCreated` so
   MainWindow can wire up every panel (settings persistence, column sync).
4. **FileOpWorker** (`src/fileopworker.cpp`): Copy/move/delete on a worker
   thread — staged overwrites (temp file + rename), atomic renames for
   same-filesystem moves, symlink-loop guards, trash handling.
5. **ArchiveWorker** (`src/archiveworker.cpp`): ZIP create/extract (QuaZip)
   plus unrar/7z/tar extraction, cancellable, with zip-slip protection.
6. **LocalizationManager**: Loads `.qm` translations from the embedded
   `:/i18n/` resources.
7. **SettingsManager**: Configuration and preferences handling.
8. **ThemeManager / FontManager**: Styling.

### Status of optional features

- **Network (FTP/SFTP)**: NOT implemented. `NetworkManager` is an honest
  placeholder — every operation fails rather than simulating success.
- **Plugins**: `PluginManager` is scaffolding (no plugin interface yet).

## Testing

The project uses Qt Test. Tests live in `tests/` and run with:

```
cmake --build build
ctest --test-dir build --output-on-failure
```

CI (GitHub Actions) builds the project and runs ctest on every push.

## Internationalization

The application supports multiple languages through Qt's translation system:
- English (default)
- Chinese (partial — see `resources/translations/totalcommander_zh.ts`)

Translations are managed through `.ts` files in `resources/translations/`;
`qt6_add_translations` embeds the compiled `.qm` files under `:/i18n/`.

## Contributing

See CONTRIBUTING.md for information about contributing to this project.

## Debugging

For debugging, you can compile with debug symbols:

```
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build
```

## Release Process

1. Update the version in `project(TotalCommander VERSION ...)` in CMakeLists.txt
2. Update documentation
3. Run all tests (`ctest --test-dir build`)
4. Create a release build and package (`.desktop` file and icons are installed
   by the install rules)
