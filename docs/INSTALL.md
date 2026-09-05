# Installing Total Commander for Linux

## Prerequisites

Total Commander requires the following libraries and tools:
- Qt 6 (Core, Widgets, Network, LinguistTools)
- QuaZip-Qt6
- CMake 3.16 or newer
- C++17 compiler (GCC or Clang)

## Building from Source

1. Clone the repository:
   ```bash
   git clone https://github.com/totalcommander/totalcommander-linux.git
   cd totalcommander-linux
   ```

2. Configure and compile:
   ```bash
   cmake -S . -B build
   cmake --build build
   ```

3. Install (optional):
   ```bash
   sudo cmake --install build
   ```

   This installs the executable to `bin/`, a `.desktop` launcher and icon to
   the appropriate `share/` locations, and the terminal data files.

## Installing Pre-built Packages

If you prefer to install a pre-built package, check the releases page for available binaries.

## Platform Specific Notes

### Ubuntu/Debian
```bash
sudo apt-get install qt6-base-dev qt6-tools-dev qt6-l10n-tools libquazip1-qt6-dev cmake build-essential
```

### Fedora
```bash
sudo dnf install qt6-qtbase-devel qt6-qttools-devel quazip-qt6-devel cmake gcc-c++
```

### Arch Linux
```bash
sudo pacman -S qt6-base qt6-tools quazip-qt6 cmake gcc
```

## Testing the Build

After building, you can run the application directly from the build tree:
```bash
./build/TotalCommander
```

Run the unit tests with:
```bash
ctest --test-dir build --output-on-failure
```

If you encounter any issues, please check the logs or consult the documentation.
