set(CMAKE_SYSTEM_NAME Windows)
set(CMAKE_SYSTEM_VERSION 10.0)
set(CMAKE_SYSTEM_PROCESSOR AMD64)

# Cross-compiles the Windows VST3 from Linux with clang-cl and an xwin copy of the MSVC CRT and Windows SDK.
# XWIN_TOOLCHAIN_ROOT must contain:
#   msvc-cross/bin/   clang-cl, lld-link, llvm-lib, llvm-rc, llvm-mt
#   xwin-root/        crt/ and sdk/ as written by `xwin splat`
# Set it with -DXWIN_TOOLCHAIN_ROOT=<dir> or the XWIN_TOOLCHAIN_ROOT environment variable.

if(NOT XWIN_TOOLCHAIN_ROOT)
    if(DEFINED ENV{XWIN_TOOLCHAIN_ROOT})
        set(XWIN_TOOLCHAIN_ROOT "$ENV{XWIN_TOOLCHAIN_ROOT}")
    else()
        set(XWIN_TOOLCHAIN_ROOT "$ENV{HOME}/xwin-toolchain")
    endif()
endif()
if(NOT EXISTS "${XWIN_TOOLCHAIN_ROOT}/msvc-cross/bin/clang-cl")
    message(FATAL_ERROR "No clang-cl under '${XWIN_TOOLCHAIN_ROOT}/msvc-cross/bin'. Set XWIN_TOOLCHAIN_ROOT.")
endif()
list(APPEND CMAKE_TRY_COMPILE_PLATFORM_VARIABLES XWIN_TOOLCHAIN_ROOT)

set(XWIN_WRAPPER_ROOT "${XWIN_TOOLCHAIN_ROOT}/msvc-cross/bin")
set(XWIN_ROOT "${XWIN_TOOLCHAIN_ROOT}/xwin-root")

set(CMAKE_C_COMPILER "${XWIN_WRAPPER_ROOT}/clang-cl")
set(CMAKE_CXX_COMPILER "${XWIN_WRAPPER_ROOT}/clang-cl")
set(CMAKE_LINKER "${XWIN_WRAPPER_ROOT}/lld-link")
set(CMAKE_AR "${XWIN_WRAPPER_ROOT}/llvm-lib")
set(CMAKE_RC_COMPILER "${XWIN_WRAPPER_ROOT}/llvm-rc")
set(CMAKE_MT "${XWIN_WRAPPER_ROOT}/llvm-mt")

set(CMAKE_C_COMPILER_TARGET x86_64-pc-windows-msvc)
set(CMAKE_CXX_COMPILER_TARGET x86_64-pc-windows-msvc)
set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

set(XWIN_MSVC_INCLUDES
    "/imsvc${XWIN_ROOT}/crt/include"
    "/imsvc${XWIN_ROOT}/sdk/include/ucrt"
    "/imsvc${XWIN_ROOT}/sdk/include/shared"
    "/imsvc${XWIN_ROOT}/sdk/include/um"
    "/imsvc${XWIN_ROOT}/sdk/include/winrt"
    "/imsvc${XWIN_ROOT}/sdk/include/cppwinrt")
string(JOIN " " XWIN_MSVC_INCLUDE_FLAGS ${XWIN_MSVC_INCLUDES})
set(XWIN_MSVC_DEFINES
    "/D_CRT_SECURE_NO_WARNINGS"
    "/D_ALLOW_COMPILER_AND_STL_VERSION_MISMATCH"
    "/D_USE_MATH_DEFINES")
string(JOIN " " XWIN_MSVC_DEFINE_FLAGS ${XWIN_MSVC_DEFINES})
set(CMAKE_C_FLAGS_INIT "${XWIN_MSVC_INCLUDE_FLAGS} ${XWIN_MSVC_DEFINE_FLAGS}")
set(CMAKE_CXX_FLAGS_INIT "${XWIN_MSVC_INCLUDE_FLAGS} ${XWIN_MSVC_DEFINE_FLAGS}")
set(CMAKE_RC_FLAGS_INIT
    "-I${XWIN_ROOT}/crt/include -I${XWIN_ROOT}/sdk/include/ucrt -I${XWIN_ROOT}/sdk/include/shared -I${XWIN_ROOT}/sdk/include/um -I${XWIN_ROOT}/sdk/include/winrt")

set(XWIN_MSVC_LIBPATHS
    "/libpath:${XWIN_ROOT}/crt/lib/x86_64"
    "/libpath:${XWIN_ROOT}/sdk/lib/ucrt/x86_64"
    "/libpath:${XWIN_ROOT}/sdk/lib/um/x86_64")
string(JOIN " " XWIN_MSVC_LINK_FLAGS ${XWIN_MSVC_LIBPATHS})
set(CMAKE_EXE_LINKER_FLAGS_INIT "${XWIN_MSVC_LINK_FLAGS}")
set(CMAKE_SHARED_LINKER_FLAGS_INIT "${XWIN_MSVC_LINK_FLAGS}")
set(CMAKE_MODULE_LINKER_FLAGS_INIT "${XWIN_MSVC_LINK_FLAGS}")

set(CMAKE_FIND_ROOT_PATH "${XWIN_ROOT}")
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_PACKAGE ONLY)
