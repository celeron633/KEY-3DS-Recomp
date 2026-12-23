#pragma once
#include "recomp.h"
#include <string>

namespace game_code {
// Load once after reserving guest memory. The function table lives in the DLL.
bool load_module(const std::string &binary, std::string *why);
const RecompEntry *functions();
size_t function_count();
} // namespace game_code
