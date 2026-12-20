# Cross-compiles for Windows x64 (MSVC ABI) from Linux with clang-cl, lld-link
# and the CRT/SDK splatted by xwin (see docker/windows.Dockerfile)

set(CMAKE_SYSTEM_NAME Windows)
set(CMAKE_SYSTEM_VERSION 10.0)
set(CMAKE_SYSTEM_PROCESSOR AMD64)

set(XWIN_DIR "/xwin" CACHE PATH "Splatted MSVC CRT and Windows SDK")

set(CMAKE_C_COMPILER clang-cl)
set(CMAKE_CXX_COMPILER clang-cl)
set(CMAKE_C_COMPILER_TARGET x86_64-pc-windows-msvc)
set(CMAKE_CXX_COMPILER_TARGET x86_64-pc-windows-msvc)
set(CMAKE_LINKER lld-link)
set(CMAKE_AR llvm-lib)
set(CMAKE_RC_COMPILER llvm-rc)
set(CMAKE_MT llvm-mt)

set(_xwin_include_dirs
    ${XWIN_DIR}/crt/include
    ${XWIN_DIR}/sdk/include/ucrt
    ${XWIN_DIR}/sdk/include/um
    ${XWIN_DIR}/sdk/include/shared
    ${XWIN_DIR}/sdk/include/winrt
)
set(_xwin_lib_dirs
    ${XWIN_DIR}/crt/lib/x86_64
    ${XWIN_DIR}/sdk/lib/um/x86_64
    ${XWIN_DIR}/sdk/lib/ucrt/x86_64
)

# /imsvc marks them as system headers, like the real MSVC include paths
set(_xwin_cflags "")
set(_xwin_rcflags "")
foreach(_dir IN LISTS _xwin_include_dirs)
    string(APPEND _xwin_cflags " /imsvc ${_dir}")
    string(APPEND _xwin_rcflags " /I ${_dir}")
endforeach()

set(_xwin_ldflags "")
foreach(_dir IN LISTS _xwin_lib_dirs)
    string(APPEND _xwin_ldflags " /libpath:${_dir}")
endforeach()

set(CMAKE_C_FLAGS_INIT "${_xwin_cflags}")
set(CMAKE_CXX_FLAGS_INIT "${_xwin_cflags}")
set(CMAKE_RC_FLAGS_INIT "${_xwin_rcflags}")
set(CMAKE_EXE_LINKER_FLAGS_INIT "${_xwin_ldflags}")
set(CMAKE_SHARED_LINKER_FLAGS_INIT "${_xwin_ldflags}")
set(CMAKE_MODULE_LINKER_FLAGS_INIT "${_xwin_ldflags}")

# Never pick up Linux headers or libraries from the build container
set(CMAKE_FIND_ROOT_PATH ${XWIN_DIR})
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
# BOTH so FetchContent's OVERRIDE_FIND_PACKAGE redirects (freetype) are still found
set(CMAKE_FIND_ROOT_PATH_MODE_PACKAGE BOTH)
