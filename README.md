# tortoise

A BitTorrent client 🐢

## Build

Install Conan 2, then install the project dependencies and configure/build with CMake:

```sh
conan profile detect --force
conan install . --output-folder=build --build=missing
cmake -S . -B build -DCMAKE_TOOLCHAIN_FILE=build/conan_toolchain.cmake
cmake --build build
ctest --test-dir build --output-on-failure
```

For Windows, set the Conan host profile to C++20 when installing dependencies:

```powershell
conan install . --output-folder=build --build=missing -s:h compiler.cppstd=20
```

## Supported extensions

| BEP | Title                       
|-----|-----------------------------
|12   | Multitracker Metadata Extension
|15   | UDP Tracker Protocol
|23   | Tracker Returns Compact Peer Lists