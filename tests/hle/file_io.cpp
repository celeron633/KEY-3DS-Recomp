#include "hle/file_io.h"

#include <cstdio>
#include <cstdlib>
#include <sstream>

namespace {
using namespace hle::file_io;

void check(bool ok, const char *what) {
    if (!ok) {
        std::fprintf(stderr, "File I/O test failed: %s\n", what);
        std::exit(1);
    }
}

// Simulate a full volume without filling the developer's disk.
struct LimitedBuffer : std::stringbuf {
    std::streamsize available = 0;
    bool fail_flush = false;

    std::streamsize xsputn(const char *data, std::streamsize size) override {
        if (available < size) errno = ENOSPC;
        return std::stringbuf::xsputn(data, std::min(available, size));
    }

    int sync() override { return fail_flush ? -1 : 0; }
};
} // namespace

int main() {
    ArchiveWrites writes;
    LimitedBuffer buffer;
    uint32_t cmd[8]{};
    hle::Request req{cmd, nullptr, nullptr, {0x08030102, 0, 0, 6, 1, 0x6A, 0x1234}};
    auto attempt = [&](std::streambuf *out, uint32_t expected, uint32_t count) {
        hle::file_io::write(req, writes, out, "abcdef");
        check(cmd[0] == 0x08030082 && cmd[1] == expected && cmd[2] == count, "result and byte count");
        check(cmd[3] == 0x6A && cmd[4] == 0x1234, "mapped buffer");
        check(writes.commit() == expected, "archive commit");
    };
    attempt(nullptr, read_only, 0);
    attempt(&buffer, no_space, 0);
    buffer.available = 3;
    attempt(&buffer, no_space, 3);
    check(buffer.str() == "abc", "partial contents");
    req.in[2] = UINT32_MAX;
    attempt(&buffer, io_error, 0);
    req.in[2] = 0;
    buffer.available = 6;
    buffer.fail_flush = true;
    attempt(&buffer, io_error, 6);
    buffer.fail_flush = false;
    attempt(&buffer, 0, 6);
    check(buffer.str() == "abcdef", "successful retry");
    std::puts("File I/O tests passed");
}
