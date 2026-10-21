#pragma once
#include <string>
#include <string_view>
#include <cstdint>
#include <cstdio>

namespace sohcraft {
// Stable across scene/age changes and restarts. Never transmit a local save path.
inline std::string InventoryProfileKey(std::string_view branch,unsigned slot,std::uint64_t created,unsigned quest,unsigned seed) {
    auto identity=std::string(branch)+":"+std::to_string(slot)+":"+std::to_string(created)+":"+std::to_string(quest)+":"+std::to_string(seed);
    std::uint64_t a=14695981039346656037ull,b=7809847782465536322ull;
    for(unsigned char ch:identity){a=(a^ch)*1099511628211ull;b=(b^ch)*14029467366897019727ull;}
    char key[33];std::snprintf(key,sizeof(key),"%016llx%016llx",static_cast<unsigned long long>(a),static_cast<unsigned long long>(b));
    return key;
}
}
