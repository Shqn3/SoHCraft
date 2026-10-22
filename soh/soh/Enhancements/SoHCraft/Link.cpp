#include "Link.h"

#include <sddl.h>
#include <atomic>
#include <algorithm>
#include <cstring>
#include <string>
#include <vector>
#include <cstdio>
#include <immintrin.h>
namespace logger { template<class... T> void info(const char*, T...) {} template<class... T> void warn(const char*, T...) {} template<class... T> void error(const char*, T...) {} }

namespace sohcraft
{
	namespace
	{
		template <class T>
		std::atomic_ref<T> Atomic(T& a_value)
		{
			return std::atomic_ref<T>(a_value);
		}

		constexpr std::uint64_t kMcTimeoutMs = 3000;

		bool Elevated()
		{
			HANDLE token = nullptr;
			if (!::OpenProcessToken(::GetCurrentProcess(), TOKEN_QUERY, &token)) {
				return false;
			}
			TOKEN_ELEVATION elevation{};
			DWORD           size = 0;
			const bool      ok = ::GetTokenInformation(token, TokenElevation, &elevation, sizeof(elevation), &size);
			::CloseHandle(token);
			return ok && elevation.TokenIsElevated;
		}

		// Who may open the shared memory: this Windows user (and the system and administrators), at
		// normal integrity. Said explicitly because a Skyrim run as administrator would otherwise
		// make it administrators-only, and Minecraft (started through the desktop, so never
		// elevated) couldn't open it: it would sit there hidden, never connecting. Free with LocalFree.
		PSECURITY_DESCRIPTOR SharedWithThisUser()
		{
			std::wstring sddl = L"D:P(A;;GA;;;SY)(A;;GA;;;BA)";
			HANDLE       token = nullptr;
			if (::OpenProcessToken(::GetCurrentProcess(), TOKEN_QUERY, &token)) {
				DWORD size = 0;
				::GetTokenInformation(token, TokenUser, nullptr, 0, &size);
				std::vector<std::uint8_t> buffer(size);
				if (size && ::GetTokenInformation(token, TokenUser, buffer.data(), size, &size)) {
					LPWSTR sid = nullptr;
					if (::ConvertSidToStringSidW(reinterpret_cast<TOKEN_USER*>(buffer.data())->User.Sid, &sid)) {
						sddl += std::wstring(L"(A;;GA;;;") + sid + L")";
						::LocalFree(sid);
					}
				}
				::CloseHandle(token);
			}
			sddl += L"S:(ML;;NW;;;ME)";
			PSECURITY_DESCRIPTOR descriptor = nullptr;
			if (!::ConvertStringSecurityDescriptorToSecurityDescriptorW(sddl.c_str(), SDDL_REVISION_1, &descriptor, nullptr)) {
				logger::warn("shared memory: couldn't build its access rules ({}); using the defaults", ::GetLastError());
				return nullptr;
			}
			return descriptor;
		}
	}

	Link& Link::Get()
	{
		static Link link;
		return link;
	}

	Link::~Link() { if (base_) ::UnmapViewOfFile(base_); if (mapping_) ::CloseHandle(mapping_); }

