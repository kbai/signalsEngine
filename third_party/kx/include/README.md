This folder is a **local-only** place to put the KDB+ C client header `k.h`.

- This repository ignores `third_party/kx/include/k.h` via `.gitignore`.
- If you prefer a local/offline build, you can place `k.h` here and point CMake at a local `c.o`.

## Build requirements

The build requires:

- `k.h` (KDB+ C client header)
- `c.o` (KDB+ client object; required for linking on Linux)

## Local install (offline)

- Place `k.h` into `third_party/kx/include/k.h` (or any other include directory)
- Configure with:
  - `-DMUSE2_KDB_INCLUDE_DIR=/path/to/include` (optional if using this folder)
  - `-DMUSE2_KDB_C_OBJECT=/path/to/c.o`

## Download mode (default)

If `k.h` or `c.o` are missing and downloads are enabled, CMake will fetch them into the build directory (no git changes):

- `cmake -S . -B build`

Controls:

- `-DMUSE2_KDB_FETCH_HEADER=ON|OFF`
- `-DMUSE2_KDB_FETCH_C_OBJECT=ON|OFF` (Linux x86_64 only)

By default this uses:

- `https://raw.githubusercontent.com/KxSystems/kdb/master/c/c/k.h`

And for Linux x86_64 `c.o`:

- `https://raw.githubusercontent.com/KxSystems/kdb/844514c58ba7c3e1d37995e48bf595d8da4cae5b/l64/c.o`
