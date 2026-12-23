# SDL3 is supplied as a pinned VC SDK by scripts/sdk.py. A caller can
# alternatively point SDL3_DIR at an already installed SDL3 package.
find_package(SDL3 3.4 CONFIG REQUIRED COMPONENTS SDL3-shared
    HINTS "${PROJECT_SOURCE_DIR}/build/deps/SDL3-3.4.16/cmake")
