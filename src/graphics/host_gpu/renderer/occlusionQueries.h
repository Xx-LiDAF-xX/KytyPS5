#ifndef EMULATOR_SRC_GRAPHICS_HOST_GPU_RENDERER_OCCLUSIONQUERIES_H_
#define EMULATOR_SRC_GRAPHICS_HOST_GPU_RENDERER_OCCLUSIONQUERIES_H_

#include "common/common.h"
#include "graphics/host_gpu/vulkanCommon.h"

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace Libs::Graphics {

class CommandScheduler;
struct GraphicContext;

// The guest's query results (16-byte aligned): a begin/end pair of running z-pass counters per DB,
// 16 bytes apart; bit 63 marks a written counter. A query's samples are the sum of end - begin.
constexpr uint32_t OCCLUSION_QUERY_DBS        = 16;
constexpr uint64_t OCCLUSION_QUERY_READY      = 1ull << 63u;
constexpr uint64_t OCCLUSION_QUERY_DUMP_BYTES = OCCLUSION_QUERY_DBS * 2 * sizeof(uint64_t);

// A dump of the running count, all of it in DB 0. A begin also clears its end counters before
// setting the begin ready bits; an end writes the last DB ready bit after DB 0's counter lands.
inline void WriteZPassCounters(volatile uint64_t* results, uint64_t samples, bool begin) {
	if (begin) {
		for (uint32_t db = 0; db < OCCLUSION_QUERY_DBS; db++) {
			results[db * 2 + 1] = 0;
		}
		std::atomic_thread_fence(std::memory_order_release);
		for (uint32_t db = 0; db < OCCLUSION_QUERY_DBS; db++) {
			results[db * 2] = OCCLUSION_QUERY_READY | (db == 0 ? samples : 0);
		}
		return;
	}
	for (uint32_t db = 0; db + 1 < OCCLUSION_QUERY_DBS; db++) {
		results[db * 2] = OCCLUSION_QUERY_READY | (db == 0 ? samples : 0);
	}
	std::atomic_thread_fence(std::memory_order_release);
	results[(OCCLUSION_QUERY_DBS - 1) * 2] =
	    OCCLUSION_QUERY_READY | (OCCLUSION_QUERY_DBS == 1 ? samples : 0);
}

// Counts how many leading completed dumps can be safely retired without retiring an unclosed
// Begin dump whose End has not yet finished on the GPU.
template <typename DumpRange, typename IsFreeFn>
[[nodiscard]] inline size_t CountPublishableOcclusionDumps(const DumpRange& dumps,
                                                           IsFreeFn&&       is_free) {
	size_t   ready_count = 0;
	uint64_t open_depth  = 0;
	for (size_t i = 0; i < dumps.size(); ++i) {
		if (!is_free(dumps[i].tick)) {
			break;
		}
		if ((dumps[i].address & 8u) == 0) {
			++open_depth;
		} else if (open_depth != 0) {
			--open_depth;
		}
		if (open_depth == 0) {
			ready_count = i + 1;
		}
	}
	return ready_count;
}

template <typename DumpRange>
[[nodiscard]] inline bool OcclusionDumpsIntersectRange(const DumpRange& dumps, uint64_t vaddr,
                                                       uint64_t size) noexcept {
	if (size == 0) {
		return false;
	}
	const uint64_t end = size > UINT64_MAX - vaddr ? UINT64_MAX : vaddr + size;
	for (const auto& dump: dumps) {
		const uint64_t base     = dump.address & ~uint64_t {8};
		const uint64_t dump_end = base > UINT64_MAX - OCCLUSION_QUERY_DUMP_BYTES
		                              ? UINT64_MAX
		                              : base + OCCLUSION_QUERY_DUMP_BYTES;
		if (vaddr < dump_end && end > base) {
			return true;
		}
	}
	return false;
}

// The guest's z-pass counters from host occlusion queries: a draw counts its samples while a guest
// query is open, and the dumps' counters are written before the guest can see the GPU ran them.
class OcclusionQueries {
public:
	OcclusionQueries(GraphicContext& graphics, CommandScheduler& scheduler);
	~OcclusionQueries();
	KYTY_CLASS_NO_COPY(OcclusionQueries);

	[[nodiscard]] bool Enabled() const { return m_pool != nullptr; }
	[[nodiscard]] bool IsOpen() const noexcept { return m_open > 0; }
	[[nodiscard]] bool Empty() const noexcept { return m_dumps.empty(); }
	[[nodiscard]] bool IntersectsPending(uint64_t vaddr, uint64_t size) const noexcept {
		if (m_dumps.empty() || size == 0) {
			return false;
		}
		const uint64_t end = size > UINT64_MAX - vaddr ? UINT64_MAX : vaddr + size;
		if (vaddr >= m_max_pending_end || end <= m_min_pending_addr) {
			return false;
		}
		return OcclusionDumpsIntersectRange(m_dumps, vaddr, size);
	}

	// In the draw's rendering: the query that counts its samples, or -1.
	[[nodiscard]] int32_t Begin(vk::CommandBuffer command) {
		return m_open == 0 ? -1 : BeginQuery(command);
	}
	void End(vk::CommandBuffer command, int32_t query) const {
		if (query >= 0) {
			command.endQuery(m_pool, static_cast<uint32_t>(query));
		}
	}

	// A PIXEL_PIPE_STAT_DUMP to address, after the draws recorded so far.
	void Dump(uint64_t address);
	// Harvests completed dumps and writes their counters.
	// When wait is true, blocks until all pending dumps finish on the GPU.
	void Publish(bool wait = true) {
		if (!m_dumps.empty()) {
			PublishDumps(wait);
		}
	}

private:
	struct PendingDump {
		uint64_t address;
		uint64_t tick;
		uint64_t queries;
		uint64_t uncounted;
	};

	int32_t BeginQuery(vk::CommandBuffer command);
	void    PublishDumps(bool wait);

	CommandScheduler&        m_scheduler;
	vk::Device               m_device;
	vk::QueryPool            m_pool;
	vk::QueryControlFlags    m_control;
	std::vector<PendingDump> m_dumps;
	std::vector<uint64_t>    m_results;
	uint64_t                 m_min_pending_addr = UINT64_MAX;
	uint64_t                 m_max_pending_end  = 0;
	uint32_t                 m_open             = 0;
	uint64_t                 m_begun     = 0;
	uint64_t                 m_read      = 0;
	uint64_t                 m_samples   = 0;
	uint64_t                 m_uncounted = 0;
};

} // namespace Libs::Graphics

#endif // EMULATOR_SRC_GRAPHICS_HOST_GPU_RENDERER_OCCLUSIONQUERIES_H_
