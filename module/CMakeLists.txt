# Keep the generated translation units outside the source tree. Only this
# target consumes them. RecompHost callbacks are provided by the executable.
foreach(required IN ITEMS lookup.c funcs.h)
    if(NOT EXISTS "${KEY3DS_GENERATED_DIR}/${required}")
        message(FATAL_ERROR "Missing ${required} in KEY3DS_GENERATED_DIR. Run python scripts/build.py generate --rom <path> first.")
    endif()
endforeach()
file(GLOB chunks CONFIGURE_DEPENDS "${KEY3DS_GENERATED_DIR}/recomp_*.c")
if(NOT chunks)
    message(FATAL_ERROR "No recompiled BE4E functions in ${KEY3DS_GENERATED_DIR}")
endif()
add_library(be4e MODULE module.c "${KEY3DS_GENERATED_DIR}/lookup.c" ${chunks})
target_include_directories(be4e PRIVATE "${KEY3DS_GENERATED_DIR}")
target_link_libraries(be4e PRIVATE key3ds_abi arm_ops)
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    target_link_libraries(be4e PRIVATE m)
    target_link_options(be4e PRIVATE -Wl,-z,defs)
endif()
target_compile_options(be4e PRIVATE -w)
set_target_properties(be4e PROPERTIES
    PREFIX ""
    LIBRARY_OUTPUT_DIRECTORY "${KEY3DS_BIN_DIR}/modules"
    RUNTIME_OUTPUT_DIRECTORY "${KEY3DS_BIN_DIR}/modules")
# Keep generated sources tied to their ABI even when reusing a build
# directory populated with an older compiler dependency scanner.
set_property(SOURCE ${chunks} "${KEY3DS_GENERATED_DIR}/lookup.c" APPEND PROPERTY OBJECT_DEPENDS
    "${KEY3DS_GENERATED_DIR}/funcs.h;${PROJECT_SOURCE_DIR}/include/recomp.h")
set_property(SOURCE module.c APPEND PROPERTY OBJECT_DEPENDS
    "${PROJECT_SOURCE_DIR}/include/recomp.h;${PROJECT_SOURCE_DIR}/include/recomp_module.h")
