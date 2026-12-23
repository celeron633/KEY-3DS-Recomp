# Ninja compares /showIncludes output byte-for-byte. CMake's automatic
# code-page conversion can corrupt the prefix on a localized Windows host.
if(CMAKE_GENERATOR STREQUAL "Ninja" AND CMAKE_CXX_COMPILER_ID STREQUAL "MSVC")
    set(probe "${CMAKE_BINARY_DIR}/CMakeFiles/key-includes")
    file(MAKE_DIRECTORY "${probe}")
    file(WRITE "${probe}/probe.h" "\n")
    file(WRITE "${probe}/probe.c" "#include \"probe.h\"\n")
    execute_process(COMMAND "${CMAKE_C_COMPILER}" /nologo /showIncludes /Zs probe.c
        WORKING_DIRECTORY "${probe}" ENCODING NONE OUTPUT_VARIABLE lines
        COMMAND_ERROR_IS_FATAL ANY)
    if(lines MATCHES "(^|\n)([^\n]+: +)[a-zA-Z]:[^\n]+probe\\.h")
        set(CMAKE_CL_SHOWINCLUDES_PREFIX "${CMAKE_MATCH_2}")
    endif()
endif()
