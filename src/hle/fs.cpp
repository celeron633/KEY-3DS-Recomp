// fs:USER: archives and files. RomFS reads come straight from the player's dump; save data
// lives in a folder in the user's data directory.
#include "service.h"
#include "file_io.h"
#include "save_store.h"

#include "loader/dump.h"
#include "common/log.h"
#include "memory/memory.h"
#include "platform/platform.h"

#include <algorithm>
#include <chrono>
#include <condition_variable>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace fs = std::filesystem;

namespace hle {
namespace {

// result codes (module FS)
constexpr uint32_t ERR_FILE_NOT_FOUND = 0xC8804470;
constexpr uint32_t ERR_PATH_NOT_FOUND = 0xC8804478;
constexpr uint32_t ERR_NOT_FORMATTED = 0xC8A04554;
constexpr uint32_t ERR_ALREADY_EXISTS = 0xC82044BE;
constexpr uint32_t ERR_DIR_ALREADY_EXISTS = 0xC82044B9;
constexpr uint32_t ERR_ARCHIVE_NOT_FOUND = 0xC8804465;
constexpr uint32_t ERR_UNSUPPORTED = 0xE0C04702;
constexpr uint32_t ERR_EXTDATA_NOT_FOUND = 0xC8A04478; // games create their extdata on this

enum ArchiveId : uint32_t {
    SELF_NCCH = 0x00000003,
    SAVE_DATA = 0x00000004,
    EXT_SAVE_DATA = 0x00000006,
    SHARED_EXT_SAVE_DATA = 0x00000007,
    SYSTEM_SAVE_DATA = 0x00000008,
    SDMC = 0x00000009,
    NCCH = 0x2345678A,
};

enum PathType : uint32_t { PATH_INVALID = 0, PATH_EMPTY = 1, PATH_BINARY = 2, PATH_ASCII = 3, PATH_UTF16 = 4 };

struct Path {
    uint32_t type;
    std::vector<uint8_t> data;

    std::string text() const {
        std::string s;
        if (type == PATH_ASCII) {
            for (uint8_t c : data) {
                if (!c) break;
                s.push_back(char(c));
            }
        } else if (type == PATH_UTF16) {
            for (size_t i = 0; i + 1 < data.size(); i += 2) {
                uint16_t c = uint16_t(data[i] | (data[i + 1] << 8));
                if (!c) break;
                // save paths are ASCII in practice; keep anything else visible but harmless
                s.push_back(c < 0x80 ? char(c) : '_');
            }
        }
        return s;
    }
};

Path read_path(uint32_t type, uint32_t size, uint32_t addr) {
    Path p{type, {}};
    p.data.assign(mem::ptr(addr), mem::ptr(addr) + size);
    return p;
}

// Maps a guest path under `root`, refusing anything that would escape it.
std::optional<fs::path> host_path(const fs::path &root, const Path &p) {
    fs::path out = root;
    std::string text = p.text();
    size_t start = 0;
    while (start <= text.size()) {
        size_t end = text.find('/', start);
        if (end == std::string::npos) end = text.size();
        std::string part = text.substr(start, end - start);
        if (part == ".." || part.find_first_of("\\:") != std::string::npos) return std::nullopt;
        if (!part.empty() && part != ".") out /= part;
        start = end + 1;
    }
    return out;
}

// ---- files ----

// Protected by the kernel lock. BE4E closes the file, commits and closes the
// archive in separate SVCs. A window close can arrive between any two of them.
bool saving = false;
std::condition_variable save_finished;

struct OpenHost {
    std::fstream stream;
    fs::path path;
    std::shared_ptr<file_io::ArchiveWrites> writes;
    bool writable = false;
    bool save = false;
    int open_links = 1;

    uint32_t flush() { return writable ? writes->flush(*stream.rdbuf()) : 0; }
};

struct File : Service {
    // RomFS-backed (read-only: the game's, or its update's) or a host file (shared across OpenLinkFile)
    bool romfs = false, update = false, closed = false;
    std::shared_ptr<OpenHost> shared;

    File() : Service("fs file") {}
    ~File() override { close_link(); }

    uint32_t close_link() {
        if (closed) return 0;
        closed = true;
        if (!shared || --shared->open_links > 0) return 0;
        shared->stream.clear(); // a previous short read may have set eofbit
        errno = 0;
        shared->stream.close();
        return shared->stream ? 0 : shared->writes->record(file_io::error());
    }

