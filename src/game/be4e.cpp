#include "game/be4e.h"
#include "loader/dump.h"
#include "common/log.h"
#include "platform/sha256.h"

namespace be4e {
void validate() {
    if (dump().program_id() != title_id || dump().has_update())
        fatal("Expected BE4E USA without updates");
    const auto &data = dump().code();
    constexpr platform::Sha256 expected = {
        0x24,0x3c,0x7a,0xf0,0x60,0xfe,0xdc,0x05,0xce,0x78,0x14,0x2c,0xab,0x12,0x7c,0xef,
        0x71,0xd9,0xd9,0xc4,0xee,0x97,0x48,0xf2,0x23,0x62,0xdd,0x1a,0x2e,0x6a,0xf9,0xaa};
    if (data.size() != 10166272 || platform::sha256(data) != expected)
        fatal("BE4E code.bin does not match this module");
    LOG("BE4E USA: verified code.bin SHA-256");
}
} // namespace be4e
