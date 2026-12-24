set(imgui_SOURCE_DIR "${KEY_TOOLS}/imgui")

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
