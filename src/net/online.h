#pragma once
// Offline account interface for HLE services.
#include <cstdint>
#include <string>

namespace online {

struct Account {
    uint32_t pid = 0;
    std::string password;
};
bool enabled();
const Account &account();

// What the 3DS friends service hands a game after RequestGameAuthentication (frd:u 0x29): the NEX
// server to connect to and a token for it, or the NASC return code that refused it.
struct GameAuth {
    int32_t result = 0;      // NASC returncd: 1 is success
    int32_t http_status = 0; // 200 when the server answered
    std::string host;        // NEX authentication server, "a.b.c.d"
    uint16_t port = 0;
    std::string token;
    uint64_t server_time = 0; // seconds since 2000-01-01
};

// The NASC LOGIN for `game_server_id` (the game's NEX id, like 0x00191000) from title
// `title_id`. Blocking.
GameAuth login(uint32_t game_server_id, uint64_t title_id, uint32_t sdk_major, uint32_t sdk_minor);

// the friend code of a principal id, as a 3DS shows it (the 64-bit "friend key" value too)
uint64_t friend_code_of(uint32_t pid);

} // namespace online
