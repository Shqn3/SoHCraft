#pragma once
#include <string_view>
namespace sohcraft {
// The host's co-op session key (a lowercase UUID); it names the CoopSaves branch and the team code.
inline bool ValidCoopKey(std::string_view key) {
    if(key.size()!=36)return false;
    for(unsigned i=0;i<36;++i) {
        bool dash=i==8||i==13||i==18||i==23;
        if(dash?key[i]!='-':!((key[i]>='0'&&key[i]<='9')||(key[i]>='a'&&key[i]<='f')))return false;
    }
    return true;
}
}
