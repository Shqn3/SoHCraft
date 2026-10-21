#pragma once
#include <filesystem>
namespace sohcraft {
class Link;
void TickAnchorSession(Link& link);
bool InCoopSave();
// Returns by value; SaveManager can call this from its background save thread.
std::filesystem::path SaveDirectory();
}