	bool Link::Create()
	{
		if (base_) {
			return true;
		}
		const auto size = proto::kMappingBytes;
		if (Elevated()) {
			logger::info("Skyrim is running as administrator");
		}
		SECURITY_ATTRIBUTES access{ sizeof(access), SharedWithThisUser(), FALSE };
		mapping_ = ::CreateFileMappingW(INVALID_HANDLE_VALUE, access.lpSecurityDescriptor ? &access : nullptr, PAGE_READWRITE,
			static_cast<DWORD>(size >> 32), static_cast<DWORD>(size & 0xFFFFFFFF), proto::kMappingName);
		const DWORD created = ::GetLastError();
		if (access.lpSecurityDescriptor) {
			::LocalFree(access.lpSecurityDescriptor);
		}
		if (!mapping_) {
			logger::error("CreateFileMapping failed ({})", created);
			return false;
		}
		const bool existed = created == ERROR_ALREADY_EXISTS;
        if (existed) {
            auto* old = static_cast<proto::Header*>(::MapViewOfFile(mapping_, FILE_MAP_READ, 0, 0, sizeof(proto::Header)));
            if (old) {
                bool alive = old->magic == proto::kMagic && ::GetTickCount64() - old->skyrimHeartbeatMs < 3000;
                ::UnmapViewOfFile(old);
                if (alive) { ::CloseHandle(mapping_); mapping_ = nullptr; return false; }
            }
        }
		// Validate the view length before touching an appended protocol table. An older
		// Minecraft client may still hold the previous, smaller mapping during an upgrade.
		base_ = static_cast<std::uint8_t*>(::MapViewOfFile(mapping_, FILE_MAP_ALL_ACCESS, 0, 0, size));
		if (!base_) {
			logger::error("MapViewOfFile failed ({})", ::GetLastError());
			::CloseHandle(mapping_);
			mapping_ = nullptr;
			return false;
		}

		// A stale mapping can survive if Minecraft still has it open from a previous Skyrim run.
		// Reset everything Skyrim owns so rings and the overlay swap start from a known state.
		auto* header = At<proto::Header>(proto::kOffHeader);
		std::memset(base_ + proto::kOffSkyState, 0, sizeof(proto::SkyState));
		std::memset(base_ + proto::kOffOverlayCtl, 0, 0x100);
		std::memset(base_ + proto::kOffInputRing, 0, proto::kInputRingDataOff);
		std::memset(base_ + proto::kOffCollisionRing, 0, proto::kColRingDataOff);
		std::memset(base_ + proto::kOffActorTable, 0, sizeof(proto::ActorTable));
		std::memset(base_ + proto::kOffActorBodies, 0, sizeof(proto::ActorBodies));
        std::memset(base_ + proto::kOffPlatforms, 0, sizeof(proto::Platforms));
        std::memset(base_ + proto::kOffInventory, 0, sizeof(proto::InventoryState));
		std::memset(base_ + proto::kOffEventRing, 0, proto::kEventRingDataOff);
		std::memset(base_ + proto::kOffWorldEntities, 0, sizeof(proto::WorldEntities));
		std::memset(base_ + proto::kOffRenderRing, 0, proto::kRenRingDataOff);
		header->version = proto::kVersion;
		header->skyrimPid = ::GetCurrentProcessId();
		header->skyrimHeartbeatMs = ::GetTickCount64();
		Atomic(header->magic).store(proto::kMagic, std::memory_order_release);

		logger::info("shared memory {} ({} MB, {})", "Local\\SoHCraft_v1", size >> 20, existed ? "reused" : "created");
		return true;
	}

	bool Link::McAlive() const
	{
		if (!base_) {
			return false;
		}
		auto& beat = At<proto::Header>(proto::kOffHeader)->mcHeartbeatMs;
		const auto last = Atomic(beat).load(std::memory_order_acquire);
		return last != 0 && ::GetTickCount64() - last < kMcTimeoutMs;
	}

	std::uint32_t Link::McPid() const
	{
		return base_ ? Atomic(At<proto::Header>(proto::kOffHeader)->mcPid).load(std::memory_order_acquire) : 0;
	}

	void Link::Heartbeat()
	{
		if (base_) {
			Atomic(At<proto::Header>(proto::kOffHeader)->skyrimHeartbeatMs).store(::GetTickCount64(), std::memory_order_release);
		}
	}

	void Link::WriteSkyState(const proto::SkyState& a_state)
	{
		if (!base_) {
			return;
		}
		auto* dst = At<proto::SkyState>(proto::kOffSkyState);
		auto  seq = Atomic(dst->seq);
		const auto s = seq.load(std::memory_order_relaxed);
		seq.store(s + 1, std::memory_order_relaxed);
		std::atomic_thread_fence(std::memory_order_release);
		std::memcpy(reinterpret_cast<std::uint8_t*>(dst) + 4, reinterpret_cast<const std::uint8_t*>(&a_state) + 4, sizeof(proto::SkyState) - 4);
		seq.store(s + 2, std::memory_order_release);
	}