    void handle(Request &req) override {
        switch (req.id()) {
        case 0x0802: { // Read(offset, size) -> bytes read, into a mapped buffer
            uint64_t offset = uint64_t(req.arg(0)) | (uint64_t(req.arg(1)) << 32);
            uint32_t len = req.arg(2), dest = req.arg(4);
            uint64_t got = 0;
            if (romfs) {
                auto start = std::chrono::steady_clock::now();
                got = update ? dump().read_update_romfs(offset, mem::ptr(dest), len)
                             : dump().read_romfs(offset, mem::ptr(dest), len);
                // BE4E streams stereo ADPCM in 16 KiB reads. Also keep slow reads that may delay the next mix.
                double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
                if (len == 0x4000 || ms >= 2.0)
                    log_cfg::audio_event("romfs offset=%#llx size=%u got=%llu read_ms=%.3f",
                                         static_cast<unsigned long long>(offset), len,
                                         static_cast<unsigned long long>(got), ms);
            } else if (shared) {
                shared->stream.clear();
                shared->stream.seekg(std::streamoff(offset));
                shared->stream.read(reinterpret_cast<char *>(mem::ptr(dest)), len);
                got = uint64_t(shared->stream.gcount());
            }
            LOG_IPC("fs Read %s %#llx+%#x -> %#llx", romfs ? (update ? "update-romfs" : "romfs") : "file", (unsigned long long)offset, len,
                    (unsigned long long)got);
            uint32_t desc = req.arg(3);
            auto r = req.reply(2, 2);
            r.push(uint32_t(got));
            r.push(desc);
            r.push(dest);
            break;
        }
        case 0x0803: { // Write(offset, size, flush flags) from a mapped buffer -> bytes written
            if (romfs || !shared || closed) {
                req.reply(1, 0, ERR_UNSUPPORTED);
                break;
            }
            if (shared->save && shared->writable) saving = true;
            file_io::write(req, *shared->writes, shared->writable ? shared->stream.rdbuf() : nullptr,
                           reinterpret_cast<const char *>(mem::ptr(req.arg(5))));
            break;
        }
        case 0x0804: { // GetSize
            uint32_t result = shared ? shared->flush() : 0;
            uint64_t size = 0;
            if (romfs) size = update ? dump().update_romfs_size() : dump().romfs_size();
            else if (shared && !result) {
                std::error_code ec;
                size = fs::file_size(shared->path, ec);
                if (ec) result = file_io::error(ec.default_error_condition().value());
            }
            req.reply(3, 0, result).push64(result ? 0 : size);
            break;
        }
        case 0x0805: { // SetSize(size)
            uint64_t n = uint64_t(req.arg(0)) | (uint64_t(req.arg(1)) << 32);
            uint32_t result = !shared || closed || !shared->writable ? file_io::read_only : shared->flush();
            if (!result) {
                if (shared->save) saving = true;
                std::error_code ec;
                fs::resize_file(shared->path, n, ec);
                if (ec) result = file_io::error(ec.default_error_condition().value());
            }
            req.reply(1, 0, shared ? shared->writes->record(result) : result);
            break;
        }
        case 0x0808: // Close
            req.reply(1, 0, close_link());
            break;
        case 0x0809: // Flush
            req.reply(1, 0, shared ? shared->flush() : 0);
            break;
        case 0x080A: // SetPriority
            req.reply(1, 0);
            break;
        case 0x080B: { // GetPriority
            auto r = req.reply(2, 0);
            r.push(0);
            break;
        }
        case 0x080C: { // OpenLinkFile -> another session to this same file
            auto r = req.reply(1, 2);
            auto link = std::make_shared<File>();
            link->romfs = romfs, link->update = update, link->shared = shared;
            if (shared) shared->open_links++;
            r.push_handles({kernel::add_handle(std::make_shared<kernel::Session>(link))}, true);
            break;
        }
        default:
            unimplemented(*this, req);
        }
    }
};

// ---- directories ----

struct Directory : Service {
    struct Entry {
        std::string name;
        bool dir;
        uint64_t size;
    };
    std::vector<Entry> entries;
    size_t next = 0;

    Directory() : Service("fs directory") {}

