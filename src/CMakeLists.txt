# VirtualAlloc2 and MapViewOfFile3 require Windows 10 version 1803.
add_compile_definitions(_WIN32_WINNT=0x0A00 NTDDI_VERSION=NTDDI_WIN10_RS4)

add_library(arm_interpreter STATIC
    cpu/interpreter/core.cpp
    cpu/interpreter/arm.cpp
    cpu/interpreter/thumb.cpp
    cpu/interpreter/vfp.cpp)
target_include_directories(arm_interpreter PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(arm_interpreter PRIVATE key3ds_abi)
add_executable(key3ds
    app/main.cpp
    app/icon.rc
    audio/dsp_hle.cpp
    common/log.cpp
    cpu/dispatch.cpp
    cpu/game_code.cpp
    frontend/osd.cpp
    frontend/sdl.cpp
    frontend/settings.cpp
    game/be4e.cpp
    hle/apt.cpp
    hle/cecd.cpp
    hle/cfg.cpp
    hle/dsp.cpp
    hle/err.cpp
    hle/frd.cpp
    hle/fs.cpp
    hle/save_store.cpp
    hle/gsp.cpp
    hle/hid.cpp
    hle/offline.cpp
    hle/ptm.cpp
    hle/service.cpp
    hle/shared_font.cpp
    hle/soc.cpp
    hle/srv.cpp
    hle/stubs.cpp
    hle/uds.cpp
    hle/y2r.cpp
    kernel/kernel.cpp
    kernel/svc.cpp
    loader/dump.cpp
    loader/level5.cpp
    loader/loader.cpp
    loader/mods.cpp
    memory/memory.cpp
    net/air.cpp
    net/offline.cpp
    net/relay.cpp
    platform/platform.cpp
    platform/windows/font.cpp
    platform/windows/sha256.cpp
    video/gpu/gpu.cpp
    video/lighting.cpp
    video/pica.cpp
    video/raster.cpp
    video/shader.cpp
    video/texture.cpp
    video/transfer.cpp
    video/upscale.cpp
    video/widescreen.cpp
)
set_source_files_properties(app/icon.rc PROPERTIES OBJECT_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/app/KEY-3DS.ico")
target_include_directories(key3ds PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(key3ds PRIVATE imgui_sdl arm_ops key3ds_abi arm_interpreter SDL3::SDL3-shared
    nlohmann_json::nlohmann_json ws2_32 bcrypt gdi32 onecore)
target_compile_definitions(key3ds PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN _CRT_SECURE_NO_WARNINGS)
target_compile_options(key3ds PRIVATE "$<$<COMPILE_LANGUAGE:CXX>:-g;-gcodeview>")
target_link_options(key3ds PRIVATE -municode -Wl,--stack,16777216 -Wl,--pdb=KEY-3DS.pdb)
set_target_properties(key3ds PROPERTIES OUTPUT_NAME "KEY-3DS" RUNTIME_OUTPUT_DIRECTORY "${KEY3DS_BIN_DIR}")
add_custom_command(TARGET key3ds POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different "$<TARGET_FILE:SDL3::SDL3-shared>" "$<TARGET_FILE_DIR:key3ds>"
    VERBATIM)

add_executable(fallback_test EXCLUDE_FROM_ALL
    ../tests/cpu/fallback.cpp cpu/dispatch.cpp common/log.cpp)
target_include_directories(fallback_test PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(fallback_test PRIVATE key3ds_abi arm_interpreter arm_ops)
target_compile_definitions(fallback_test PRIVATE _CRT_SECURE_NO_WARNINGS)
add_custom_target(check_fallback
    COMMAND "${CMAKE_COMMAND}" "-DTEST_EXE=$<TARGET_FILE:fallback_test>"
            -P "${PROJECT_SOURCE_DIR}/tests/cpu/check.cmake"
    DEPENDS fallback_test VERBATIM)

add_executable(texture_test EXCLUDE_FROM_ALL ../tests/video/texture.cpp video/texture.cpp)
target_include_directories(texture_test PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
target_compile_definitions(texture_test PRIVATE _CRT_SECURE_NO_WARNINGS)
add_custom_target(check_texture COMMAND texture_test DEPENDS texture_test VERBATIM)

add_executable(dsp_frames_test EXCLUDE_FROM_ALL
    ../tests/audio/dsp_frames.cpp audio/dsp_hle.cpp common/log.cpp)
target_include_directories(dsp_frames_test PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(dsp_frames_test PRIVATE key3ds_abi)
target_compile_definitions(dsp_frames_test PRIVATE _CRT_SECURE_NO_WARNINGS)
add_custom_target(check_dsp_frames COMMAND dsp_frames_test DEPENDS dsp_frames_test VERBATIM)

add_executable(file_io_test EXCLUDE_FROM_ALL ../tests/hle/file_io.cpp)
target_include_directories(file_io_test PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(file_io_test PRIVATE key3ds_abi)
add_custom_target(check_file_io COMMAND file_io_test DEPENDS file_io_test VERBATIM)

add_executable(save_store_test EXCLUDE_FROM_ALL
    ../tests/hle/save_store.cpp hle/save_store.cpp platform/windows/sha256.cpp common/log.cpp)
target_include_directories(save_store_test PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(save_store_test PRIVATE key3ds_abi bcrypt)
target_compile_definitions(save_store_test PRIVATE _CRT_SECURE_NO_WARNINGS)
add_custom_target(check_save_store
    COMMAND save_store_test "${PROJECT_SOURCE_DIR}/build/run"
    DEPENDS save_store_test VERBATIM)

add_executable(osd_test EXCLUDE_FROM_ALL ../tests/video/osd.cpp frontend/osd.cpp frontend/settings.cpp)
target_include_directories(osd_test PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(osd_test PRIVATE imgui_sdl SDL3::SDL3-shared nlohmann_json::nlohmann_json)
add_custom_target(check_osd
    COMMAND ${CMAKE_COMMAND} -E copy_if_different "$<TARGET_FILE:SDL3::SDL3-shared>" "$<TARGET_FILE_DIR:osd_test>"
    COMMAND osd_test "${PROJECT_SOURCE_DIR}/build/run"
    DEPENDS osd_test VERBATIM)
