// PC feature (no PS3 counterpart): opt-in Discord Rich Presence for the running game.
#pragma once

namespace gowc::platform::discord_rpc {

void start(int game);
void stop();

}  // namespace gowc::platform::discord_rpc
