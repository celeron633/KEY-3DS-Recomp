if(WIN32)
    find_package(SDL3 3.4 CONFIG REQUIRED COMPONENTS SDL3-shared
        PATHS "${KEY_TOOLS}/sdl3/cmake" NO_DEFAULT_PATH)
    configure_file("${KEY_TOOLS}/sdl3/LICENSE.txt" "${KEY3DS_BIN_DIR}/SDL3-LICENSE.txt" COPYONLY)
else()
    find_package(SDL3 3.4 CONFIG REQUIRED COMPONENTS SDL3-shared)
endif()
