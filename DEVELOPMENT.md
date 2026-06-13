# Development Guide for Total Commander

This document provides information for developers working on the Total Commander project.

## Project Structure

```
totalcommander/
├── src/                 # Source code
├── resources/             # Resource files (translations, icons)
├── docs/                  # Documentation
├── tests/               # Test files
├── CMakeLists.txt       # CMake build configuration
├── README.md              # Project overview
└── LICENSE.md             # License information
```

## Building the Project

### Prerequisites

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

## Code Organization

### Core Components

1. **MainWindow**: Main application window with dual-panel interface
2. **PanelWidget**: Individual panel for file listing and navigation
3. **FileSystemManager**: Core file operations and management
4. **NetworkManager**: FTP/SFTP connectivity and management
5. **PluginManager**: Plugin loading and execution
6. **LocalizationManager**: Language switching and resource loading
7. **SettingsManager**: Configuration and preferences handling

### File Operations

The `FileSystemManager` class handles all file system operations including:
- Copying files and directories
- Moving files and directories
- Deleting files and directories
- Creating directories
- Checking file/directory existence

### Network Support

The `NetworkManager` class provides:
- FTP connection support
- SFTP connection support (planned)
- File transfer operations
- Directory listing
- File deletion and creation

## Testing

The project uses Qt's testing framework for unit tests. Tests are located in the `tests/` directory and can be run with:

```
cd build
make
make test
```

## Internationalization

The application supports multiple languages through Qt's translation system:
- English (default)
- Chinese

Translations are managed through `.ts` files in the `resources/translations/` directory.

## Plugin Architecture

Total Commander supports a plugin architecture that allows extending functionality:
- Plugins are loaded dynamically
- Plugins must follow a specific interface
- Plugins can add new features to the UI or functionality

## Contributing

See CONTRIBUTING.md for information about contributing to this project.

## Debugging

For debugging, you can compile with debug symbols:

```
cmake -DCMAKE_BUILD_TYPE=Debug ..
```

## Release Process

1. Update version numbers in CMakeLists.txt
2. Update documentation
3. Run all tests
4. Create release build
5. Package for distribution