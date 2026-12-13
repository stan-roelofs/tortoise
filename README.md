# tortoise

A C++20 BitTorrent library and terminal application for downloading `.torrent` files.

## Supported

- Single-file and multi-file torrents
- Loading torrents from files or streams
- HTTP, HTTPS, and UDP trackers
- BEP 12 tracker tiers and failover
- BEP 23 compact peer lists
- IPv4 and IPv6 peer connections
- Standard TCP peer handshakes and piece/block transfer
- Piece SHA-1 verification
- Resuming complete pieces already present on disk
- Download/upload statistics and session events

## Not currently supported

- Magnet links and DHT
- Peer exchange or local peer discovery
- Incoming peer connections
- Protocol encryption
- Upload/seeding support
- Optional peer extensions
- Rarest-first piece selection
- A graphical interface
- Selecting individual files in a multi-file torrent

The terminal app handles one torrent and writes downloaded files to the current directory.

## Build

Requires CMake 3.15+, Conan 2, and a C++20 compiler.

```sh
conan profile detect --force
conan install . --output-folder=build --build=missing -s:h compiler.cppstd=20
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DCMAKE_TOOLCHAIN_FILE=build/conan_toolchain.cmake
cmake --build build
ctest --test-dir build --output-on-failure
```

For a Debug build, use `build-debug` and `-s:h build_type=Debug` in the Conan command.
On Windows Debug builds, also use `-s:h compiler.runtime_type=Debug`.

The project builds the `tortoise` library and `tortoise_app` executable by default.
Use `-DTORTOISE_BUILD_APP=OFF` or `-DTORTOISE_BUILD_TESTS=OFF` to disable either.

## Run

```sh
./build/tortoise_app/tortoise_app path/to/file.torrent
```

Progress is displayed in the terminal. Detailed logs are written to `tortoise.log`.

![app](app.png)

## Library

Public headers are under `include/tortoise/`. The main API is:

- `Session`: manage torrents and process events
- `LoadTorrent`: load metadata from a file or stream
- `TorrentParameters`: configure the save path and peer limits
- `TorrentHandle`: start or stop a torrent and read state/statistics
- `event::*`: torrent, peer, and piece callbacks