    void Link::WriteInventory(const proto::InventoryState& state) {
        if(!base_) return;
        auto* dst=At<proto::InventoryState>(proto::kOffInventory);
        auto seq=Atomic(dst->seq);auto s=seq.load(std::memory_order_relaxed);
        seq.store(s+1,std::memory_order_relaxed);
        std::atomic_thread_fence(std::memory_order_release);
        std::memcpy(reinterpret_cast<std::uint8_t*>(dst)+4,reinterpret_cast<const std::uint8_t*>(&state)+4,sizeof(state)-4);
        seq.store(s+2,std::memory_order_release);
    }
	void Link::WriteWaterGrid(const proto::WaterGrid& a_grid)
	{
		if (!base_) {
			return;
		}
		auto* dst = At<proto::WaterGrid>(proto::kOffWaterGrid);
		auto  seq = Atomic(dst->seq);
		const auto s = seq.load(std::memory_order_relaxed);
		seq.store(s + 1, std::memory_order_relaxed);
		std::atomic_thread_fence(std::memory_order_release);
		std::memcpy(reinterpret_cast<std::uint8_t*>(dst) + 4, reinterpret_cast<const std::uint8_t*>(&a_grid) + 4, sizeof(proto::WaterGrid) - 4);
		seq.store(s + 2, std::memory_order_release);
	}

	bool Link::ReadMcState(proto::McState& a_out) const
	{
		if (!base_) {
			return false;
		}
		auto* src = At<proto::McState>(proto::kOffMcState);
		proto::McState snapshot{};
		auto  seq = Atomic(src->seq);
		for (int attempt = 0; attempt < 64; ++attempt) {
			const auto s1 = seq.load(std::memory_order_acquire);
			if (s1 & 1) {
				_mm_pause();
				continue;
			}
			std::memcpy(&snapshot, src, sizeof(proto::McState));
			std::atomic_thread_fence(std::memory_order_acquire);
			if (seq.load(std::memory_order_relaxed) == s1) {
				a_out = snapshot;
				return true;
			}
		}
		return false;
	}

	void Link::PushInput(proto::InputType a_type, std::uint16_t a_code, std::int32_t a_a, std::int32_t a_b, std::int32_t a_c)
	{
		if (!base_) {
			return;
		}
		auto* ring = base_ + proto::kOffInputRing;
		auto& headRef = *reinterpret_cast<std::uint64_t*>(ring + proto::kInputRingHeadOff);
		auto& tailRef = *reinterpret_cast<std::uint64_t*>(ring + proto::kInputRingTailOff);
		const auto head = Atomic(headRef).load(std::memory_order_relaxed);
		const auto tail = Atomic(tailRef).load(std::memory_order_acquire);
		if (head - tail >= proto::kInputRingEntries) {
			return;
		}
		auto* entry = reinterpret_cast<proto::InputEvent*>(ring + proto::kInputRingDataOff) + (head & (proto::kInputRingEntries - 1));
		*entry = { static_cast<std::uint16_t>(a_type), a_code, a_a, a_b, a_c };
		Atomic(headRef).store(head + 1, std::memory_order_release);
	}

	bool Link::WriteCollision(proto::ColType a_type, const void* a_payload, std::uint32_t a_bytes)
	{
		if (!base_) {
			return false;
		}
		auto* ring = base_ + proto::kOffCollisionRing;
		auto& headRef = *reinterpret_cast<std::uint64_t*>(ring + proto::kColRingHeadOff);
		auto& tailRef = *reinterpret_cast<std::uint64_t*>(ring + proto::kColRingTailOff);
		auto* data = ring + proto::kColRingDataOff;
		constexpr auto size = proto::kColRingDataBytes;

		const std::uint64_t msgBytes = (sizeof(proto::ColMsgHeader) + a_bytes + 7) & ~7ull;
		if (msgBytes > size / 2) {
			logger::error("collision message too large ({} bytes)", msgBytes);
			return false;
		}
		auto       head = Atomic(headRef).load(std::memory_order_relaxed);
		const auto tail = Atomic(tailRef).load(std::memory_order_acquire);
		auto       pos = head % size;
		const auto padBytes = (pos + msgBytes > size) ? size - pos : 0;
		if (size - (head - tail) < msgBytes + padBytes) {
			return false;
		}
		if (padBytes) {
			*reinterpret_cast<proto::ColMsgHeader*>(data + pos) = { proto::kColPad, 0 };
			head += padBytes;
			pos = 0;
		}
		*reinterpret_cast<proto::ColMsgHeader*>(data + pos) = { a_type, a_bytes };
		std::memcpy(data + pos + sizeof(proto::ColMsgHeader), a_payload, a_bytes);
		Atomic(headRef).store(head + msgBytes, std::memory_order_release);
		return true;
	}

