#include "platform/sha256.h"
#include "common/log.h"

#include <openssl/sha.h>

platform::Sha256 platform::sha256(std::span<const uint8_t> bytes) {
    Sha256 result{};
    if (!SHA256(bytes.data(), bytes.size(), result.data())) fatal("SHA-256 failed");
    return result;
}
