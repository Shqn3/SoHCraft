#pragma once
#include <filesystem>
#include <string_view>
namespace sohcraft {
class Link;
// Drives the ShipwrightOnline session that Minecraft's /sohcraft host and /join select.
void TickCoopSession(Link& link);
// True while a co-op session is active (shared Minecraft world mapping; saves stay in Game/Save).
bool InCoopSave();
// Returns by value; SaveManager can call this from its background save thread.
std::filesystem::path SaveDirectory();
// Remote players whose Minecraft client draws them as Steve; their native puppet stays hidden.
bool RemotePlayerIsSteve(std::string_view nickname);
}
