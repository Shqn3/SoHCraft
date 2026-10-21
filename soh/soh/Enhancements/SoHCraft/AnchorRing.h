#pragma once
#include <atomic>
#include <cstdint>
#include <cstring>
#include <string>
#include <string_view>

namespace sohcraft {
// Bounded single-producer/single-consumer byte ring. A zero length pads to wrap.
inline bool WriteAnchorRing(std::uint8_t* ring,std::uint64_t bytes,std::string_view value) {
    constexpr std::uint64_t start=128;
    auto& head=*reinterpret_cast<std::uint64_t*>(ring);
    auto& tail=*reinterpret_cast<std::uint64_t*>(ring+64);
    auto h=std::atomic_ref(head).load(std::memory_order_relaxed);
    auto t=std::atomic_ref(tail).load(std::memory_order_acquire);
    auto size=bytes-start, used=(8+value.size()+7)&~std::uint64_t(7), at=h%size, remaining=size-at;
    if(value.empty() || value.size()>262144 || h<t || h-t>size || used>size) return false;
    auto padding=remaining<used?remaining:0;
    if(size-(h-t)<used+padding) {
        // Publish wrap padding even if this payload must wait. Otherwise an
        // empty ring can permanently reject a large packet at this offset.
        if(padding&&size-(h-t)>=padding){std::uint32_t zero=0;std::memcpy(ring+start+at,&zero,4);
            std::atomic_ref(head).store(h+padding,std::memory_order_release);}
        return false;
    }
    if(padding) { std::uint32_t zero=0;std::memcpy(ring+start+at,&zero,4);h+=padding;at=0; }
    auto n=std::uint32_t(value.size());std::memcpy(ring+start+at,&n,4);
    std::memcpy(ring+start+at+8,value.data(),value.size());
    std::atomic_ref(head).store(h+used,std::memory_order_release);return true;
}
inline bool ReadAnchorRing(std::uint8_t* ring,std::uint64_t bytes,std::string& value) {
    constexpr std::uint64_t start=128;
    auto& head=*reinterpret_cast<std::uint64_t*>(ring);
    auto& tail=*reinterpret_cast<std::uint64_t*>(ring+64);
    auto h=std::atomic_ref(head).load(std::memory_order_acquire);
    auto t=std::atomic_ref(tail).load(std::memory_order_relaxed), size=bytes-start;
    if(h<t || h-t>size) {std::atomic_ref(tail).store(h,std::memory_order_release);return false;}
    while(t<h) {
        auto at=t%size,remaining=size-at;std::uint32_t n=0;std::memcpy(&n,ring+start+at,4);
        if(!n){t+=remaining;std::atomic_ref(tail).store(t,std::memory_order_release);continue;}
        auto used=(8+std::uint64_t(n)+7)&~std::uint64_t(7);
        if(n>262144 || used>remaining || used>h-t){std::atomic_ref(tail).store(h,std::memory_order_release);return false;}
        value.assign(reinterpret_cast<char*>(ring+start+at+8),n);
        std::atomic_ref(tail).store(t+used,std::memory_order_release);return true;
    }
    return false;
}
}