	void Link::WriteActors(const proto::ActorRecord* a_records, std::uint32_t a_count)
	{
		if (!base_) {
			return;
		}
		auto*      table = At<proto::ActorTable>(proto::kOffActorTable);
		auto       seq = Atomic(table->seq);
		const auto s = seq.load(std::memory_order_relaxed);
		seq.store(s + 1, std::memory_order_relaxed);
		std::atomic_thread_fence(std::memory_order_release);
		const auto count = std::min(a_count, proto::kMaxActors);
		table->count = count;
		if (count) {
			std::memcpy(table->actors, a_records, sizeof(proto::ActorRecord) * count);
		}
		seq.store(s + 2, std::memory_order_release);
	}

	void Link::WriteActorBodies(const proto::ActorBody* records, std::uint32_t count)
	{
		if (!base_) return;
		auto* table = At<proto::ActorBodies>(proto::kOffActorBodies);
		auto seq = Atomic(table->seq);
		const auto s = seq.load(std::memory_order_relaxed);
		seq.store(s + 1, std::memory_order_relaxed);
		std::atomic_thread_fence(std::memory_order_release);
		table->count = std::min(count, proto::kMaxActorBodies);
		if (table->count) std::memcpy(table->bodies, records, sizeof(proto::ActorBody) * table->count);
		seq.store(s + 2, std::memory_order_release);
	}

    void Link::WritePlatforms(const proto::Platforms& snapshot) {
        if(!base_ || snapshot.count>proto::kMaxPlatforms || snapshot.triCount>proto::kMaxPlatformTris)return;
        auto* table=At<proto::Platforms>(proto::kOffPlatforms);
        auto seq=Atomic(table->seq);auto before=seq.load(std::memory_order_relaxed);
        seq.store(before+1,std::memory_order_relaxed);std::atomic_thread_fence(std::memory_order_release);
        table->worldId=snapshot.worldId;table->epoch=snapshot.epoch;
        table->count=snapshot.count;table->triCount=snapshot.triCount;
        std::memcpy(table->records,snapshot.records,snapshot.count*sizeof(proto::PlatformRecord));
        std::memcpy(table->triangles,snapshot.triangles,snapshot.triCount*sizeof(proto::ColTri));
        seq.store(before+2,std::memory_order_release);
    }
	bool Link::PopEvent(proto::McEvent& a_out)
	{
		if (!base_) {
			return false;
		}
		auto*      ring = base_ + proto::kOffEventRing;
		auto&      headRef = *reinterpret_cast<std::uint64_t*>(ring + proto::kEventRingHeadOff);
		auto&      tailRef = *reinterpret_cast<std::uint64_t*>(ring + proto::kEventRingTailOff);
		const auto head = Atomic(headRef).load(std::memory_order_acquire);
		auto       tail = Atomic(tailRef).load(std::memory_order_relaxed);
		if (tail >= head) {
			return false;
		}
		if (head - tail > proto::kEventRingEntries) {
			tail = head - proto::kEventRingEntries;
		}
		a_out = reinterpret_cast<const proto::McEvent*>(ring + proto::kEventRingDataOff)[tail & (proto::kEventRingEntries - 1)];
		Atomic(tailRef).store(tail + 1, std::memory_order_release);
		return true;
	}

	bool Link::ReadWorldEntities(proto::WorldEntities& a_out) const
	{
		if (!base_) {
			return false;
		}
		auto* src = At<proto::WorldEntities>(proto::kOffWorldEntities);
		auto  seq = Atomic(src->seq);
		for (int attempt = 0; attempt < 16; ++attempt) {
			const auto s1 = seq.load(std::memory_order_acquire);
			if (s1 & 1) {
				_mm_pause();
				continue;
			}
			const auto count = std::min(src->count, proto::kMaxWorldEntities);
			std::memcpy(&a_out, src, offsetof(proto::WorldEntities, entities) + sizeof(proto::WorldEntity) * count);
			a_out.count = count;
			std::atomic_thread_fence(std::memory_order_acquire);
			if (seq.load(std::memory_order_relaxed) == s1) {
				return true;
			}
		}
		return false;
	}

