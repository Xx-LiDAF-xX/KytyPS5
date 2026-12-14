#include "common/pkg/pkgImageReader.h"

#include "common/pkg/packageError.h"
#include "common/pkg/packageSource.h"
#include "common/pkg/pkgDetect.h"

#include <algorithm>
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <utility>

namespace Common::Pkg {

namespace {

// Per-reader package identity for cache keys. Instance-scoped rather than
// content-derived, so two readers of the same package index the same blocks
// only when they deliberately share one PkgImageReader; base and update
// readers always have different ids.
std::atomic<uint64_t> g_nextPackageId {1};

uint64_t NextPackageId() {
	return g_nextPackageId.fetch_add(1, std::memory_order_relaxed);
}

bool StatsEnabled() {
	const char* value = std::getenv("KYTY_PKG_STATS");
	return value != nullptr && value[0] != '\0' && value[0] != '0';
}

} // namespace

PkgImageReader::PkgImageReader(std::unique_ptr<Ps5Package> package, PkgNodeTree tree,
                               Ps5Package::Tree loaded,
                               std::shared_ptr<PkgBlockCache> blockCache, uint64_t packageId)
    : m_package(std::move(package)), m_tree(std::move(tree)), m_image(loaded.image),
      m_blockCache(std::move(blockCache)), m_packageId(packageId) {
	if (!m_blockCache) {
		m_blockCache = PkgBlockCache::Shared();
	}
	m_evictionsAtOpen = m_blockCache->Snapshot().evictions;
	m_prefetchWorker  = std::thread([this] { PrefetchLoop(); });
}

PkgImageReader::~PkgImageReader() {
	{
		std::lock_guard lock(m_readAheadMutex);
		m_stopPrefetch = true;
		m_prefetchQueue.clear();
	}
	m_prefetchCv.notify_all();
	if (m_prefetchWorker.joinable()) {
		m_prefetchWorker.join();
	}
	if (StatsEnabled()) {
		PrintStats();
	}
}

void PkgImageReader::PrintStats() const {
	const auto cache = m_blockCache ? m_blockCache->Snapshot() : PkgBlockCache::Stats {};
	const uint64_t evictions = cache.evictions >= m_evictionsAtOpen
	                               ? cache.evictions - m_evictionsAtOpen
	                               : cache.evictions;
	std::fprintf(stdout,
	             "KYTY_PKG_STATS pkg_id=%llu hits=%llu misses=%llu decodes=%llu "
	             "coalesced_waits=%llu evictions=%llu bytes_decoded=%llu "
	             "readahead_blocks=%llu cache_hits=%llu cache_misses=%llu "
	             "cache_decodes=%llu cache_bytes=%zu cache_budget=%zu\n",
	             static_cast<unsigned long long>(m_packageId),
	             static_cast<unsigned long long>(m_stats.hits.load(std::memory_order_relaxed)),
	             static_cast<unsigned long long>(m_stats.misses.load(std::memory_order_relaxed)),
	             static_cast<unsigned long long>(m_stats.decodes.load(std::memory_order_relaxed)),
	             static_cast<unsigned long long>(m_stats.coalesced.load(std::memory_order_relaxed)),
	             static_cast<unsigned long long>(evictions),
	             static_cast<unsigned long long>(
	                 m_stats.bytesDecoded.load(std::memory_order_relaxed)),
	             static_cast<unsigned long long>(m_stats.readAhead.load(std::memory_order_relaxed)),
	             static_cast<unsigned long long>(cache.hits),
	             static_cast<unsigned long long>(cache.misses),
	             static_cast<unsigned long long>(cache.decodes),
	             m_blockCache ? m_blockCache->UsedBytes() : size_t {0},
	             m_blockCache ? m_blockCache->BudgetBytes() : size_t {0});
	std::fflush(stdout);
}

std::shared_ptr<const std::vector<uint8_t>> PkgImageReader::GetBlockWithPayload(
    size_t index, std::span<const uint8_t> preloadedPayload, bool hasPreloaded, bool readAhead) {
	// The decoder runs only when the shared cache misses; a fresh BlockReader is
	// created per decode so concurrent decodes of different blocks never share
	// scratch state. The cache bounds how many of these run at once.
	const PkgBlockKey key {m_packageId, static_cast<uint64_t>(index)};
	auto lookup = m_blockCache->GetOrDecode(
	    key, [this, index, preloadedPayload, hasPreloaded]() -> PkgBlockCache::Block {
		    auto data = std::make_shared<std::vector<uint8_t>>(m_image->GetBlock(index).uncompressed);
		    if (!data->empty()) {
			    if (hasPreloaded) {
				    m_image->DecodeBlockFromPayload(index, preloadedPayload, *data);
			    } else {
				    auto reader = m_image->CreateReader();
				    reader.DecodeBlock(index, *data);
			    }
		    }
		    return data;
	    });

	if (lookup.hit) {
		m_stats.hits.fetch_add(1, std::memory_order_relaxed);
	} else {
		m_stats.misses.fetch_add(1, std::memory_order_relaxed);
	}
	if (lookup.coalesced) {
		m_stats.coalesced.fetch_add(1, std::memory_order_relaxed);
	}
	if (lookup.decoded) {
		m_stats.decodes.fetch_add(1, std::memory_order_relaxed);
		if (lookup.data) {
			m_stats.bytesDecoded.fetch_add(lookup.data->size(), std::memory_order_relaxed);
		}
	}
	if (readAhead) {
		m_stats.readAhead.fetch_add(1, std::memory_order_relaxed);
	}
	return std::move(lookup.data);
}

std::shared_ptr<const std::vector<uint8_t>> PkgImageReader::GetBlock(size_t index, bool readAhead) {
	return GetBlockWithPayload(index, {}, false, readAhead);
}

void PkgImageReader::SchedulePrefetch(PrefetchItem item) {
	const PkgBlockKey key {m_packageId, static_cast<uint64_t>(item.index)};
	if (m_blockCache && m_blockCache->IsResidentOrInFlight(key)) {
		return;
	}
	{
		std::lock_guard lock(m_readAheadMutex);
		if (m_stopPrefetch) {
			return;
		}
		for (auto& existing: m_prefetchQueue) {
			if (existing.index == item.index) {
				if (!existing.rawBuffer && item.rawBuffer) {
					existing = std::move(item);
				}
				return;
			}
		}
		constexpr size_t kMaxQueuedPrefetches = 8;
		if (m_prefetchQueue.size() >= kMaxQueuedPrefetches) {
			m_prefetchQueue.pop_front();
		}
		m_prefetchQueue.push_back(std::move(item));
	}
	m_prefetchCv.notify_one();
}

void PkgImageReader::PrefetchLoop() {
	for (;;) {
		PrefetchItem item;
		{
			std::unique_lock lock(m_readAheadMutex);
			m_prefetchCv.wait(lock, [this] { return m_stopPrefetch || !m_prefetchQueue.empty(); });
			if (m_stopPrefetch) {
				return;
			}
			item = std::move(m_prefetchQueue.front());
			m_prefetchQueue.pop_front();
		}
		// Preloaded slices require zero disk I/O and can decode immediately in RAM;
		// disk-backed speculative prefetch yields when multiple demand reads compete.
		if (!item.rawBuffer && m_activeDemandReads.load(std::memory_order_relaxed) >= 2u) {
			continue;
		}
		const PkgBlockKey key {m_packageId, static_cast<uint64_t>(item.index)};
		if (m_blockCache && m_blockCache->IsResidentOrInFlight(key)) {
			continue;
		}
		try {
			if (item.rawBuffer) {
				(void)GetBlockWithPayload(
				    item.index,
				    std::span<const uint8_t>(item.rawBuffer->data() + item.sliceOffset,
				                             item.sliceSize),
				    true, true);
			} else {
				(void)GetBlock(item.index, true);
			}
		} catch (...) {
		}
	}
}

std::shared_ptr<PkgImageReader> PkgImageReader::Open(std::unique_ptr<Ps5Package> package,
                                                     std::string* error,
                                                     std::shared_ptr<PkgBlockCache> blockCache) {
	if (!package) {
		if (error) {
			*error = "No PS5 package to mount.";
		}
		return nullptr;
	}
	Ps5Package::Tree loaded;
	try {
		loaded = package->LoadTree();
	} catch (const PkgException& e) {
		if (error) {
			*error = e.what();
		}
		return nullptr;
	}
	// Build tree: CNT sce_sys first, then inner files win on clash.
	std::vector<PkgFileEntry> entries;
	entries.reserve(package->Cnt().files.size() + loaded.files.size());
	for (const auto& meta: package->Cnt().files) {
		PkgFileEntry entry;
		entry.components.push_back("sce_sys");
		// Split CNT name on '/' (names are relative, no leading slash).
		size_t start = 0;
		for (size_t i = 0; i <= meta.name.size(); ++i) {
			if (i == meta.name.size() || meta.name[i] == '/') {
				if (i > start) {
					entry.components.push_back(meta.name.substr(start, i - start));
				}
				start = i + 1;
			}
		}
		entry.kind = NodeKind::CntFile;
		entry.size = meta.bytes.size();
		entry.bytes = meta.bytes;
		entries.push_back(std::move(entry));
	}
	for (const auto& file: loaded.files) {
		PkgFileEntry entry;
		entry.components = file.components;
		entry.kind = NodeKind::PfsFile;
		entry.size = static_cast<uint64_t>(file.size);
		entry.logical = static_cast<uint64_t>(file.logical);
		entries.push_back(std::move(entry));
	}
	PkgNodeTree tree;
	try {
		tree = PkgNodeTree::Build(entries);
	} catch (const PkgException& e) {
		if (error) {
			*error = e.what();
		}
		return nullptr;
	}
	auto cache = blockCache ? std::move(blockCache) : PkgBlockCache::Shared();
	return std::shared_ptr<PkgImageReader>(new PkgImageReader(std::move(package), std::move(tree),
	                                                          loaded, std::move(cache),
	                                                          NextPackageId()));
}

const std::string& PkgImageReader::ContentId() const {
	return m_package->ContentId();
}

std::shared_ptr<ArchiveReader> PkgImageReader::OpenArchivePath(
    const std::filesystem::path& path) {
	if (ProbePkgKind(path) != PkgKind::Ps5) {
		// PS4 packages and non-packages are not mountable directly.
		// Return nullptr so callers report a clear diagnostic.
		return nullptr;
	}
	std::shared_ptr<PackageSource> source;
	try {
		source = PackageSource::Open(path, nullptr);
	} catch (const PkgException&) {
		return nullptr;
	}
	std::unique_ptr<Ps5Package> package;
	try {
		package = Ps5Package::Open(std::move(source));
	} catch (const PkgException&) {
		return nullptr;
	}
	std::string error;
	auto reader = PkgImageReader::Open(std::move(package), &error);
	// A package whose metadata tail needs Kraken cannot be listed yet;
	// Open returns nullptr and the caller reports unsupported compression.
	return reader;
}

std::optional<ArchiveReader::Entry> PkgImageReader::Find(std::string_view member) {
	const uint64_t node = m_tree.LookUp(member);
	if (node == PkgNodeTree::InvalidNode) {
		return {};
	}
	return Entry {node, m_tree.Size(node), m_tree.IsFile(node)};
}

std::vector<File::DirEntry> PkgImageReader::List(std::string_view member) {
	const uint64_t node = m_tree.LookUp(member);
	if (!m_tree.IsDirectory(node)) {
		return {};
	}
	std::vector<File::DirEntry> result;
	for (const auto& entry: m_tree.List(node)) {
		result.push_back({entry.name, entry.kind != NodeKind::Directory});
	}
	return result;
}

uint64_t PkgImageReader::Read(uint64_t id, uint64_t offset, uint32_t size, void* data) {
	ClearError();
	if (data == nullptr || size == 0 || !m_tree.IsFile(id)) {
		return 0;
	}
	const uint64_t fileSize = m_tree.Size(id);
	if (offset >= fileSize) {
		return 0;
	}
	const uint64_t count = std::min<uint64_t>(size, fileSize - offset);
	auto* out = static_cast<uint8_t*>(data);
	if (m_tree.Kind(id) == NodeKind::CntFile) {
		const auto& bytes = m_tree.Bytes(id);
		uint64_t available =
		    offset < bytes.size() ? bytes.size() - static_cast<size_t>(offset) : 0;
		uint64_t copied = std::min(count, available);
		if (copied != 0) {
			std::memcpy(out, bytes.data() + static_cast<size_t>(offset),
			            static_cast<size_t>(copied));
		}
		if (copied < count) {
			SetError("PKG CNT file size mismatch.");
		}
		return count;
	}
	// PFS file: serve decoded blocks from the shared cache and read ahead when
	// the caller is streaming forward through the file.
	const int64_t begin = static_cast<int64_t>(m_tree.Logical(id) + offset);
	const int64_t fileEnd = static_cast<int64_t>(m_tree.Logical(id) + fileSize);
	const int64_t end = begin + static_cast<int64_t>(count);
	uint64_t done = 0;
	int64_t position = begin;
	struct ScopedDemandRead {
		std::atomic<uint32_t>& counter;
		explicit ScopedDemandRead(std::atomic<uint32_t>& c): counter(c) {
			counter.fetch_add(1, std::memory_order_relaxed);
		}
		~ScopedDemandRead() { counter.fetch_sub(1, std::memory_order_relaxed); }
	};

	try {
		bool sequential = false;
		{
			std::lock_guard lock(m_readAheadMutex);
			auto            it = m_cursors.find(id);
			sequential = (it != m_cursors.end() && it->second == static_cast<uint64_t>(begin)) ||
			             (offset == 0 && count >= 64u * 1024u);
			m_cursors[id] = static_cast<uint64_t>(end);
		}

		{
			ScopedDemandRead active(m_activeDemandReads);
			const size_t firstBlock = m_image->FindBlock(begin);
			const size_t lastBlock  = m_image->FindBlock(end - 1);

			// Optionally extend a sequential read with up to 4 contiguous read-ahead blocks
			// piggybacked onto the same physical transfer, avoiding extra seeks on external HDDs.
			size_t aheadEndBlock = lastBlock;
			if (sequential && end < fileEnd &&
			    m_activeDemandReads.load(std::memory_order_relaxed) <= 2u) {
				constexpr size_t kOpportunisticAheadBlocks = 4;
				int64_t aheadPos = m_image->GetBlock(lastBlock).logical +
				                   m_image->GetBlock(lastBlock).uncompressed;
				size_t added = 0;
				while (added < kOpportunisticAheadBlocks && aheadPos < fileEnd) {
					const size_t nextIdx = m_image->FindBlock(aheadPos);
					if (nextIdx != aheadEndBlock + 1) {
						break;
					}
					aheadEndBlock = nextIdx;
					aheadPos      = m_image->GetBlock(nextIdx).logical +
					                m_image->GetBlock(nextIdx).uncompressed;
					++added;
				}
			}

			// Group uncached non-sparse blocks in [firstBlock..aheadEndBlock] into contiguous
			// on-disk runs so multi-block demand reads and piggybacked read-ahead complete in
			// one physical OS transfer.
			struct Run {
				int64_t             onDiskStart = 0;
				int64_t             onDiskEnd   = 0;
				bool                hasDemand   = false;
				std::vector<size_t> blocks;
			};
			std::vector<Run> runs;
			constexpr int64_t kMaxGapBytes       = 32 * 1024;
			constexpr int64_t kMaxBulkReadBytes  = 4 * 1024 * 1024;
			bool              addedSpecOnlyRun   = false;
			for (size_t b = firstBlock; b <= aheadEndBlock; ++b) {
				const PkgBlockKey key {m_packageId, static_cast<uint64_t>(b)};
				if (m_blockCache && m_blockCache->IsResidentOrInFlight(key)) {
					continue;
				}
				const auto& blk = m_image->GetBlock(b);
				if (blk.compressed == 0) {
					continue;
				}
				const bool    isDemand = b <= lastBlock;
				const int64_t blkStart = blk.onDisk;
				const int64_t blkEnd   = blk.onDisk + static_cast<int64_t>(blk.compressed);
				if (!runs.empty()) {
					auto& prev = runs.back();
					if (blkStart >= prev.onDiskEnd && (blkStart - prev.onDiskEnd) <= kMaxGapBytes &&
					    (blkEnd - prev.onDiskStart) <= kMaxBulkReadBytes) {
						prev.onDiskEnd = blkEnd;
						prev.hasDemand = prev.hasDemand || isDemand;
						prev.blocks.push_back(b);
						continue;
					}
				}
				if (!isDemand) {
					if (addedSpecOnlyRun) {
						break;
					}
					addedSpecOnlyRun = true;
				}
				Run run;
				run.onDiskStart = blkStart;
				run.onDiskEnd   = blkEnd;
				run.hasDemand   = isDemand;
				run.blocks.push_back(b);
				runs.push_back(std::move(run));
			}

			std::unordered_map<size_t, std::shared_ptr<const std::vector<uint8_t>>> predecoded;
			for (const auto& run: runs) {
				if (run.blocks.empty()) {
					continue;
				}
				const uint64_t spanSize = static_cast<uint64_t>(run.onDiskEnd - run.onDiskStart);
				auto rawBuf = std::make_shared<std::vector<uint8_t>>(static_cast<size_t>(spanSize));
				try {
					m_image->ReadRawAt(rawBuf->data(), spanSize, run.onDiskStart);
				} catch (...) {
					if (run.hasDemand) {
						throw;
					}
					continue;
				}
				for (const size_t b: run.blocks) {
					const auto&  blk         = m_image->GetBlock(b);
					const size_t sliceOffset = static_cast<size_t>(blk.onDisk - run.onDiskStart);
					if (b <= lastBlock) {
						predecoded[b] = GetBlockWithPayload(
						    b, std::span<const uint8_t>(rawBuf->data() + sliceOffset, blk.compressed),
						    true, false);
					} else {
						SchedulePrefetch(PrefetchItem {b, rawBuf, sliceOffset, blk.compressed});
					}
				}
			}

			while (position < end) {
				const size_t   index  = m_image->FindBlock(position);
				const auto&    block  = m_image->GetBlock(index);
				const int64_t  within = position - block.logical;
				const uint64_t length = std::min<uint64_t>(
				    static_cast<uint64_t>(block.uncompressed - within),
				    static_cast<uint64_t>(end - position));
				auto it      = predecoded.find(index);
				auto decoded = it != predecoded.end() ? it->second : GetBlock(index);
				std::memcpy(out + done, decoded->data() + within, static_cast<size_t>(length));
				done += length;
				position += static_cast<int64_t>(length);
			}
		}
	} catch (const PkgException& e) {
		SetError(e.what());
		return done;
	} catch (const std::exception& e) {
		SetError(e.what());
		return done;
	}
	if (done != count) {
		SetError("PKG inner image returned fewer bytes than asked for.");
	}
	return done;
}

} // namespace Common::Pkg
