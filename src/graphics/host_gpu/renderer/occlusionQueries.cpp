#include "graphics/host_gpu/renderer/occlusionQueries.h"

#include "graphics/host_gpu/graphicContext.h"
#include "graphics/host_gpu/renderer/commandScheduler.h"
#include "graphics/host_gpu/renderer/renderContext.h"

#include <algorithm>

namespace Libs::Graphics {

namespace {

void ExtendPendingBounds(uint64_t address, uint64_t& min_addr, uint64_t& max_end) noexcept {
	const uint64_t base = address & ~uint64_t {8};
	const uint64_t end =
	    base > UINT64_MAX - OCCLUSION_QUERY_DUMP_BYTES ? UINT64_MAX : base + OCCLUSION_QUERY_DUMP_BYTES;
	min_addr = std::min(min_addr, base);
	max_end  = std::max(max_end, end);
}

} // namespace

// Queries no dump has read yet; past them a draw counts one sample.
constexpr uint32_t QUERY_COUNT = 16384;

OcclusionQueries::OcclusionQueries(GraphicContext& graphics, CommandScheduler& scheduler)
    : m_scheduler(scheduler) {
	if (!graphics.occlusion_queries_enabled) {
		return;
	}
	m_device = graphics.device;
	const vk::QueryPoolCreateInfo info {.queryType  = vk::QueryType::eOcclusion,
	                                    .queryCount = QUERY_COUNT};
	RequireVulkanSuccess(m_device.createQueryPool(&info, nullptr, &m_pool), "vkCreateQueryPool");
	m_device.resetQueryPool(m_pool, 0, QUERY_COUNT);
	m_results.resize(QUERY_COUNT);
	if (graphics.occlusion_query_precise_enabled) {
		m_control = vk::QueryControlFlagBits::ePrecise;
	}
}

OcclusionQueries::~OcclusionQueries() {
	if (m_pool) {
		m_device.destroyQueryPool(m_pool, nullptr);
	}
}

int32_t OcclusionQueries::BeginQuery(vk::CommandBuffer command) {
	if (m_begun - m_read == QUERY_COUNT) {
		m_uncounted++;
		return -1;
	}
	const auto query = static_cast<uint32_t>(m_begun++ % QUERY_COUNT);
	command.beginQuery(m_pool, query, m_control);
	return static_cast<int32_t>(query);
}

void OcclusionQueries::Dump(uint64_t address) {
	if (address == 0) {
		return;
	}
	// Begins dump to the results, ends 8 bytes into them.
	if ((address & 8u) == 0) {
		m_open++;
	} else if (m_open != 0) {
		m_open--;
	}
	if (m_begun - m_read >= QUERY_COUNT - 512) {
		Publish(true);
	}
	m_dumps.push_back({address, m_scheduler.CurrentTick(), m_begun, m_uncounted});
	ExtendPendingBounds(address, m_min_pending_addr, m_max_pending_end);
}

void OcclusionQueries::PublishDumps(bool wait) {
	if (m_dumps.empty()) {
		return;
	}

	size_t ready_count = 0;
	if (wait) {
		if (m_dumps.back().tick == m_scheduler.CurrentTick() && !m_scheduler.Active()) {
			const uint64_t submitted =
			    m_scheduler.CurrentTick() > 0 ? m_scheduler.CurrentTick() - 1 : 0;
			while (ready_count < m_dumps.size() && m_dumps[ready_count].tick <= submitted) {
				++ready_count;
			}
			if (ready_count == 0) {
				return;
			}
			if (m_dumps[ready_count - 1].queries != m_read) {
				m_scheduler.Wait(m_dumps[ready_count - 1].tick);
			}
		} else {
			ready_count = m_dumps.size();
			if (m_dumps.back().queries != m_read) {
				m_scheduler.Wait(m_dumps.back().tick);
			}
		}
	} else {
		ready_count = CountPublishableOcclusionDumps(
		    m_dumps, [this](uint64_t tick) { return m_scheduler.IsFree(tick); });
		if (ready_count == 0) {
			return;
		}
	}

	const auto last = m_dumps[ready_count - 1].queries;
	if (last != m_read) {
		// The unread queries wrap around the pool at most once.
		for (uint64_t read = m_read; read < last;) {
			const auto first = static_cast<uint32_t>(read % QUERY_COUNT);
			const auto count =
			    static_cast<uint32_t>(std::min<uint64_t>(last - read, QUERY_COUNT - first));
			RequireVulkanSuccess(
			    m_device.getQueryPoolResults(m_pool, first, count, count * sizeof(uint64_t),
				                             m_results.data() + first, sizeof(uint64_t),
				                             vk::QueryResultFlagBits::e64),
			    "vkGetQueryPoolResults");
			m_device.resetQueryPool(m_pool, first, count);
			read += count;
		}
	}
	auto& context = m_scheduler.Context();
	auto& buffers = context.GetBufferCache();
	for (size_t i = 0; i < ready_count; ++i) {
		const auto& dump = m_dumps[i];
		for (; m_read < dump.queries; m_read++) {
			m_samples += m_results[m_read % QUERY_COUNT];
		}
		const uint64_t base = dump.address & ~uint64_t {8};
		if (buffers.IsRegionRegistered(base, OCCLUSION_QUERY_DUMP_BYTES)) {
			(void)context.InvalidateMemory(base, OCCLUSION_QUERY_DUMP_BYTES);
		}
		WriteZPassCounters(reinterpret_cast<volatile uint64_t*>(dump.address),
		                   m_samples + dump.uncounted, (dump.address & 8u) == 0);
	}
	buffers.EndDrawWindow();
	m_min_pending_addr = UINT64_MAX;
	m_max_pending_end  = 0;
	if (ready_count == m_dumps.size()) {
		m_dumps.clear();
	} else {
		m_dumps.erase(m_dumps.begin(), m_dumps.begin() + ready_count);
		for (const auto& dump: m_dumps) {
			ExtendPendingBounds(dump.address, m_min_pending_addr, m_max_pending_end);
		}
	}
}

} // namespace Libs::Graphics