	void Link::DrainRender(const std::function<void(std::uint32_t, const std::uint8_t*, std::uint32_t)>& a_fn, std::uint64_t a_maxBytes)
	{
		if (!base_) {
			return;
		}
		auto*      ring = base_ + proto::kOffRenderRing;
		auto&      headRef = *reinterpret_cast<std::uint64_t*>(ring + proto::kRenRingHeadOff);
		auto&      tailRef = *reinterpret_cast<std::uint64_t*>(ring + proto::kRenRingTailOff);
		const auto head = Atomic(headRef).load(std::memory_order_acquire);
		auto       tail = Atomic(tailRef).load(std::memory_order_relaxed);
		auto*      data = ring + proto::kRenRingDataOff;
		constexpr auto size = proto::kRenRingDataBytes;
		std::uint64_t  done = 0;
		if (tail > head || head - tail > size) {
			Atomic(tailRef).store(head, std::memory_order_release);
			return;
		}
		while (tail < head && done < a_maxBytes) {
			const auto pos = tail % size;
			if (size - pos < sizeof(proto::ColMsgHeader) || head - tail < sizeof(proto::ColMsgHeader)) { tail = head; break; }
			const auto* hdr = reinterpret_cast<const proto::ColMsgHeader*>(data + pos);
			if (hdr->type == proto::kRenPad) {
				tail += size - pos;
				continue;
			}
			const auto msgBytes = (sizeof(proto::ColMsgHeader) + hdr->payloadBytes + 7) & ~7ull;
			if (msgBytes > size - pos || msgBytes > head - tail) { tail = head; break; }
			a_fn(hdr->type, data + pos + sizeof(proto::ColMsgHeader), hdr->payloadBytes);
			tail += msgBytes;
			done += msgBytes;
		}
		Atomic(tailRef).store(tail, std::memory_order_release);
	}

	bool Link::AcquireOverlayFrame()
	{
		if (!base_) {
			return false;
		}
		auto& state = At<proto::OverlayCtl>(proto::kOffOverlayCtl)->state;
		if (!(Atomic(state).load(std::memory_order_acquire) & proto::kOverlayDirty)) {
			return false;
		}
		const auto old = Atomic(state).exchange(overlayFront_, std::memory_order_acq_rel);
		overlayFront_ = old & 3;
		if (overlayFront_ > 2) { overlayFront_ = 2; return false; }
		return true;
	}

	void Link::ResetOverlay()
	{
		if (!base_) {
			return;
		}
		Atomic(At<proto::OverlayCtl>(proto::kOffOverlayCtl)->state).store(0, std::memory_order_release);
		overlayFront_ = 2;
	}

	const std::uint8_t* Link::FrontPixels() const
	{
		return base_ + proto::kOffOverlayPixels + proto::kOverlaySlotBytes * overlayFront_;
	}

	const proto::OverlaySlotHdr* Link::FrontHeader() const
	{
		return At<proto::OverlaySlotHdr>(proto::kOffOverlaySlotHdr + sizeof(proto::OverlaySlotHdr) * overlayFront_);
	}
}

namespace sohcraft {
namespace {
// Seqlock snapshot of a Minecraft-written block whose first field is its sequence number.
template<class T> bool ReadSeq(const T* p,T& out) {
    for(int i=0;i<3;++i){auto seq=std::atomic_ref(const_cast<T*>(p)->seq).load(std::memory_order_acquire);if(seq&1)continue;
        std::memcpy(&out,p,sizeof(out));std::atomic_thread_fence(std::memory_order_acquire);
        if(std::atomic_ref(const_cast<T*>(p)->seq).load(std::memory_order_acquire)==seq)return true;}return false;
}
}
bool Link::ReadCoopControl(proto::CoopControl& out) const {
    return base_&&ReadSeq(At<proto::CoopControl>(proto::kOffCoopControl),out);
}
bool Link::ReadCoopPlayers(proto::CoopPlayers& out) const {
    return base_&&ReadSeq(At<proto::CoopPlayers>(proto::kOffCoopPlayers),out);
}
void Link::WriteCoopStatus(std::uint32_t epoch,std::uint32_t state,std::uint32_t serverPort){
    if(!base_)return;auto* p=At<proto::CoopStatus>(proto::kOffCoopStatus);auto seq=std::atomic_ref(p->seq);
    seq.fetch_add(1,std::memory_order_acq_rel);p->epoch=epoch;p->state=state;p->serverPort=serverPort;seq.fetch_add(1,std::memory_order_release);
}
}
