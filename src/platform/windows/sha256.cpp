#include "platform/sha256.h"
#include "common/log.h"
#include <windows.h>
#include <bcrypt.h>

platform::Sha256 platform::sha256(std::span<const uint8_t> bytes) {
    Sha256 hash{};
    if (bytes.size() > UINT32_MAX ||
        BCryptHash(BCRYPT_SHA256_ALG_HANDLE, nullptr, 0, const_cast<PUCHAR>(bytes.data()),
                   ULONG(bytes.size()), hash.data(), ULONG(hash.size())) < 0)
        fatal("Could not hash code.bin");
    return hash;
}

