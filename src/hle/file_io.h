#pragma once

#include "hle/service.h"

#include <cerrno>
#include <filesystem>
#include <fstream>
#include <utility>
#include <vector>

namespace hle::file_io {

// FS module errors. Keep a failed write visible through Close until ControlArchive.
constexpr uint32_t io_error = 0xC96047FF;
constexpr uint32_t no_space = 0xC86044D2;
constexpr uint32_t read_only = 0xD90047EA; // not authorized, module FS

inline uint32_t error(int code = errno) {
    if (code == ENOSPC) return no_space;
    if (code == EACCES || code == EPERM) return read_only;
    return io_error;
}

struct ArchiveWrites {
    uint32_t failure = 0;
    std::vector<std::weak_ptr<std::fstream>> streams;

    uint32_t record(uint32_t result) {
        if (result && !failure) failure = result;
        return result;
    }

    uint32_t flush(std::streambuf &buffer) {
        errno = 0;
        return buffer.pubsync() == 0 ? 0 : record(error());
    }

    uint32_t commit() {
        std::erase_if(streams, [&](auto &ref) {
            auto stream = ref.lock();
            if (!stream || !stream->is_open()) return true;
            flush(*stream->rdbuf());
            return false;
        });
        return std::exchange(failure, 0);
    }
};

// ostream::write hides short writes. Ask the buffer how many bytes it accepted
// and return the mapped-buffer descriptor even on failure.
inline void write(Request &req, ArchiveWrites &writes, std::streambuf *buffer, const char *data) {
    const uint64_t offset = req.arg(0) | (uint64_t(req.arg(1)) << 32);
    const uint32_t len = req.arg(2);
    uint32_t result = 0, written = 0;
    errno = 0;
    if (!buffer) {
        result = read_only;
    } else if (offset > INT64_MAX || buffer->pubseekoff(std::streamoff(offset), std::ios::beg, std::ios::out) == -1) {
        result = error();
    } else {
        written = uint32_t(buffer->sputn(data, len));
        if (written != len) result = error();
        else if (req.arg(3) & 1) result = writes.flush(*buffer);
    }
    auto r = req.reply(2, 2, writes.record(result));
    r.push(written);
    r.push(req.arg(4));
    r.push(req.arg(5));
}

} // namespace hle::file_io
