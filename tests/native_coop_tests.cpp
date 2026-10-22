#include "CoopPolicy.h"
#include "Protocol.h"
#include <cassert>
#include <cstddef>
#include <iostream>

using namespace sohcraft;

int main() {
    // The host's session key names the CoopSaves branch and the team code, so it must stay a plain lowercase UUID.
    assert(ValidCoopKey("0f0e5c1a-1b2c-4d5e-8f90-a1b2c3d4e5f6"));
    for (const char* bad : {"", "0F0E5C1A-1B2C-4D5E-8F90-A1B2C3D4E5F6", "0f0e5c1a1b2c4d5e8f90a1b2c3d4e5f6xxxx",
                            "0f0e5c1a-1b2c-4d5e-8f90-a1b2c3d4e5f", "../../../../../../../../Save/file1"})
        assert(!ValidCoopKey(bad));

    // Protocol 38 co-op blocks; fabric Proto.java/CoopMemory.java mirror these offsets.
    static_assert(proto::kVersion == 38);
    static_assert(proto::kOffCoopStatus == proto::kOffCoopControl + 64);
    static_assert(proto::kOffCoopPlayers == proto::kOffCoopControl + 128);
    static_assert(proto::kMappingBytes == proto::kOffCoopControl + 1024);
    static_assert(proto::kOffCoopPlayers + sizeof(proto::CoopPlayers) <= proto::kMappingBytes);
    static_assert(offsetof(proto::CoopControl, role) == 4 && offsetof(proto::CoopControl, port) == 8);
    static_assert(offsetof(proto::CoopControl, epoch) == 12 && offsetof(proto::CoopControl, key) == 16);
    static_assert(offsetof(proto::CoopControl, mode) == 56);
    static_assert(offsetof(proto::CoopStatus, epoch) == 4 && offsetof(proto::CoopStatus, state) == 8);
    static_assert(offsetof(proto::CoopStatus, serverPort) == 12);
    static_assert(offsetof(proto::CoopPlayers, steveCount) == 4 && offsetof(proto::CoopPlayers, self) == 8);
    static_assert(offsetof(proto::CoopPlayers, steve) == 40);
    static_assert(proto::kCoopHost == 1 && proto::kCoopGuest == 2 && proto::kCoopStory == 1 && proto::kCoopMmo == 2);
    static_assert(proto::kCoopWaitingForSave == 1 && proto::kCoopInParty == 2 && proto::kCoopFailed == 3 && proto::kCoopConnecting == 4);
    std::cout << "PASS: co-op session keys stay plain UUIDs; protocol 38 control/status/player blocks match the Fabric layout\n";
}
