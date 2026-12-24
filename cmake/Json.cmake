set(nlohmann_json_SOURCE_DIR "${KEY_TOOLS}/json")
add_subdirectory("${nlohmann_json_SOURCE_DIR}" "${PROJECT_BINARY_DIR}/json" EXCLUDE_FROM_ALL)
configure_file("${nlohmann_json_SOURCE_DIR}/LICENSE.MIT" "${KEY3DS_BIN_DIR}/JSON-LICENSE.txt" COPYONLY)