    void handle(Request &req) override {
        switch (req.id()) {
        case 0x0801: { // Read(count) -> entries read, into a mapped buffer of 0x228-byte entries
            uint32_t count = req.arg(0), desc = req.arg(1), dest = req.arg(2), n = 0;
            for (; n < count && next < entries.size(); n++, next++) {
                uint8_t *e = mem::ptr(dest + n * 0x228);
                std::memset(e, 0, 0x228);
                const Entry &en = entries[next];
                std::string name = en.name;
                for (size_t i = 0; i < name.size() && i < 0x105; i++) {
                    e[i * 2] = uint8_t(name[i]); // UTF-16LE
                }
                // 8.3 short name and extension, upper case (FS_DirectoryEntry layout:
                // 0x20C shortName[10], 0x216 shortExt[4], 0x21A valid, 0x21B reserved, 0x21C attributes)
                std::string stem = fs::path(name).stem().string(), ext = fs::path(name).extension().string();
                if (!ext.empty()) ext = ext.substr(1);
                for (size_t i = 0; i < 8 && i < stem.size(); i++)
                    e[0x20C + i] = uint8_t(std::toupper(static_cast<unsigned char>(stem[i])));
                for (size_t i = 0; i < 3 && i < ext.size(); i++)
                    e[0x216 + i] = uint8_t(std::toupper(static_cast<unsigned char>(ext[i])));
                e[0x21A] = 1;
                bool dir = en.dir;
                e[0x21C] = dir ? 1 : 0;
                uint64_t size = dir ? 0 : en.size;
                std::memcpy(e + 0x220, &size, 8);
            }
            auto r = req.reply(2, 2);
            r.push(n);
            r.push(desc);
            r.push(dest);
            break;
        }
        case 0x0802: // Close
            req.reply(1, 0);
            break;
        default:
            unimplemented(*this, req);
        }
    }
};

// ---- archives ----

struct Archive {
    uint32_t id;
    fs::path root; // empty for RomFS-backed archives
    std::shared_ptr<file_io::ArchiveWrites> writes = std::make_shared<file_io::ArchiveWrites>();
};

// shared extdata holding the system-wide Play Coin count
constexpr uint32_t PLAY_COINS_EXTDATA = 0xF000000B;

void create_play_coins(const fs::path &root) {
    fs::path file = root / "gamecoin.dat";
    if (fs::exists(file)) return;
    fs::create_directories(root);
    // magic, total coins, coins today, total steps, steps today, last date (year, month, day)
    struct {
        uint32_t magic = 0x4F00;
        uint16_t total_coins = 42, coins_today = 0;
        uint32_t total_steps = 0, steps_today = 0;
        uint16_t year = 2014;
        uint8_t month = 12, day = 29;
    } coins;
    std::ofstream(file, std::ios::binary).write(reinterpret_cast<const char *>(&coins), sizeof coins);
    LOG("fs: created %s", file.string().c_str());
}

// this game's own data folder
const fs::path &game_root() {
    static const fs::path root = [] {
        fs::path r = platform::game_dir(dump().program_id());
        fs::create_directories(r);
        return r;
    }();
    return root;
}

struct FsUser : Service {
    std::map<uint64_t, Archive> archives;
    uint64_t next_archive = 1;

    FsUser() : Service("fs:USER") {}

    std::optional<SaveStore> store;
    std::shared_ptr<file_io::ArchiveWrites> save_writes;

    SaveStore &saves() {
        if (!store) store.emplace(game_root());
        return *store;
    }

    uint32_t commit(Archive &a) {
        auto result = a.writes->commit();
        if (a.id == SAVE_DATA) {
            // A short write cannot be repaired by a second commit. Reopening
            // the save archive starts a fresh copy of the last good data.
            if (result) return a.writes->record(result);
            saves().commit();
        }
        return result;
    }

    void close_archive(uint64_t handle) {
        auto it = archives.find(handle);
        if (it == archives.end()) return;
        bool save = it->second.id == SAVE_DATA;
        archives.erase(it);
        if (!save) return;
        for (auto &[id, a] : archives)
            if (a.id == SAVE_DATA) return;
        save_writes.reset();
        saving = false;
        save_finished.notify_all();
        saves().discard();
    }
    // SD-card extra data, by extdata id
    fs::path extdata_root(uint32_t low, uint32_t high) const {
        char name[24];
        std::snprintf(name, sizeof name, "%08x%08x", high, low);
        return platform::state_dir() / "extdata" / name;
    }

