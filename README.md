# Total Commander for Linux

Total Commander is a file manager application for Linux with a dual-panel interface, similar to the popular Windows file manager.

## Features

- Dual-panel interface for file management
- File operations (copy, move, delete, rename)
- Network support (FTP/SFTP)
- Plugin architecture
- Localization support (English and Chinese)
- Customizable UI with enhanced command line bar showing both panel directories

## Installation

### From Source

1. Clone the repository:
   ```
   git clone https://github.com/totalcommander/totalcommander-linux.git
   cd totalcommander-linux
   ```

2. Build the project:
   ```
   mkdir build
   cd build
   cmake ..
   make
   ```

3. Install:
   ```
   sudo make install
   ```

## Usage

Run Total Commander:
```
totalcommander
```

## Building from Source

To build Total Commander from source, you'll need:

- Qt 5 or Qt 6
- CMake 3.16 or newer
- C++ compiler (GCC or Clang)

### Build Steps

1. Create build directory:
   ```
   mkdir build && cd build
   ```

2. Configure with CMake:
   ```
   cmake ..
   ```

3. Compile:
   ```
   make
   ```

4. Install (optional):
   ```
   sudo make install
   ```

## Contributing

We welcome contributions to Total Commander. Please see our CONTRIBUTING.md for more information.