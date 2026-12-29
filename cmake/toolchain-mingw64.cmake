# cmake/toolchain-mingw64.cmake
# MinGW-w64 cross-compilation toolchain for x86_64 Windows
# Usage: cmake -B build_win64 -DCMAKE_TOOLCHAIN_FILE=cmake/toolchain-mingw64.cmake

set(CMAKE_SYSTEM_NAME Windows)
set(CMAKE_SYSTEM_PROCESSOR x86_64)

# MinGW-w64 cross-compiler paths (Arch Linux pacman package)
set(CMAKE_C_COMPILER x86_64-w64-mingw32-gcc)
set(CMAKE_CXX_COMPILER x86_64-w64-mingw32-g++)

# Sysroot for MinGW-w64 on Arch Linux
set(CMAKE_SYSROOT /usr/x86_64-w64-mingw32)

# Search paths for libraries and includes in the sysroot
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_PACKAGE ONLY)

# Static runtime linking for fully standalone Windows binaries.
# -static-libgcc and -static-libstdc++ are compiler flags; libwinpthread is
# linked directly via its .a file since this MinGW version lacks
# -static-libwinpthread support.
set(CMAKE_C_FLAGS_INIT "-static-libgcc")
set(CMAKE_CXX_FLAGS_INIT "-static-libgcc -static-libstdc++")
set(CMAKE_EXE_LINKER_FLAGS_INIT "-Wl,-Bstatic -lwinpthread -Wl,-Bdynamic")
set(CMAKE_SHARED_LINKER_FLAGS_INIT "-Wl,-Bstatic -lwinpthread -Wl,-Bdynamic")