    // opens archive `id`; result code on failure
    uint32_t open_archive(uint32_t id, const Path &path, Archive *out) {
        switch (id) {
        case SELF_NCCH:
        case NCCH:
            *out = {id, {}};
            return kernel::RESULT_OK;
        case SAVE_DATA:
            if (!saves().formatted()) return ERR_NOT_FORMATTED;
            if (!save_writes) save_writes = std::make_shared<file_io::ArchiveWrites>();
            *out = {id, saves().open(), save_writes};
            return kernel::RESULT_OK;
        case EXT_SAVE_DATA: { // binary path: media type, extdata id low, high
            uint32_t w[3] = {};
            std::memcpy(w, path.data.data(), std::min<size_t>(path.data.size(), sizeof w));
            fs::path root = extdata_root(w[1], w[2]);
            if (!fs::exists(root)) return ERR_EXTDATA_NOT_FOUND;
            *out = {id, root};
            return kernel::RESULT_OK;
        }
        case SDMC: {
            fs::path root = platform::state_dir() / "sdmc";
            fs::create_directories(root);
            *out = {id, root};
            return kernel::RESULT_OK;
        }
        case SHARED_EXT_SAVE_DATA: {
            // binary path: media type, extdata id (u64)
            uint32_t ext_id = path.data.size() >= 8 ? uint32_t(path.data[4] | (path.data[5] << 8) |
                                                                (path.data[6] << 16) | (path.data[7] << 24))
                                                     : 0;
            char name[16];
            std::snprintf(name, sizeof name, "%08x", ext_id);
            fs::path root = platform::state_dir() / "extdata" / "shared" / name;
            if (ext_id == PLAY_COINS_EXTDATA) create_play_coins(root);
            if (!fs::exists(root)) {
                LOG("fs: shared extdata %08x not present", ext_id);
                return ERR_ARCHIVE_NOT_FOUND;
            }
            *out = {id, root};
            return kernel::RESULT_OK;
        }
        default: {
            std::string bytes;
            for (uint8_t b : path.data) {
                char buf[4];
                std::snprintf(buf, sizeof buf, "%02x", b);
                bytes += buf;
            }
            LOG("fs: archive %#x (path type %u: %s) not supported; reporting it as not found", id, path.type,
                bytes.c_str());
            return ERR_ARCHIVE_NOT_FOUND;
        }
        }
    }

    Archive *archive(uint32_t lo, uint32_t hi) {
        auto it = archives.find(uint64_t(lo) | (uint64_t(hi) << 32));
        return it == archives.end() ? nullptr : &it->second;
    }

    // opens a file in an archive; result code, and the file on success
    uint32_t open_file(const Archive &a, const Path &path, uint32_t flags, std::shared_ptr<File> *out) {
        auto f = std::make_shared<File>();
        if (a.root.empty()) {
            // RomFS: binary path whose first word is the content type (0 = RomFS, 5 = the update's
            // RomFS, which a game with no update installed doesn't find)
            uint32_t type = 0;
            if (path.data.size() >= 4) std::memcpy(&type, path.data.data(), 4);
            if (type == 5 && (!dump().has_update() || !dump().update_romfs_size())) return ERR_FILE_NOT_FOUND;
            if (type != 0 && type != 5) {
                LOG("fs: NCCH content type %u not supported", type);
                return ERR_FILE_NOT_FOUND;
            }
            f->romfs = true, f->update = type == 5;
            if (f->update) LOG("fs: the game opened its update's RomFS");
            *out = f;
            return kernel::RESULT_OK;
        }
        auto p = host_path(a.root, path);
        if (!p) return ERR_PATH_NOT_FOUND;
        bool write = flags & 2, create = flags & 4;
        if (!fs::exists(*p)) {
            if (!create) return ERR_FILE_NOT_FOUND;
            if (!std::ofstream(*p, std::ios::binary)) return a.writes->record(file_io::error());
        }
        f->shared = std::make_shared<OpenHost>();
        f->shared->path = *p;
        f->shared->writes = a.writes;
        f->shared->writable = write;
        f->shared->save = a.id == SAVE_DATA;
        if (write) f->shared->stream.rdbuf()->pubsetbuf(nullptr, 0);
        f->shared->stream.open(*p, std::ios::binary | std::ios::in | (write ? std::ios::out : std::ios::openmode{}));
        if (!f->shared->stream) return write ? a.writes->record(file_io::error()) : ERR_FILE_NOT_FOUND;
        if (write) a.writes->streams.emplace_back(std::shared_ptr<std::fstream>(f->shared, &f->shared->stream));
        *out = f;
        return kernel::RESULT_OK;
    }

