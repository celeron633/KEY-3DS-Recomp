#include "save_store.h"

#include "common/log.h"
#include "platform/sha256.h"

#include <algorithm>
#include <fstream>
#include <vector>
#ifdef _WIN32
#include <share.h>
#else
#include <sys/file.h>
#endif

namespace hle {
namespace {
namespace fs = std::filesystem;

void require(bool ok, const fs::path &path) {
    if (!ok) throw fs::filesystem_error("save data", path, std::make_error_code(std::errc::io_error));
}

void check_contents(bool ok, const fs::path &path) {
    if (!ok) throw fs::filesystem_error("invalid save", path, std::make_error_code(std::errc::illegal_byte_sequence));
}

std::vector<fs::path> slots(const fs::path &dir) {
    std::vector<fs::path> result;
    for (const auto &entry : fs::directory_iterator(dir)) {
        auto name = entry.path().filename();
        if (name.u8string().starts_with(u8"save_secure_value_") && name.extension() == ".bin")
            result.push_back(name);
    }
    std::sort(result.begin(), result.end());
    return result;
}

// BE4E writes a fixed 200 KiB file. Include the slot names as well as their
// values so that losing a slot cannot silently produce a different save pair.
platform::Sha256 digest(const fs::path &dir) {
    std::vector<uint8_t> bytes;
    auto append = [&](const fs::path &file, size_t size) {
        check_contents(fs::file_size(file) == size, file);
        size_t offset = bytes.size();
        bytes.resize(offset + size);
        std::ifstream in(file, std::ios::binary);
        require(bool(in.read(reinterpret_cast<char *>(bytes.data() + offset), size)), file);
    };
    append(dir / "save/savedata.dat", 0x32000);
    for (const auto &name : slots(dir)) {
        auto text = name.u8string();
        bytes.insert(bytes.end(), text.begin(), text.end());
        bytes.push_back(0);
        append(dir / name, sizeof(uint64_t));
    }
    return platform::sha256(bytes);
}

platform::Sha256 verify(const fs::path &dir, bool legacy = false) {
    auto hash = digest(dir);
    auto path = dir / "save.sha256";
    if (legacy && !fs::exists(path)) return hash;
    platform::Sha256 stored{};
    check_contents(fs::file_size(path) == stored.size(), path);
    std::ifstream in(path, std::ios::binary);
    require(bool(in.read(reinterpret_cast<char *>(stored.data()), stored.size())), path);
    check_contents(stored == hash, path);
    return hash;
}

bool intact(const fs::path &dir, bool legacy = false) {
    try {
        verify(dir, legacy);
        return true;
    } catch (const fs::filesystem_error &e) {
        // Permission, sharing and other I/O failures do not imply corruption.
        if (e.code() == std::errc::no_such_file_or_directory || e.code() == std::errc::illegal_byte_sequence)
            return false;
        throw;
    }
}

// Only copy game-owned files. The journal itself is a sibling of save/.
void snapshot(const fs::path &from, const fs::path &to, const platform::Sha256 &hash) {
    fs::remove_all(to);
    fs::create_directory(to);
    fs::copy(from / "save", to / "save", fs::copy_options::recursive);
    for (const auto &name : slots(from)) fs::copy_file(from / name, to / name);
    std::ofstream out(to / "save.sha256", std::ios::binary);
    out.write(reinterpret_cast<const char *>(hash.data()), hash.size());
    out.close();
    require(bool(out), to);
    verify(to);
}

} // namespace

SaveStore::SaveStore(fs::path game)
    : root(std::move(game)), journal(root / "save.txn"), work(journal / "work") {
    fs::create_directories(journal);
    // An absolute state directory can be shared by several launches. Never
    // treat another running game's workspace as an interrupted transaction.
#ifdef _WIN32
    lock.reset(_wfsopen((journal / "lock").c_str(), L"a+b", _SH_DENYRW));
#else
    lock.reset(std::fopen((journal / "lock").c_str(), "a+be"));
    if (lock && flock(fileno(lock.get()), LOCK_EX | LOCK_NB) != 0) lock.reset();
#endif
    require(bool(lock), journal);
    recover();
}

void SaveStore::recover() {
    fs::path preserved;
    auto quarantine = [&]() {
        if (preserved.empty()) {
            unsigned index = 0;
            do {
                preserved = journal / ("recovery-" + std::to_string(++index));
            } while (!fs::create_directory(preserved));
            LOG("fs: preserving interrupted save in save.txn/recovery-%u", index);
        }
        return preserved;
    };

    // Work and next have not crossed the commit point. Never promote them,
    // even if they happen to be the right size after a partial write.
    auto pending = journal / "pending";
    auto backup = journal / "backup";
    for (auto &name : {"work", "next", "previous"}) {
        auto path = journal / name;
        if (fs::exists(path)) fs::rename(path, quarantine() / name);
    }
    if (fs::exists(pending)) {
        if (intact(pending)) {
            install();
            LOG("fs: completed interrupted save commit");
            return;
        }
        fs::rename(pending, quarantine() / "pending");
    }
    const bool live = fs::exists(root / "save/savedata.dat");
    if (live && intact(root, true)) return;
    if (!live && !fs::exists(root / "save.sha256") && !fs::exists(backup)) return;

    // If neither copy is usable, leave both in place and fail closed. Never
    // translate corruption to ERR_NOT_FORMATTED: the game would format it.
    auto hash = verify(backup);
    auto damaged = quarantine() / "damaged";
    fs::create_directory(damaged);
    if (fs::exists(root / "save")) fs::copy(root / "save", damaged / "save", fs::copy_options::recursive);
    if (fs::exists(root / "save.sha256")) fs::copy_file(root / "save.sha256", damaged / "save.sha256");
    for (const auto &name : slots(root)) fs::copy_file(root / name, damaged / name);
    snapshot(backup, journal / "next", hash);
    fs::rename(journal / "next", pending);
    install();
    LOG("fs: recovered save and secure values from save.txn/backup");
}

bool SaveStore::formatted() const {
    return working || fs::is_regular_file(root / "save/savedata.dat");
}

void SaveStore::format() {
    discard();
    fs::create_directories(work / "save");
    working = true;
}

fs::path SaveStore::open() {
    if (!working) {
        if (fs::exists(journal / "pending")) install();
        snapshot(root, work, verify(root, true));
        working = true;
    }
    return work / "save";
}

fs::path SaveStore::secure_value(uint32_t slot) {
    return (working ? work : root) / ("save_secure_value_" + std::to_string(slot) + ".bin");
}

void SaveStore::discard() {
    working = false;
    fs::remove_all(work);
}

void SaveStore::commit() {
    if (!working) return;
    if (fs::exists(journal / "pending")) install();
    auto next = journal / "next";
    auto backup = journal / "backup";
    auto updated = digest(work);
    if (fs::exists(root / "save/savedata.dat")) {
        auto current = verify(root, true);
        if (updated == current) return;
        // Keep the live generation untouched until its backup is complete.
        snapshot(root, journal / "previous", current);
        snapshot(work, next, updated);
        fs::remove_all(backup);
        fs::rename(journal / "previous", backup);
    } else snapshot(work, next, updated);
    // A directory rename publishes a complete transaction. Before this point
    // a restart uses the old save. Afterwards it can finish installation.
    fs::rename(next, journal / "pending");
    install();
}

void SaveStore::install() {
    auto pending = journal / "pending";
    auto swap = journal / "swap";
    snapshot(pending, swap, verify(pending));
    // The immutable pending copy survives interruption at any rename below.
    if (fs::exists(root / "save")) fs::rename(root / "save", swap / "old");
    fs::rename(swap / "save", root / "save");
    for (const auto &name : slots(root))
        if (!fs::exists(swap / name)) fs::remove(root / name);
    for (const auto &name : slots(swap)) fs::rename(swap / name, root / name);
    fs::rename(swap / "save.sha256", root / "save.sha256");
    verify(root);
    fs::rename(pending, swap / "done");
    std::error_code ignored;
    fs::remove_all(swap, ignored);
}

} // namespace hle
