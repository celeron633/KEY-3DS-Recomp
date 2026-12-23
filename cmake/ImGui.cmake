include(FetchContent)
FetchContent_Declare(imgui
    URL https://codeload.github.com/ocornut/imgui/tar.gz/refs/tags/v1.92.5
    URL_HASH SHA256=0eb50fe9aeba1a51f96b5843c7f630a32ed2e9362d693c61b87e4fa870cf826d
    DOWNLOAD_DIR "${PROJECT_SOURCE_DIR}/build/deps"
    DOWNLOAD_NAME imgui-1.92.5.tar.gz)
FetchContent_MakeAvailable(imgui)

add_library(imgui_sdl STATIC
    ${imgui_SOURCE_DIR}/imgui.cpp
    ${imgui_SOURCE_DIR}/imgui_draw.cpp
    ${imgui_SOURCE_DIR}/imgui_tables.cpp
    ${imgui_SOURCE_DIR}/imgui_widgets.cpp
    ${imgui_SOURCE_DIR}/backends/imgui_impl_sdl3.cpp
    ${imgui_SOURCE_DIR}/backends/imgui_impl_sdlrenderer3.cpp)
target_include_directories(imgui_sdl PUBLIC "${imgui_SOURCE_DIR}")
target_link_libraries(imgui_sdl PRIVATE SDL3::SDL3-shared)
configure_file("${imgui_SOURCE_DIR}/LICENSE.txt" "${KEY3DS_BIN_DIR}/IMGUI-LICENSE.txt" COPYONLY)
