#include "common/common.h"
#include "common/pkg/pkgBlockCache.h"

#include <algorithm>
#include <thread>
#include <utility>

#if KYTY_PLATFORM == KYTY_PLATFORM_WINDOWS
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#include <unistd.h>
#endif

namespace Common::Pkg {

namespace {

constexpr unsigned kMaxDecodeConcurrency = 6;
constexpr size_t   kMinSharedBudgetBytes = 256u * 1024u * 1024u;
constexpr size_t   kMaxSharedBudgetBytes = 1024u * 1024u * 1024u;

uint64_t QueryHostTotalMemoryBytes() noexcept {
#if KYTY_PLATFORM == KYTY_PLATFORM_WINDOWS
	MEMORYSTATUSEX status {};
	status.dwLength = sizeof(status);
	if (GlobalMemoryStatusEx(&status) != 0) {
		return status.ullTotalPhys;
	}
	return 0;
#else
	const long pages     = sysconf(_SC_PHYS_PAGES);
	const long page_size = sysconf(_SC_PAGESIZE);
	if (pages > 0 && page_size > 0) {
		return static_cast<uint64_t>(pages) * static_cast<uint64_t>(page_size);
	}
	return 0;
#endif
}

} // namespace

PkgBlockCache::PkgBlockCache(size_t budgetBytes, unsigned maxConcurrentDecodes)
    : m_budgetBytes(budgetBytes),
      m_limiter(maxConcurrentDecodes == 0 ? DefaultDecodeConcurrency() : maxConcurrentDecodes) {}

PkgBlockCache::~PkgBlockCache() = default;

size_t PkgBlockCache::AdaptiveDefaultBudgetBytes() noexcept {
	const uint64_t total_ram = QueryHostTotalMemoryBytes();
	if (total_ram == 0) {
		return kDefaultBudgetBytes;
	}
	const uint64_t target = total_ram / 32u;
	return static_cast<size_t>(
	    std::clamp<uint64_t>(target, kMinSharedBudgetBytes, kMaxSharedBudgetBytes));
}

std::shared_ptr<PkgBlockCache> PkgBlockCache::Shared() {
	// Function-local static: initialised once, thread-safe, and outlives readers
	// (readers also hold a shared_ptr, so it cannot be destroyed under them).
	static std::shared_ptr<PkgBlockCache> cache =
	    std::make_shared<PkgBlockCache>(AdaptiveDefaultBudgetBytes());
	return cache;
}

unsigned PkgBlockCache::DefaultDecodeConcurrency() noexcept {
	const unsigned hw = std::thread::hardware_concurrency();
	if (hw == 0) {
		return 1;
	}
	return std::min(hw, kMaxDecodeConcurrency);
}

void PkgBlockCache::DecodeLimiter::Acquire() {
	std::unique_lock lock(m_mutex);
	m_cv.wait(lock, [this] { return m_active < m_limit; });
	++m_active;
}

void PkgBlockCache::DecodeLimiter::Release() {
	{
		std::lock_guard lock(m_mutex);
		--m_active;
	}
	m_cv.notify_one();
}

void PkgBlockCache::TouchLocked(Entry& entry, const PkgBlockKey& key) {
	m_lru.splice(m_lru.begin(), m_lru, entry.lru);
	entry.lru = m_lru.begin();
}

void PkgBlockCache::InsertLocked(const PkgBlockKey& key, Block data) {
	auto [it, inserted] = m_cache.try_emplace(key);
	if (!inserted) {
		// A key is decoded by exactly one caller at a time; this only happens if
		// Clear() raced with completion. Keep the resident block.
		TouchLocked(it->second, key);
		return;
	}
	it->second.data = std::move(data);
	try {
		m_lru.push_front(key);
	} catch (...) {
		// The new entry has no LRU node yet; remove it so a later hit cannot
		// touch an invalid iterator, then let the caller's fallback serve the
		// decoded block without caching it.
		m_cache.erase(it);
		throw;
	}
	it->second.lru = m_lru.begin();
	m_cacheBytes += it->second.data->size();

	while (m_cacheBytes > m_budgetBytes && !m_lru.empty()) {
		const PkgBlockKey victimKey = m_lru.back();
		m_lru.pop_back();
		const auto victim = m_cache.find(victimKey);
		if (victim == m_cache.end()) {
			continue;
		}
		m_cacheBytes -= victim->second.data->size();
		m_cache.erase(victim);
		++m_stats.evictions;
	}
}

PkgBlockCache::Lookup PkgBlockCache::GetOrDecode(const PkgBlockKey& key, const Decoder& decode) {
	// Phase 1: cache hit or join an in-flight decode. The cache lock is never
	// held while decoding or while waiting on the decode semaphore.
	{
		std::unique_lock lock(m_mutex);
		const auto       cached = m_cache.find(key);
		if (cached != m_cache.end()) {
			TouchLocked(cached->second, key);
			++m_stats.hits;
			return Lookup {cached->second.data, true, false, false};
		}

		++m_stats.misses;
		const auto inFlight = m_inFlight.find(key);
		if (inFlight != m_inFlight.end()) {
			auto state = inFlight->second;
			++m_stats.coalesced_waits;
			// No busy-wait: the first decoder signals done under this mutex.
			state->cv.wait(lock, [&state] { return state->done; });
			auto       error = state->error;
			auto       data  = state->data;
			lock.unlock();
			if (error) {
				std::rethrow_exception(error);
			}
			return Lookup {std::move(data), false, true, false};
		}

		// Claim this key. The shared_ptr keeps the state alive for waiters even
		// after the in-flight map entry is erased below.
		auto state = std::make_shared<InFlight>();
		m_inFlight.emplace(key, state);

		// Phase 2: decode with the cache lock released.
		lock.unlock();
		Block              data;
		std::exception_ptr error;
		try {
			Slot slot(m_limiter);
			data = decode();
		} catch (...) {
			error = std::current_exception();
		}

		// Phase 3: publish under the cache lock, then wake waiters.
		{
			std::lock_guard publishLock(m_mutex);
			if (!error) {
				if (!data) {
					data = std::make_shared<const std::vector<uint8_t>>();
				}
				++m_stats.decodes;
				m_stats.bytes_decoded += data->size();
				if (data->size() <= m_budgetBytes) {
					try {
						InsertLocked(key, data);
					} catch (...) {
						// Allocation failure while caching must not strand waiters:
						// serve this block and let the cache stay smaller.
					}
				}
			}
			state->data  = data;
			state->error = error;
			state->done  = true;
			m_inFlight.erase(key);
		}
		state->cv.notify_all();

		if (error) {
			std::rethrow_exception(error);
		}
		return Lookup {std::move(data), false, false, true};
	}
}

bool PkgBlockCache::IsResidentOrInFlight(const PkgBlockKey& key) const {
	std::lock_guard lock(m_mutex);
	return m_cache.find(key) != m_cache.end() || m_inFlight.find(key) != m_inFlight.end();
}

void PkgBlockCache::Clear() {
	std::lock_guard lock(m_mutex);
	m_cache.clear();
	m_lru.clear();
	m_cacheBytes = 0;
}

PkgBlockCache::Stats PkgBlockCache::Snapshot() const {
	std::lock_guard lock(m_mutex);
	Stats           copy = m_stats;
	return copy;
}

size_t PkgBlockCache::UsedBytes() const {
	std::lock_guard lock(m_mutex);
	return m_cacheBytes;
}

} // namespace Common::Pkg
