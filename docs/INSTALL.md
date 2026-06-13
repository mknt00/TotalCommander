# Installing Total Commander for Linux

## Prerequisites

Total Commander requires the following libraries and tools:
- Qt 5 or Qt 6
- CMake 3.16 or newer
- C++ compiler (GCC or Clang)

## Building from Source

1. Clone the repository:
   ```bash
   git clone https://github.com/totalcommander/totalcommander-linux.git
   cd totalcommander-linux
   ```

2. Create build directory:
   ```bash
   mkdir build && cd build
   ```

3. Configure with CMake:
   ```bash
   cmake ..
   ```

4. Compile:
   ```bash
   make
   ```

5. Install (optional):
   ```bash
   sudo make install
   ```

## Installing Pre-built Packages

If you prefer to install a pre-built package, check the releases page for available binaries.

## Platform Specific Notes

### Ubuntu/Debian
```bash
sudo apt-get install qt5-default cmake build-essential
```

### Fedora
```bash
sudo dnf install qt5-qtbase-devel cmake gcc-c++
```

### Arch Linux
```bash
sudo pacman -S qt5 cmake gcc
```

## Testing the Build

After building, you can test the application:
```bash
./totalcommander
```

If you encounter any issues, please check the logs or consult the documentation.