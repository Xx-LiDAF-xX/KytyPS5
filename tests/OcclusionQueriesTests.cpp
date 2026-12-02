#include "graphics/host_gpu/renderer/occlusionQueries.h"

#include <array>
#include <cstdio>
#include <cstdlib>

namespace {
using namespace Libs::Graphics;

#define CHECK(condition)                                                                           \
	do {                                                                                           \
		if (!(condition)) {                                                                        \
			std::fprintf(stderr, "OcclusionQueriesTests:%d: %s\n", __LINE__, #condition);          \
			std::abort();                                                                          \
		}                                                                                          \
	} while (false)

using Results = std::array<uint64_t, OCCLUSION_QUERY_DBS * 2>;

// The samples a query passed, as ZPass predication sums them; -1 before every counter is written.
int64_t Passed(const Results& results) {
	int64_t samples = 0;
	for (uint32_t db = 0; db < OCCLUSION_QUERY_DBS; db++) {
		const auto begin = results[db * 2];
		const auto end   = results[db * 2 + 1];
		if ((begin & end & OCCLUSION_QUERY_READY) == 0) {
			return -1;
		}
		samples += static_cast<int64_t>(end - begin);
	}
	return samples;
}

void TestCounters() {
	Results results {};
	WriteZPassCounters(results.data(), 100, true);
	CHECK(Passed(results) == -1);
	WriteZPassCounters(results.data() + 1, 100, false);
	CHECK(Passed(results) == 0);
	WriteZPassCounters(results.data() + 1, 142, false);
	CHECK(Passed(results) == 42);
	CHECK(results[0] == (OCCLUSION_QUERY_READY | 100) && results[30] == OCCLUSION_QUERY_READY);

	// A begin clears the end a previous query wrote late, so the query is not ready until its own.
	WriteZPassCounters(results.data(), 142, true);
	CHECK(Passed(results) == -1);
	for (uint32_t db = 0; db < OCCLUSION_QUERY_DBS; db++) {
		CHECK((results[db * 2] & OCCLUSION_QUERY_READY) != 0);
		CHECK(results[db * 2 + 1] == 0);
	}
	WriteZPassCounters(results.data() + 1, 150, false);
	CHECK(Passed(results) == 8);
	for (uint32_t db = 0; db < OCCLUSION_QUERY_DBS; db++) {
		CHECK((results[db * 2 + 1] & OCCLUSION_QUERY_READY) != 0);
		CHECK((db == 0 ? (results[db * 2 + 1] & ~OCCLUSION_QUERY_READY) == 150
		               : (results[db * 2 + 1] & ~OCCLUSION_QUERY_READY) == 0));
	}
}

struct FakeDump {
	uint64_t address = 0;
	uint64_t tick    = 0;
};

void TestOverlappingPublishablePrefix() {
	const std::array<FakeDump, 4> dumps {{
	    {.address = 0x1000u, .tick = 1},
	    {.address = 0x2000u, .tick = 1},
	    {.address = 0x1008u, .tick = 1},
	    {.address = 0x2008u, .tick = 2},
	}};

	// While Q1's End (tick 2) is in flight, retiring End Q0 would also retire Begin Q1.
	CHECK(CountPublishableOcclusionDumps(dumps, [](uint64_t tick) { return tick <= 1; }) == 0);
	CHECK(CountPublishableOcclusionDumps(dumps, [](uint64_t tick) { return tick <= 2; }) == 4);

	const std::array<FakeDump, 3> trailing_begin {{
	    {.address = 0x3000u, .tick = 3},
	    {.address = 0x3008u, .tick = 3},
	    {.address = 0x4000u, .tick = 3},
	}};
	CHECK(CountPublishableOcclusionDumps(
	          trailing_begin, [](uint64_t tick) { return tick <= 3; }) == 2);
}

void TestPendingRangeIntersection() {
	const std::array<FakeDump, 0> empty {};
	CHECK(!OcclusionDumpsIntersectRange(empty, 0x1000u, 256u));

	const std::array<FakeDump, 3> dumps {{
	    {.address = 0x1000u, .tick = 1},
	    {.address = 0x1008u, .tick = 1},
	    {.address = 0x4008u, .tick = 2},
	}};
	CHECK(!OcclusionDumpsIntersectRange(dumps, 0x1000u, 0u));
	CHECK(!OcclusionDumpsIntersectRange(dumps, 0x0f00u, 0x100u));
	CHECK(OcclusionDumpsIntersectRange(dumps, 0x0f00u, 0x101u));
	CHECK(OcclusionDumpsIntersectRange(dumps, 0x1008u, 8u));
	CHECK(OcclusionDumpsIntersectRange(dumps, 0x10f8u, 8u));
	CHECK(!OcclusionDumpsIntersectRange(dumps, 0x1100u, 0x100u));
	CHECK(!OcclusionDumpsIntersectRange(dumps, 0x2000u, 0x2000u));
	CHECK(OcclusionDumpsIntersectRange(dumps, 0x40f0u, 0x10u));
	CHECK(!OcclusionDumpsIntersectRange(dumps, 0x4100u, 0x100u));

	const std::array<FakeDump, 1> near_max {{
	    {.address = UINT64_MAX - 0x40u, .tick = 3},
	}};
	CHECK(OcclusionDumpsIntersectRange(near_max, UINT64_MAX - 16u, 64u));
	CHECK(!OcclusionDumpsIntersectRange(dumps, UINT64_MAX - 16u, 64u));
}
} // namespace

int main() {
	TestCounters();
	TestOverlappingPublishablePrefix();
	TestPendingRangeIntersection();
	std::puts("Occlusion query tests passed");
}
