include(FetchContent)
FetchContent_Declare(nlohmann_json
    URL https://codeload.github.com/nlohmann/json/tar.gz/refs/tags/v3.12.0
    URL_HASH SHA256=4b92eb0c06d10683f7447ce9406cb97cd4b453be18d7279320f7b2f025c10187
    DOWNLOAD_DIR "${PROJECT_SOURCE_DIR}/build/deps"
    DOWNLOAD_NAME json-3.12.0.tar.gz)
FetchContent_MakeAvailable(nlohmann_json)
configure_file("${nlohmann_json_SOURCE_DIR}/LICENSE.MIT" "${KEY3DS_BIN_DIR}/JSON-LICENSE.txt" COPYONLY)
