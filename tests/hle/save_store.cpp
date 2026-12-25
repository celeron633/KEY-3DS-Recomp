#include "hle/save_store.h"

#include <chrono>
#include <cstdlib>
#include <fstream>
#include <string>

namespace {
namespace fs = std::filesystem;
using hle::SaveStore;

void check(bool ok, const char *what) {
    if (!ok) {
        std::fprintf(stderr, "Save test failed: %s\n", what);
        std::exit(1);
    }
}

void put(const fs::path &file, const std::string &data) {
    std::ofstream out(file, std::ios::binary);
    out.write(data.data(), data.size());
    out.close();
    check(bool(out), "write fixture");
}

void stage(SaveStore &store, char value) {
    put(store.open() / "savedata.dat", std::string(0x32000, value));
    put(store.secure_value(7), std::string(8, value));
}

void expect(const fs::path &dir, char value) {
    auto matches = [&](const fs::path &name, size_t size) {
        std::ifstream file(dir / name, std::ios::binary);
        std::string data(size, 0);
        return file.read(data.data(), size) && data == std::string(size, value) && file.peek() == EOF;
    };
    check(matches("save/savedata.dat", 0x32000), "complete save");
    check(matches("save_secure_value_7.bin", 8), "matching secure value");
}
} // namespace

int main(int argc, char **argv) try {
    check(argc == 2, "missing test output directory");
    auto name = "save-test-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count());
    auto root = fs::path(argv[1]) / name;
    check(fs::create_directories(root), "create isolated directory");
    auto journal = root / "save.txn";
    {
        SaveStore store(root);
        check(!store.formatted(), "new archive");
        store.format();
        stage(store, 'a');
        check(!fs::exists(root / "save"), "no publication before first commit");
        try {
            SaveStore other(root);
            check(false, "second writer accepted");
        } catch (const fs::filesystem_error &) {}
        store.commit();
        stage(store, 'b');
        store.commit();
        expect(root, 'b');
        expect(journal / "backup", 'a');
        // Interrupted while writing the working file.
        put(store.open() / "savedata.dat", "partial");
        try {
            store.commit();
            check(false, "accepted truncated work");
        } catch (const fs::filesystem_error &) {}
    }
    {
        SaveStore store(root);
        expect(root, 'b');
        expect(journal / "backup", 'a');
        stage(store, 'c');
        // Stop after the new copy is made but before publishing pending.
        fs::remove_all(journal / "next");
        fs::rename(journal / "work", journal / "next");
    }
    {
        SaveStore store(root);
        expect(root, 'b');
        stage(store, 'c');
#ifdef _WIN32
        // Windows denies rename over an open file. Block the last rename
        // to interrupt installation after the save and slot were replaced.
        std::ifstream pinned(root / "save.sha256", std::ios::binary);
        check(bool(pinned), "pin live manifest");
        try {
            store.commit();
            check(false, "expected interrupted install");
        } catch (const fs::filesystem_error &) {}
#else
        // POSIX permits replacement of an open file. Recreate the state just
        // before the last rename: new save and slot, old live manifest.
        store.commit();
        auto pending = journal / "pending";
        fs::create_directory(pending);
        fs::copy(root / "save", pending / "save", fs::copy_options::recursive);
        for (auto file : {"save_secure_value_7.bin", "save.sha256"})
            fs::copy_file(root / file, pending / file);
        fs::copy_file(journal / "backup/save.sha256", root / "save.sha256", fs::copy_options::overwrite_existing);
#endif
        check(fs::is_directory(journal / "pending"), "restartable installation");
        expect(journal / "backup", 'b');
    }
    {
        SaveStore store(root);
        expect(root, 'c');
        expect(journal / "backup", 'b');
        check(!fs::exists(journal / "pending"), "completed restart");
        stage(store, 'd');
        store.commit();
        expect(root, 'd');
        expect(journal / "backup", 'c');
    }
    fs::remove(root / "save.sha256"); // legacy installations have no manifest
    {
        SaveStore store(root);
        stage(store, 'e');
        store.commit();
        expect(root, 'e');
        expect(journal / "backup", 'd');
        store.discard();
    }
    // An abrupt exit leaves uncommitted data behind. Even a full-sized
    // workspace must not take precedence over a verified backup.
    auto damaged = root / "save/savedata.dat";
    put(damaged, "truncated");
    fs::create_directories(journal / "work/save");
    put(journal / "work/save/savedata.dat", std::string(0x32000, 'z'));
    {
        SaveStore store(root);
        expect(root, 'd');
        bool preserved = false;
        for (const auto &e : fs::directory_iterator(journal)) {
            auto bad = e.path() / "damaged/save/savedata.dat";
            if (fs::is_regular_file(bad) && fs::file_size(bad) == 9)
                preserved = fs::file_size(e.path() / "work/save/savedata.dat") == 0x32000;
        }
        check(preserved, "preserved damaged save and uncommitted data");
        stage(store, 'f');
        store.commit();
        expect(root, 'f');
        expect(journal / "backup", 'd');
        store.discard();
    }
    put(root / "save_secure_value_7.bin", "mismatch");
    {
        SaveStore store(root);
        expect(root, 'd');
    }
    fs::remove_all(root / "save");
    {
        SaveStore store(root);
        expect(root, 'd');
    }
    put(damaged, "bad");
    put(journal / "backup/save/savedata.dat", "also bad");
    try {
        SaveStore store(root);
        check(false, "accepted damaged primary and backup");
    } catch (const fs::filesystem_error &) {
        check(fs::file_size(damaged) == 3 && fs::file_size(journal / "backup/save/savedata.dat") == 8,
              "no valid copy: original files must survive");
    }
    fs::remove_all(root);
    std::puts("Save store tests passed");
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "Save test failed: %s\n", e.what());
    return 1;
}
