#pragma once
// Optional resource overlays. The base title runs without applying any.
#include <filesystem>
#include <string>
#include <vector>

class Dump;

namespace mods {

// the folder of a game's installed mods
std::filesystem::path game_folder(const std::string &game);

void apply(Dump &dump, const std::string &game, uint64_t program_id);

// the enabled mods' textures/ folders, in the order mods apply (set by apply), and the game's id
const std::vector<std::filesystem::path> &texture_folders();
const std::string &game();

} // namespace mods