    void reply_file(Request &req, uint32_t result, const std::shared_ptr<File> &f, const char *what,
                    const Path &path) {
        LOG_IPC("fs %s \"%s\" -> %08x", what, path.type == PATH_BINARY ? "<binary>" : path.text().c_str(), result);
        if (result != kernel::RESULT_OK) {
            req.reply(1, 0, result);
            return;
        }
        auto r = req.reply(1, 2);
        r.push_handles({kernel::add_handle(std::make_shared<kernel::Session>(f))}, true);
    }

    void handle(Request &req) override try {
        switch (req.id()) {
        case 0x0801: // Initialize
        case 0x0861: // InitializeWithSdkVersion
        case 0x0862: // SetPriority
            req.reply(1, 0);
            break;
        case 0x0863: { // GetPriority
            auto r = req.reply(2, 0);
            r.push(0);
            break;
        }
        case 0x080C: { // OpenArchive(id, path type, size, path) -> archive handle
            Archive a;
            Path path = read_path(req.arg(1), req.arg(2), req.arg(4));
            uint32_t result = open_archive(req.arg(0), path, &a);
            if (req.arg(0) == EXT_SAVE_DATA && path.data.size() >= 12) { // which game's extdata
                uint32_t low, high;
                std::memcpy(&low, path.data.data() + 4, 4);
                std::memcpy(&high, path.data.data() + 8, 4);
                LOG_IPC("fs OpenArchive %#x (extdata %08x%08x) -> %08x", req.arg(0), high, low, result);
            } else {
                LOG_IPC("fs OpenArchive %#x -> %08x", req.arg(0), result);
            }
            if (result != kernel::RESULT_OK) {
                req.reply(1, 0, result);
                break;
            }
            uint64_t h = next_archive++;
            archives[h] = a;
            auto r = req.reply(3, 0);
            r.push64(h);
            break;
        }
        case 0x080D: { // ControlArchive(archive, action, ...)
            Archive *a = archive(req.arg(0), req.arg(1));
            req.reply(1, 0, !a ? kernel::RESULT_INVALID_HANDLE : req.arg(2) == 0 ? commit(*a) : 0);
            break;
        }
        case 0x080E: // CloseArchive(handle)
            close_archive(uint64_t(req.arg(0)) | (uint64_t(req.arg(1)) << 32));
            req.reply(1, 0);
            break;
        case 0x0802: { // OpenFile(transaction, archive, path type, size, flags, attributes, path)
            Archive *a = archive(req.arg(1), req.arg(2));
            Path path = read_path(req.arg(3), req.arg(4), req.arg(8));
            std::shared_ptr<File> f;
            uint32_t result = a ? open_file(*a, path, req.arg(5), &f) : kernel::RESULT_INVALID_HANDLE;
            reply_file(req, result, f, "OpenFile", path);
            break;
        }
        case 0x0803: { // OpenFileDirectly(transaction, archive id, archive path, file path, flags, attrs)
            Archive a;
            Path apath = read_path(req.arg(2), req.arg(3), req.arg(9));
            Path fpath = read_path(req.arg(4), req.arg(5), req.arg(11));
            uint32_t result = open_archive(req.arg(1), apath, &a);
            std::shared_ptr<File> f;
            if (result == kernel::RESULT_OK) result = open_file(a, fpath, req.arg(6), &f);
            reply_file(req, result, f, "OpenFileDirectly", fpath);
            break;
        }
        case 0x0804:   // DeleteFile(transaction, archive, path type, size, path)
        case 0x0806:   // DeleteDirectory
        case 0x0807: { // DeleteDirectoryRecursively
            Archive *a = archive(req.arg(1), req.arg(2));
            Path path = read_path(req.arg(3), req.arg(4), req.arg(6));
            auto p = a && !a->root.empty() ? host_path(a->root, path) : std::nullopt;
            uint32_t result;
            if (!p || !fs::exists(*p)) {
                result = req.id() == 0x0804 ? ERR_FILE_NOT_FOUND : ERR_PATH_NOT_FOUND;
            } else {
                std::error_code ec;
                if (req.id() == 0x0807) fs::remove_all(*p, ec);
                else fs::remove(*p, ec);
                result = ec ? ERR_PATH_NOT_FOUND : kernel::RESULT_OK;
            }
            LOG_IPC("fs Delete \"%s\" -> %08x", path.text().c_str(), result);
            req.reply(1, 0, result);
            break;
        }
        case 0x0805:   // RenameFile(transaction, src archive, src type, src size, dst archive, dst type, dst size)
        case 0x080A: { // RenameDirectory
            Archive *sa = archive(req.arg(1), req.arg(2)), *da = archive(req.arg(5), req.arg(6));
            Path src = read_path(req.arg(3), req.arg(4), req.arg(10));
            Path dst = read_path(req.arg(7), req.arg(8), req.arg(12));
            auto sp = sa && !sa->root.empty() ? host_path(sa->root, src) : std::nullopt;
            auto dp = da && !da->root.empty() ? host_path(da->root, dst) : std::nullopt;
            uint32_t result = ERR_PATH_NOT_FOUND;
            if (sp && dp && fs::exists(*sp)) {
                if (fs::exists(*dp)) {
                    result = ERR_ALREADY_EXISTS;
                } else {
                    std::error_code ec;
                    fs::rename(*sp, *dp, ec);
                    result = ec ? ERR_PATH_NOT_FOUND : kernel::RESULT_OK;
                }
            }
            req.reply(1, 0, result);
            break;
        }
        case 0x0808: { // CreateFile(transaction, archive, path type, size, attributes, file size, path)
            Archive *a = archive(req.arg(1), req.arg(2));
            Path path = read_path(req.arg(3), req.arg(4), req.arg(9));
            uint64_t size = uint64_t(req.arg(6)) | (uint64_t(req.arg(7)) << 32);
            auto p = a && !a->root.empty() ? host_path(a->root, path) : std::nullopt;
            uint32_t result;
            if (!p || !fs::exists(p->parent_path())) {
                result = ERR_PATH_NOT_FOUND;
            } else if (fs::exists(*p)) {
                result = ERR_ALREADY_EXISTS;
            } else {
                std::ofstream file(*p, std::ios::binary);
                file.close();
                result = file ? 0 : a->writes->record(file_io::error());
                if (!result) {
                    std::error_code ec;
                    fs::resize_file(*p, size, ec);
                    if (ec) result = a->writes->record(file_io::error(ec.default_error_condition().value()));
                }
            }
            LOG_IPC("fs CreateFile \"%s\" (%llu bytes) -> %08x", path.text().c_str(), (unsigned long long)size,
                    result);
            req.reply(1, 0, result);
            break;
        }
        case 0x0809: { // CreateDirectory(transaction, archive, path type, size, attributes, path)
            Archive *a = archive(req.arg(1), req.arg(2));
            Path path = read_path(req.arg(3), req.arg(4), req.arg(7));
            auto p = a && !a->root.empty() ? host_path(a->root, path) : std::nullopt;
            std::error_code ec;
            uint32_t result = !p                      ? ERR_PATH_NOT_FOUND
                              : fs::exists(*p, ec)    ? ERR_DIR_ALREADY_EXISTS
                              : fs::create_directory(*p, ec) ? kernel::RESULT_OK
                                                             : ERR_PATH_NOT_FOUND;
            req.reply(1, 0, result);
            break;
        }
        case 0x080B: { // OpenDirectory(archive, path type, size, path) -> directory
            Archive *a = archive(req.arg(0), req.arg(1));
            Path path = read_path(req.arg(2), req.arg(3), req.arg(5));
            auto p = a && !a->root.empty() ? host_path(a->root, path) : std::nullopt;
            if (!p || !fs::is_directory(*p)) {
                req.reply(1, 0, ERR_PATH_NOT_FOUND);
                break;
            }
            auto d = std::make_shared<Directory>();
            std::error_code ec;
            for (auto &e : fs::directory_iterator(*p, ec))
                d->entries.push_back({e.path().filename().string(), e.is_directory(ec), e.is_directory(ec) ? 0 : e.file_size(ec)});
            auto r = req.reply(1, 2);
            r.push_handles({kernel::add_handle(std::make_shared<kernel::Session>(d))}, true);
            break;
        }
        case 0x0812: { // GetFreeBytes(archive)
            auto r = req.reply(3, 0);
            r.push64(512ull << 20);
            break;
        }
        case 0x0817:   // IsSdmcDetected: the user data folder stands in for the SD card
        case 0x0818: { // IsSdmcWritable
            auto r = req.reply(2, 0);
            r.push(1);
            break;
        }
        case 0x0851: { // CreateExtSaveData(media, id low, id high, unknown, dirs, files, size lo/hi, icon size, icon)
            fs::path root = extdata_root(req.arg(1), req.arg(2));
            std::error_code ec;
            fs::create_directories(root, ec);
            LOG("fs: created extra save data %s", root.string().c_str());
            req.reply(1, 0);
            break;
        }
        case 0x0852: { // DeleteExtSaveData(media, id low, id high, unknown)
            std::error_code ec;
            fs::remove_all(extdata_root(req.arg(1), req.arg(2)), ec);
            req.reply(1, 0);
            break;
        }
        case 0x0821: { // CardSlotIsInserted
            auto r = req.reply(2, 0);
            r.push(1);
            break;
        }
        case 0x0845: { // GetFormatInfo(archive id, path) -> total size, directories, files, duplicate data
            if (req.arg(0) == SAVE_DATA && !saves().formatted()) {
                req.reply(1, 0, ERR_NOT_FORMATTED);
                break;
            }
            auto r = req.reply(5, 0);
            r.push(512 << 10);
            r.push(32);
            r.push(32);
            r.push(0);
            break;
        }
        // Secure values guard against restoring old saves; the game stores one per slot and
        // checks it against the save. Kept next to the save directory, not inside it.
        case 0x0875: { // SetThisSaveDataSecureValue(?, ?, slot, value lo, value hi, ?)
            uint64_t value = req.arg(3) | (uint64_t(req.arg(4)) << 32);
            if (!saves().formatted()) {
                req.reply(1, 0, ERR_NOT_FORMATTED);
                break;
            }
            saves().open();
            std::ofstream file(saves().secure_value(req.arg(2)), std::ios::binary);
            file.write(reinterpret_cast<const char *>(&value), sizeof value);
            file.close();
            uint32_t result = file ? 0 : file_io::error();
            if (save_writes) {
                saving = true;
                save_writes->record(result);
            } else {
                if (!result) saves().commit();
                saves().discard();
            }
            req.reply(1, 0, result);
            break;
        }
        case 0x086F: { // GetThisSaveDataSecureValue(slot) -> exists, is gamecard, value
            uint64_t value = 0;
            bool exists = bool(std::ifstream(saves().secure_value(req.arg(0)), std::ios::binary)
                                   .read(reinterpret_cast<char *>(&value), sizeof value));
            auto r = req.reply(5, 0);
            r.push(exists);
            r.push(1);
            r.push64(exists ? value : 0);
            break;
        }
        case 0x084C: // FormatSaveData(archive id, path, block size, dirs, files, buckets, duplicate data)
            if (req.arg(0) == SAVE_DATA) {
                saves().format();
                LOG("fs: initialized save workspace");
            }
            req.reply(1, 0);
            break;
        default:
            unimplemented(*this, req);
        }
    } catch (const fs::filesystem_error &e) {
        LOG("fs: command %04x failed: %s", req.id(), e.what());
        req.reply(1, 0, file_io::error(e.code().default_error_condition().value()));
    }
};

} // namespace

void register_fs() { register_service({"fs:USER"}, std::make_shared<FsUser>()); }

[[noreturn]] void exit_after_save() {
    // Taking the lock waits out any running commit. Between IPC calls let the
    // guest reach CloseArchive, but don't commit an abandoned partial write.
    std::unique_lock lk(kernel::k().lock);
    if (!save_finished.wait_for(lk, std::chrono::seconds(2), [] { return !saving; }))
        LOG("fs: exiting with uncommitted work; keeping the last committed save");
    // With the lock still held no new file request can race process exit.
    std::_Exit(0);
}

} // namespace hle
