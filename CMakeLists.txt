cmake_minimum_required(VERSION 3.24)
project(KEY3DSRecomp LANGUAGES C CXX)

if(NOT MINGW OR NOT CMAKE_CXX_COMPILER_ID STREQUAL "Clang" OR NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
    message(FATAL_ERROR "Use LLVM-MinGW for Windows x64 via scripts/build.py.")
endif()

# Keep libc++, libunwind and winpthreads out of the portable runtime dependencies.
add_link_options(-static)
add_compile_options("$<$<COMPILE_LANGUAGE:C,CXX>:-ffp-contract=off>")
set(KEY_TOOLS "${PROJECT_SOURCE_DIR}/build/tools")
set(CMAKE_C_STANDARD 17)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(KEY3DS_BIN_DIR "${PROJECT_SOURCE_DIR}/build/bin" CACHE PATH "Executable and game module directory")
set(KEY3DS_GENERATED_DIR "${PROJECT_SOURCE_DIR}/build/game/generated" CACHE PATH "Generated BE4E translation units")
option(KEY_BUILD_HOST "Build the SDL3 host" ON)
option(KEY_BUILD_MODULE "Compile the local, generated BE4E game module" OFF)

add_library(key3ds_abi INTERFACE)
target_include_directories(key3ds_abi INTERFACE "${PROJECT_SOURCE_DIR}/include")
add_library(arm_ops OBJECT src/cpu/arm_ops.c)
target_link_libraries(arm_ops PRIVATE key3ds_abi)

if(KEY_BUILD_MODULE)
    add_subdirectory(module)
endif()
if(KEY_BUILD_HOST)
    configure_file("${KEY_TOOLS}/llvm-mingw/LICENSE.TXT" "${KEY3DS_BIN_DIR}/LLVM-LICENSE.txt" COPYONLY)
    configure_file("${PROJECT_SOURCE_DIR}/LICENSE" "${KEY3DS_BIN_DIR}/LICENSE" COPYONLY)
    configure_file("${PROJECT_SOURCE_DIR}/licenses/third-party.txt" "${KEY3DS_BIN_DIR}/THIRD-PARTY.txt" COPYONLY)
    include(cmake/SDL.cmake)
    include(cmake/ImGui.cmake)
    include(cmake/Json.cmake)
    add_subdirectory(src)
endif()


