#pragma once

#include <cstdio>
#include <cstdint>
#include <filesystem>
#include <memory>

namespace hle {

// One working copy for all handles to this title's SAVE_DATA archive. The game
// can close files before ControlArchive commits them, or keep the archive open.
class SaveStore {
public:
    explicit SaveStore(std::filesystem::path game);
    bool formatted() const;
    void format();
    std::filesystem::path open();
    std::filesystem::path secure_value(uint32_t slot);
    void commit();
    void discard();

private:
    std::filesystem::path root, journal, work;
    std::unique_ptr<std::FILE, decltype(&std::fclose)> lock{nullptr, &std::fclose};
    bool working = false;
    void recover();
    void install();
};

} // namespace hle
