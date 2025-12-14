cmake_minimum_required(VERSION 3.0.0)

# ===================== OpenWrt Cross-Compile Toolchain Config (must be before project()) =====================
# Toolchain paths (read from environment variable STAGING_DIR set in .bashrc)
set(OPENWRT_STAGING_DIR "$ENV{STAGING_DIR}")
set(TOOLCHAIN_DIR "${OPENWRT_STAGING_DIR}/toolchain-arm_cortex-a7+neon-vfpv4_gcc-11.2.0_musl_eabi")
set(TARGET_DIR "${OPENWRT_STAGING_DIR}/target-arm_cortex-a7+neon-vfpv4_musl_eabi")

# Cross-compile toolchain (must be set before project())
set(CMAKE_SYSTEM_NAME Linux)
set(CMAKE_SYSTEM_PROCESSOR arm)
set(TOOLCHAIN_PREFIX arm-openwrt-linux-)
set(CMAKE_C_COMPILER "${TOOLCHAIN_DIR}/bin/${TOOLCHAIN_PREFIX}gcc")
set(CMAKE_CXX_COMPILER "${TOOLCHAIN_DIR}/bin/${TOOLCHAIN_PREFIX}g++")

# Now call project()
project(tftest VERSION 0.1.0)

# ===================== Core Compile Config (with static linking key flags) =====================
# C++14 + threads + ARM Cortex-A7 optimization (soft-float ABI, matching toolchain config)
set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -std=c++14 -pthread -march=armv7-a -mtune=cortex-a7 -mfloat-abi=soft")
# Disable irrelevant warnings
set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -Wno-error=unused-parameter -Wno-unused-variable -Wno-deprecated-declarations")

# Static linking core flags:
# -static: prefer static linking for all libraries (standard/system libs)
# -static-libgcc/-static-libstdc++: force static linking of GCC/C++ standard libraries
# -funwind-tables: generate unwind tables (required for ARM exception handling)
set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -static -static-libgcc -static-libstdc++ -funwind-tables -fexceptions")
# Linker flags (enforce static linking)
set(CMAKE_EXE_LINKER_FLAGS "${CMAKE_EXE_LINKER_FLAGS} -static")

# Force static library usage (disable dynamic library lookup)
set(CMAKE_FIND_LIBRARY_SUFFIXES .a)
set(BUILD_SHARED_LIBS OFF)
set(CMAKE_EXE_LINK_DYNAMIC_C_FLAGS "")    # Clear dynamic C link flags
set(CMAKE_EXE_LINK_DYNAMIC_CXX_FLAGS "")  # Clear dynamic C++ link flags

# ===================== Dependency Library Paths (key: specify version 2.0.0) =====================
# 1. FlatBuffers 2.0.0 headers (local source, avoid system version conflicts)
include_directories(
    "${CMAKE_SOURCE_DIR}/src/thirdparty/flatbuffers/include"
)

# 2. TFLite headers
include_directories(
    "${CMAKE_SOURCE_DIR}/src/thirdparty/tensorflow/"
    "${CMAKE_SOURCE_DIR}/src/thirdparty/tensorflow/tensorflow/lite"
    "${CMAKE_SOURCE_DIR}/src/thirdparty/tensorflow/tensorflow/lite/core/api"
)

# 3. Precompiled library paths (ensure all are static .a files)
set(TFLITE_LIB_PATH "${CMAKE_SOURCE_DIR}/libtensorflow-lite.a")
set(FLATBUFFERS_LIB "${CMAKE_SOURCE_DIR}/src/thirdparty/flatbuffers/build_arm/libflatbuffers.a")

# 4. GCC runtime library paths (for exception handling and unwinding)
set(GCC_LIB_DIR "${TOOLCHAIN_DIR}/lib/gcc/arm-openwrt-linux-muslgnueabi/11.2.0")
set(LIBGCC "${GCC_LIB_DIR}/libgcc.a")
set(LIBGCC_EH "${GCC_LIB_DIR}/libgcc_eh.a")

# Verify library files exist
if(NOT EXISTS ${TFLITE_LIB_PATH})
    message(FATAL_ERROR "TFLite static library not found: ${TFLITE_LIB_PATH}")
endif()
if(NOT EXISTS ${FLATBUFFERS_LIB})
    message(FATAL_ERROR "FlatBuffers static library not found: ${FLATBUFFERS_LIB}")
endif()
if(NOT EXISTS ${LIBGCC_EH})
    message(FATAL_ERROR "libgcc_eh.a not found: ${LIBGCC_EH}")
endif()

# ===================== Build Executable =====================
add_executable(tftest main.cpp)

# Link all dependencies (static linking mode)
target_link_libraries(tftest
    # Link application libraries first
    ${TFLITE_LIB_PATH}
    ${FLATBUFFERS_LIB}
    # System libraries (static linking)
    pthread
    dl
    m
    # GCC exception handling runtime libraries (must be last, resolves __aeabi_unwind etc.)
    ${LIBGCC_EH}
    ${LIBGCC}
)

# Debug info: confirm versions and paths
message(STATUS "OpenWrt Staging Dir: ${OPENWRT_STAGING_DIR}")
message(STATUS "Toolchain Dir: ${TOOLCHAIN_DIR}")
message(STATUS "FlatBuffers Include: ${CMAKE_SOURCE_DIR}/src/thirdparty/flatbuffers/include")
message(STATUS "FlatBuffers Lib: ${FLATBUFFERS_LIB}")
message(STATUS "TFLite Lib: ${TFLITE_LIB_PATH}")
message(STATUS "C Compiler: ${CMAKE_C_COMPILER}")
message(STATUS "C++ Compiler: ${CMAKE_CXX_COMPILER}")
message(STATUS "Linker Flags: ${CMAKE_EXE_LINKER_FLAGS}")
message(STATUS "Use Static Libs Only: ${CMAKE_FIND_LIBRARY_SUFFIXES}")

# Optional: output executable info (verify static linking)
add_custom_command(TARGET tftest POST_BUILD
    COMMAND file $<TARGET_FILE:tftest>
    COMMENT "Verify executable type (should show 'statically linked')"
)
