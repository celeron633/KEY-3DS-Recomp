cmake_minimum_required(VERSION 3.24)
project(KEY3DSRecomp LANGUAGES C CXX)

if(NOT WIN32 OR NOT MSVC OR NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
    message(FATAL_ERROR "The current host and module build requires Windows x64 and MSVC.")
endif()

include(cmake/MSVCIncludes.cmake)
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
target_compile_options(arm_ops PRIVATE /fp:precise)

if(KEY_BUILD_MODULE)
    add_subdirectory(module)
endif()
if(KEY_BUILD_HOST)
    include(cmake/SDL.cmake)
    include(cmake/ImGui.cmake)
    include(cmake/Json.cmake)
    add_subdirectory(src)
endif()


