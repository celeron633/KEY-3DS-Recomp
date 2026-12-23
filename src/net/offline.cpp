#include "net/online.h"

namespace online {
bool enabled() { return false; }
const Account &account() { static Account empty; return empty; }
GameAuth login(uint32_t,uint64_t,uint32_t,uint32_t) { return {}; }
uint64_t friend_code_of(uint32_t) { return 0; }
}
