# Build the driver from source

The driver is built with CMake on Linux and Windows. The VSCP common code, [spdlog](https://github.com/gabime/spdlog) and [nlohmann/json](https://github.com/nlohmann/json) are fetched by CMake (`FetchContent`): you need a compiler, CMake, OpenSSL and expat.

## Linux

Install the prerequisites (Debian/Ubuntu shown):

```bash
sudo apt update
sudo apt install build-essential cmake libssl-dev libexpat1-dev pandoc
```

pandoc is optional; it makes the man page.

Build:

```bash
git clone https://github.com/grodansparadis/vscpl2drv-parallel.git
cd vscpl2drv-parallel
./build-unix.sh
```

or by hand:

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
```

The driver is *build/libvscpl2drv-parallel.so*. Install it with

```bash
sudo cmake --install build
```

and make packages (Debian, RPM, TGZ, ZIP) with

```bash
cd build
cpack
```

## Windows

The Windows build uses [vcpkg](https://github.com/microsoft/vcpkg) for OpenSSL, expat and pthreads:

```cmd
vcpkg install expat:x64-windows openssl:x64-windows pthreads:x64-windows
```

Adjust the vcpkg paths in *build-windows.bat* and run it, or configure by hand:

```cmd
cmake -S . -B build -G "Visual Studio 17 2022" -A x64 -DCMAKE_TOOLCHAIN_FILE=<vcpkg>/scripts/buildsystems/vcpkg.cmake
cmake --build build --config Release
```

InpOut is not needed to build the driver: it is loaded when the port is opened.

## Tests

The build makes *test-parallel*, which loads the driver through the Level II driver API with a simulated port and checks what TurnOn/TurnOff events do. Run it with

```bash
ctest --test-dir build --output-on-failure
```

(add `-C Release` on Windows). The CI runs it on every push, on Linux and Windows.

## CMake presets

*CMakePresets.json* has the presets `linux-debug`, `linux-release`, `windows-debug` and `windows-release`:

```bash
cmake --preset linux-release
cmake --build build/linux-release
```

[filename](./bottom-copyright.md ':include')
