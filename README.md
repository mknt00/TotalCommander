# Total Commander for Linux

Total Commander is a file manager application for Linux with a dual-panel interface, similar to the popular Windows file manager.

## Features

- Dual-panel interface with tabs for file management
- File operations (copy, move, delete, rename) with background workers, progress display, and safe staged overwrites
- Trash support (XDG trash), directory sizes, bookmarks, file search
- ZIP create/extract plus tar/7z/rar extraction (requires unrar/7z for those formats)
- Built-in text editor, large-file viewer, diff, checksum, batch rename, and split/merge tools
- Embedded terminal (vendored qtermwidget)
- Localization support (English and complete Chinese)
- Customizable UI with themes and an enhanced command line bar showing both panel directories

> Note: Network transfer (FTP/SFTP) and the plugin system are **not
> implemented yet** — placeholders fail honestly instead of simulating
> success.

## Installation

### From Source

1. Clone the repository:
   ```
   git clone https://github.com/totalcommander/totalcommander-linux.git
   cd totalcommander-linux
   ```

2. Build the project (Qt 6 and QuaZip-Qt6 required):
   ```
   cmake -S . -B build
   cmake --build build
   ```

3. Run tests (optional):
   ```
   ctest --test-dir build --output-on-failure
   ```

4. Install:
   ```
   sudo cmake --install build
   ```

## Usage

Run Total Commander:
```
totalcommander
```

## Building from Source

To build Total Commander from source, you'll need:

- Qt 6 (Core, Widgets, Network, LinguistTools)
- QuaZip-Qt6
- CMake 3.16 or newer
- C++17 compiler (GCC or Clang)

### Build Steps

1. Create a build directory and configure:
   ```
   cmake -S . -B build
   ```

2. Compile:
   ```
   cmake --build build
   ```

3. Install (optional):
   ```
   sudo cmake --install build
   ```

## Contributing

We welcome contributions to Total Commander. Please see our CONTRIBUTING.md for more information.

## License

See LICENSE.md; the vendored qtermwidget is GPL-2.0-or-later — see THIRD-PARTY-NOTICES.md.
