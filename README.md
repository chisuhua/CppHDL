# CppHDL

This repository is a collection of C++ libraries for high-level hardware description (HDL) development. The main purpose is to create a robust and efficient toolset for developing complex HDL designs using C++23, CMake, and Catch2.

## Key Technologies
- C++23: The primary programming language used for developing the libraries.
- CMake: A build system for managing dependencies and building the project.
- Catch2: A testing framework used for validating all components.

## Architecture Overview
The repository is organized into several components:

- **AST (Abstract Syntax Tree)**: Defines the internal structure of HDL designs.
- **CodeGen**: Converts AST nodes into C++ code for generating complex designs.
- **Core**: Provides the low-level components necessary for HDL design.
- **Device**: Simulates HDL designs in a robust manner.
- **IO**: Handles various communication protocols used in HDL designs.
- **Simulator**: The main execution environment for the repository.
- **Module**: Contains user-defined HDL modules, facilitating complex design development.

## Directory Structure
- **./.gitignore**: Specifies files and directories to be ignored in version control.
- **./build.sh**: Automates the build process.
- **./CMakeLists.txt**: Configures the CMake build system.
- **./docs**: Contains documentation files.
- **./examples**: Sample implementations of various HDL designs.
- **./include**: Header files for the project's components.
- **./samples**: More detailed sample implementations.
- **./src**: Source files for the project's components.
- **./tests**: Test files using Catch2.

## Documentation

For detailed documentation, please refer to the following guides in the `docs/` directory:

- **[Documentation Hub](docs/README.md)**: The single entry point for all current documentation (user / developer / architecture / ADR / archived)
- **[Usage Guide Index](docs/usage_guide/README.md)**: Entry point of the user-facing guides (simulator API / component design / bundle patterns / testbench / Verilator backend / Stream-Flow comparison / Stream components)
- **[Stream Components & Complex Designs](docs/usage_guide/07-stream-components.md)**: Guide to `ch_stream` components (FIFO / pipe / fork / join / mux / arbiter / width adapter / transaction) and composing them into larger dataflow designs
- **[Stream/Flow Usage Comparison](docs/usage_guide/06-spinalhdl-comparison.md)**: Comparison between CppHDL and SpinalHDL Stream/Flow usage patterns
- **[Bundle Usage Patterns](docs/usage_guide/03-bundle-patterns.md)**: Guide for using Bundle types
- **[Stream Connection Features Comparison](docs/archive/spinalhdl-comparison/SpinalHDL_Stream_Connection_Features_Comparison.md)**: Comprehensive comparison of SpinalHDL Stream connection operators and CppHDL ch_stream connection operations (连接功能对比) — *archived*
- **[Stream Operators Implementation](docs/archive/spinalhdl-comparison/SpinalHDL_Stream_Operators_Implementation.md)**: Implementation of SpinalHDL-like stream operators in CppHDL (操作符实现) — *archived*

## Usage
To build and run the project:

CppHDL vendors Verilator as a git submodule. After cloning:

```bash
./scripts/init-submodules.sh    # convenience wrapper (runs git submodule update --init --recursive + sanity check)
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j$(nproc) --target verilator   # 10-30 min cold
cmake --build build -j$(nproc)
```

To skip the Verilator build:

```bash
# Note: if the build dir was previously configured with the default
# BUILD_VERILATOR=ON, 'rm -rf build' first — CMake caches the old option.
cmake -B build -DBUILD_VERILATOR=OFF
```

See `docs/developer_guide/verilator-integration.md` for full details.

To review the code for potential issues:

```bash
/continue/review
```

## Development Environment
Set up a development environment by ensuring you have:

- C++23 compiler
- CMake installed
- Catch2 library included

## Lint and Format
Use `clang-format` to format your code:

```bash
clang-format -i <filename>
```

Use `cpplint` to check for style and syntax issues:

```bash
cpplint <filename>
```