#pragma once
// Local wireless transport. KEY3DS_RELAY=host:port overrides the local UDP hub.
#include <cstddef>
#include <cstdint>
#include <vector>

namespace net {

// joins the room (starting the hub here if it's local and nobody runs it); false if sockets don't
// work or the relay can't be found. From then on a thread keeps us in the room.
bool air_start();
// sends a frame to everyone else on the air
void air_send(const void *data, size_t size);
// the next frame from someone else, without waiting; false when none has arrived
bool air_recv(std::vector<uint8_t> &frame);
// whether a relay is chosen: then the game joins its room when it starts, so the others see it
bool air_wanted();

} // namespace net
