# tortoise

A BitTorrent client 🐢

## Build

Install Conan 2 and CMake 3.15 or newer, then install the project dependencies and configure/build with CMake:

```sh
conan profile detect --force
conan install . --output-folder=build --build=missing -s:h compiler.cppstd=20
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DCMAKE_TOOLCHAIN_FILE=build/conan_toolchain.cmake
cmake --build build
ctest --test-dir build --output-on-failure
```

For a Debug build, use a separate build directory and matching Conan profile:

```sh
conan install . --output-folder=build-debug --build=missing -s:h compiler.cppstd=20 -s:h build_type=Debug
cmake -S . -B build-debug -DCMAKE_BUILD_TYPE=Debug -DCMAKE_TOOLCHAIN_FILE=build-debug/conan_toolchain.cmake
cmake --build build-debug
ctest --test-dir build-debug --output-on-failure
```

On Windows, set the Conan host profile to C++20. For a Windows Debug build, also select the Debug build type and MSVC runtime:

```powershell
conan install . --output-folder=build-debug --build=missing -s:h compiler.cppstd=20 -s:h build_type=Debug -s:h compiler.runtime_type=Debug
cmake -S . -B build-debug -DCMAKE_TOOLCHAIN_FILE=build-debug/conan_toolchain.cmake
cmake --build build-debug --config Debug
ctest --test-dir build-debug -C Debug --output-on-failure
```

## Supported extensions

| BEP | Title                       
|-----|-----------------------------
|12   | Multitracker Metadata Extension
|15   | UDP Tracker Protocol
|23   | Tracker Returns Compact Peer Lists