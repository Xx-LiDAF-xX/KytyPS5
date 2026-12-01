#ifndef EMULATOR_SRC_GRAPHICS_HOST_GPU_RENDERER_PIPELINECACHE_H_
#define EMULATOR_SRC_GRAPHICS_HOST_GPU_RENDERER_PIPELINECACHE_H_

#include "common/abi.h"
#include "common/assert.h"
#include "common/common.h"
#include "common/file.h"
#include "common/uniqueFunction.h"
#include "graphics/host_gpu/renderer/colorRenderTarget.h"
#include "graphics/host_gpu/renderer/depthRenderTarget.h"
#include "graphics/host_gpu/renderer/renderTarget.h"
#include "graphics/host_gpu/vulkanCommon.h"
#include "graphics/shader/recompiler/ir/passes/ResourceMaterialization.h"
#include "graphics/shader/rectListShader.h"
#include "graphics/shader/shader.h"

#include <array>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstddef>
#include <deque>
#include <filesystem>
#include <memory>
#include <mutex>
#include <queue>
#include <span>
#include <thread>
#include <type_traits>
#include <unordered_map>
#include <vector>

namespace Libs::Graphics {

struct GraphicContext;
struct ShaderParams;
class CommandBuffer;
class CommandScheduler;

namespace ShaderRecompiler {
struct CompileOptions;
struct ShaderSource;
struct TranslateResult;
} // namespace ShaderRecompiler

namespace ShaderRecompiler::IR {
class ImageHeapSource;
} // namespace ShaderRecompiler::IR

namespace ShaderRecompiler::Spirv {
struct Profile;
} // namespace ShaderRecompiler::Spirv

#pragma pack(push, 1)

struct PipelineStaticParameters {
	bool                       negative_one_to_one      = false;
	bool                       depth_clip_enable        = true;
	vk::PrimitiveTopology      topology                 = vk::PrimitiveTopology::ePointList;
	// 0 without tessellation, 3 for a rectangle list, else the input control points.
	uint32_t                   patch_control_points     = 0;
	bool                       primitive_restart_enable = false;
	uint32_t                   samples                  = 1;
	bool                       sample_shading_enable    = false;
	bool                       alpha_to_coverage_enable = false;
	uint32_t                   color_mask[RENDER_COLOR_ATTACHMENTS_MAX]           = {};
	bool                       provoking_vtx_last                                 = false;
	vk::PolygonMode            polygon_mode                                       = vk::PolygonMode::eFill;
	uint8_t                    color_srcblend[RENDER_COLOR_ATTACHMENTS_MAX]       = {};
	uint8_t                    color_comb_fcn[RENDER_COLOR_ATTACHMENTS_MAX]       = {};
	uint8_t                    color_destblend[RENDER_COLOR_ATTACHMENTS_MAX]      = {};
	uint8_t                    alpha_srcblend[RENDER_COLOR_ATTACHMENTS_MAX]       = {};
	uint8_t                    alpha_comb_fcn[RENDER_COLOR_ATTACHMENTS_MAX]       = {};
	uint8_t                    alpha_destblend[RENDER_COLOR_ATTACHMENTS_MAX]      = {};
	bool                       separate_alpha_blend[RENDER_COLOR_ATTACHMENTS_MAX] = {};
	bool                       blend_enable[RENDER_COLOR_ATTACHMENTS_MAX]         = {};
};

struct PipelineRenderingState {
	std::array<vk::Format, RENDER_COLOR_ATTACHMENTS_MAX> color_formats {};
	vk::Format                                           depth_format   = vk::Format::eUndefined;
	vk::Format                                           stencil_format = vk::Format::eUndefined;
	uint32_t                                             color_count    = 0;
};

struct PipelineVertexInputState {
	struct Binding {
		uint32_t stride   = 0;
		uint8_t  instance = 0;
	};
	struct Attribute {
		uint32_t offset  = 0;
		uint8_t  binding = 0;
		uint8_t  format  = 0; // Guest buffer format.
	};

	std::array<Binding, ShaderVertexInputInfo::RES_MAX>   bindings {};
	std::array<Attribute, ShaderVertexInputInfo::RES_MAX> attributes {};
	uint8_t                                               binding_count   = 0;
	uint8_t                                               attribute_count = 0;
};

// Everything a graphics pipeline is made of besides the stage modules its ids name. Aligned so
// that rendering.color_formats can be passed to Vulkan.
struct alignas(4) GraphicsPipelineKey {
	// VS, LS or mesh; HS; TES; PS. 0 marks an absent stage.
	std::array<uint64_t, 4>  stage_ids {};
	PipelineRenderingState   rendering;
	PipelineVertexInputState vertex_input;
	PipelineStaticParameters static_params;

	bool operator==(const GraphicsPipelineKey& other) const;
};

struct PreRasterLibraryKey {
	std::array<uint64_t, 3> stage_ids {};
	uint64_t                layout_hash              = 0;
	uint64_t                rect_params_hash         = 0;
	uint32_t                patch_control_points     = 0;
	uint32_t                samples                  = 1;
	vk::PolygonMode         polygon_mode             = vk::PolygonMode::eFill;
	bool                    negative_one_to_one      = false;
	bool                    depth_clip_enable        = false;
	bool                    rect_list                = false;
	bool                    has_task_module          = false;
	bool                    provoking_vtx_last       = false;
	bool                    sample_shading_enable    = false;
	bool                    alpha_to_coverage_enable = false;
	uint8_t                 pad                      = 0;

	bool operator==(const PreRasterLibraryKey& other) const {
		return std::memcmp(this, &other, sizeof(*this)) == 0;
	}
};

struct FragmentLibraryKey {
	uint64_t stage_id                 = 0;
	uint64_t layout_hash              = 0;
	uint32_t samples                  = 1;
	bool     sample_shading_enable    = false;
	bool     alpha_to_coverage_enable = false;
	bool     use_depth                = false;
	uint8_t  pad                      = 0;

	bool operator==(const FragmentLibraryKey& other) const {
		return std::memcmp(this, &other, sizeof(*this)) == 0;
	}
};

struct VertexInputLibraryKey {
	PipelineVertexInputState                                vertex_input {};
	std::array<vk::Format, ShaderVertexInputInfo::RES_MAX>  attribute_formats {};
	vk::PrimitiveTopology                                   topology                 = vk::PrimitiveTopology::ePointList;
	bool                                                    primitive_restart_enable = false;
	uint8_t                                                 pad[3]                   = {};

	bool operator==(const VertexInputLibraryKey& other) const {
		return std::memcmp(this, &other, sizeof(*this)) == 0;
	}
};

struct FragmentOutputLibraryKey {
	PipelineRenderingState   rendering {};
	uint32_t                 samples = 1;
	uint32_t                 color_mask[RENDER_COLOR_ATTACHMENTS_MAX]           = {};
	uint8_t                  color_srcblend[RENDER_COLOR_ATTACHMENTS_MAX]       = {};
	uint8_t                  color_comb_fcn[RENDER_COLOR_ATTACHMENTS_MAX]       = {};
	uint8_t                  color_destblend[RENDER_COLOR_ATTACHMENTS_MAX]      = {};
	uint8_t                  alpha_srcblend[RENDER_COLOR_ATTACHMENTS_MAX]       = {};
	uint8_t                  alpha_comb_fcn[RENDER_COLOR_ATTACHMENTS_MAX]       = {};
	uint8_t                  alpha_destblend[RENDER_COLOR_ATTACHMENTS_MAX]      = {};
	bool                     separate_alpha_blend[RENDER_COLOR_ATTACHMENTS_MAX] = {};
	bool                     blend_enable[RENDER_COLOR_ATTACHMENTS_MAX]         = {};
	bool                     sample_shading_enable                              = false;
	bool                     alpha_to_coverage_enable                           = false;

	bool operator==(const FragmentOutputLibraryKey& other) const {
		return std::memcmp(this, &other, sizeof(*this)) == 0;
	}
};

#pragma pack(pop)

// Keys are compared and hashed as bytes.
static_assert(std::has_unique_object_representations_v<GraphicsPipelineKey>);
static_assert(std::has_unique_object_representations_v<PreRasterLibraryKey>);
static_assert(std::has_unique_object_representations_v<FragmentLibraryKey>);
static_assert(std::has_unique_object_representations_v<VertexInputLibraryKey>);
static_assert(std::has_unique_object_representations_v<FragmentOutputLibraryKey>);

struct PreRasterLibraryKeyHash {
	std::size_t operator()(const PreRasterLibraryKey& key) const;
};

struct FragmentLibraryKeyHash {
	std::size_t operator()(const FragmentLibraryKey& key) const;
};

struct VertexInputLibraryKeyHash {
	std::size_t operator()(const VertexInputLibraryKey& key) const;
};

struct FragmentOutputLibraryKeyHash {
	std::size_t operator()(const FragmentOutputLibraryKey& key) const;
};

struct PipelineLibraryCache {
	std::unordered_map<PreRasterLibraryKey, vk::Pipeline, PreRasterLibraryKeyHash>& pre_raster;
	std::unordered_map<FragmentLibraryKey, vk::Pipeline, FragmentLibraryKeyHash>&   fragment;
	std::unordered_map<VertexInputLibraryKey, vk::Pipeline, VertexInputLibraryKeyHash>& vertex_input;
	std::unordered_map<FragmentOutputLibraryKey, vk::Pipeline, FragmentOutputLibraryKeyHash>& fragment_output;
	vk::ShaderModule& null_fragment_module;
	std::unordered_map<uint64_t, std::pair<vk::ShaderModule, vk::ShaderModule>>& rect_shaders;
	std::mutex& library_link_mutex;
};

// A compiled stage with what pipeline creation needs from it besides the key.
struct ShaderModule {
	uint64_t                                     id     = 0;
	vk::ShaderModule                             module = nullptr;
	ShaderRecompiler::IR::CompiledShaderInfo     info;
	ShaderRecompiler::IR::ResourceSpecialization specialization;
	std::vector<uint32_t>                        function_code;
	// Rectangle-list PS: the parameters it reads.
	std::vector<RectListParameter>               rect_parameters;
	// Indirect mesh draw: a task shader reads the records and launches the groups.
	bool                                         mesh_task = false;
};

// A draw's depth target and its first color_count color targets.
struct DrawTargets {
	RenderDepthInfo depth;
	RenderColorInfo colors[RENDER_COLOR_ATTACHMENTS_MAX];
	uint32_t        color_count = 0;
};

// A draw's topology and shader stages (from PipelineCache::GetGraphicsPrograms).
struct DrawRenderState {
	// Color targets the pixel program writes.
	uint32_t                             mrt_mask = 0;
	vk::PrimitiveTopology                topology = vk::PrimitiveTopology::ePointList;
	bool                                 primitive_restart_enable = false;
	bool                                 ps_active                = false;
	std::array<ShaderVertexInputInfo, 3> vertex_info;
	ShaderPixelInputInfo                 ps_input_info;
	// Input: the user-data slots a GPU-read indirect draw patches.
	ShaderIndirectOffsets                indirect_offsets;
	bool                                 indirect_draw = false;

	[[nodiscard]] std::span<const ShaderVertexInputInfo> VertexStages() const {
		return {vertex_info.data(), vertex_info[1].stage ? 3u : 1u};
	}
};

// Writes the shader store on its own thread, running jobs in the order they were posted.
class ShaderStoreWriter {
public:
	ShaderStoreWriter();
	// Keeps the first `kept` bytes of the store at `path`, or starts it over with `header`.
	void Open(const std::filesystem::path& path, std::span<const uint8_t> header, uint64_t kept);
	// Whether the store is open.
	explicit operator bool() const { return !m_file.IsInvalid(); }
	// Compresses `record` and appends it on the store thread, in call order.
	void Append(std::vector<uint8_t>&& record);
	void Post(Common::UniqueFunction<void>&& job);
	// Runs the queued jobs and stops the thread; jobs posted later never run. Safe to call again.
	void Finish() { m_thread = {}; }

private:
	friend struct PipelineCacheTestAccess;

	Common::File                             m_file;
	std::mutex                               m_mutex;
	std::condition_variable_any              m_ready;
	std::queue<Common::UniqueFunction<void>> m_jobs;
	// Declared last, so it drains the queue and joins before the rest is destroyed.
	std::jthread m_thread;
};

// The owning renderer serializes access, including saves while the GPU is running.
class PipelineCache {
public:
	// Without a shader store path nothing is kept across runs. The scheduler is only needed to
	// retire replaced pipelines safely, so a null one keeps the cache single threaded.
	PipelineCache(GraphicContext& graphics, ShaderRecompiler::IR::ImageHeapSource* image_heap,
	              const std::filesystem::path& shader_store = {},
	              CommandScheduler*            scheduler    = nullptr);
	~PipelineCache();
	KYTY_CLASS_NO_COPY(PipelineCache);
	// Finishes the queued writes and stops the store thread, then writes the driver cache if it
	// changed.
	void Save();

	struct Pipeline {
		vk::PipelineLayout      pipeline_layout       = nullptr;
		vk::Pipeline            pipeline              = nullptr;
		vk::DescriptorSetLayout descriptor_set_layout = nullptr;
		// The push constant range's stages, which every update names.
		vk::ShaderStageFlags    push_stages;
		bool                    uses_push_descriptors = false;
		bool                    uses_image_heap       = false;
		// Graphics pipeline library path: the retained libraries a relink needs, plus the draw
		// count that decides when the relink has been earned.
		std::array<vk::Pipeline, 4> libraries {};
		uint32_t                    library_count = 0;
		uint32_t                    draws         = 0;
		bool                        lto_pending   = false;
		bool                        lto_done      = false;
	};

	// Reads the shaders and registers bound in `command` into the state's shader stages.
	void GetGraphicsPrograms(const CommandBuffer& command, DrawRenderState& state);
	// Null skips the dispatch.
	const ShaderModule* GetComputeProgram(const HW::ComputeShaderInfo& regs,
	                                      ShaderComputeInputInfo&      input_info);

	Pipeline& GetGraphicsPipeline(const CommandBuffer& command, const DrawRenderState& state,
	                              const DrawTargets& targets);
	Pipeline& GetComputePipeline(const ShaderComputeInputInfo& input_info);

private:
	friend struct PipelineCacheTestAccess;

	struct Program {
		std::unique_ptr<ShaderRecompiler::ShaderSource> call_source;
		ShaderRecompiler::IR::ResourcePlan           resource_plan;
		ShaderRecompiler::IR::ResourceSnapshot       resources;
		ShaderRecompiler::IR::ResourceSpecialization specialization;
		std::vector<ShaderModule>                    modules;
		bool                                         skip_dispatch = false;

		[[nodiscard]] std::span<const uint32_t> FunctionCode() const;
		bool RefreshCallSource(const ShaderRecompiler::IR::SrtRuntime& runtime);
		template <bool HasCalls>
		ShaderModule* FindModule(const ShaderRecompiler::IR::SrtRuntime& runtime,
		                         ShaderRecompiler::IR::PushData::Window  push_data);
	};

	struct ProgramKey {
		ShaderType            stage           = ShaderType::Unknown;
		uint64_t              hash            = 0;
		uint32_t              user_data_count = 0;
		std::vector<uint32_t> static_state;

		bool operator==(const ProgramKey&) const = default;
	};

	// Variants of one source share a bucket; ProgramKey equality compares the state.
	struct ProgramKeyHash {
		std::size_t operator()(const ProgramKey& key) const { return key.hash; }
	};

	struct GraphicsPipelineKeyHash {
		std::size_t operator()(const GraphicsPipelineKey& key) const;
	};

	using ModuleMap = std::unordered_map<uint64_t, const ShaderModule*>;

	// A background link-time-optimization relink. The libraries stay owned by the pipeline, so
	// the job only carries handles the worker may read while the render thread keeps drawing.
	struct LinkJob {
		GraphicsPipelineKey         key;
		vk::PipelineLayout          layout = nullptr;
		std::array<vk::Pipeline, 4> libraries {};
		uint32_t                    library_count = 0;
		vk::Pipeline                previous      = nullptr;
	};

	struct LinkResult {
		GraphicsPipelineKey key;
		vk::Pipeline        pipeline = nullptr;
		vk::Pipeline        previous = nullptr;
	};

	// A replaced pipeline is destroyed only once the GPU tick that last used it has passed.
	struct RetiredPipeline {
		vk::Pipeline handle = nullptr;
		uint64_t     tick   = 0;
	};

	GraphicContext&                        m_graphics;
	ShaderRecompiler::IR::ImageHeapSource* m_image_heap;
	std::unordered_map<ProgramKey, Program, ProgramKeyHash> m_program_cache;
	// Modules compiled per stage.
	std::array<uint32_t, static_cast<size_t>(ShaderType::TessellationEvaluation) + 1> m_compiled {};
	ProgramKey                             m_lookup_key;
	vk::PipelineCache             m_driver_cache = nullptr;
	std::filesystem::path         m_driver_cache_path;
	std::chrono::steady_clock::time_point m_next_driver_cache_save;
	bool                          m_driver_cache_dirty = false;
	std::unordered_map<GraphicsPipelineKey, Pipeline, GraphicsPipelineKeyHash> m_graphics_pipelines;
	std::unordered_map<PreRasterLibraryKey, vk::Pipeline, PreRasterLibraryKeyHash> m_pre_raster_libraries;
	std::unordered_map<FragmentLibraryKey, vk::Pipeline, FragmentLibraryKeyHash> m_fragment_libraries;
	std::unordered_map<VertexInputLibraryKey, vk::Pipeline, VertexInputLibraryKeyHash> m_vertex_input_libraries;
	std::unordered_map<FragmentOutputLibraryKey, vk::Pipeline, FragmentOutputLibraryKeyHash> m_fragment_output_libraries;
	vk::ShaderModule m_null_fragment_module = nullptr;
	std::unordered_map<uint64_t, std::pair<vk::ShaderModule, vk::ShaderModule>> m_rect_shaders;

	PipelineLibraryCache GetLibraryCache() {
		return {
			.pre_raster = m_pre_raster_libraries,
			.fragment = m_fragment_libraries,
			.vertex_input = m_vertex_input_libraries,
			.fragment_output = m_fragment_output_libraries,
			.null_fragment_module = m_null_fragment_module,
			.rect_shaders = m_rect_shaders,
			.library_link_mutex = m_library_link_mutex,
		};
	}
	Pipeline*                                                                  m_last_graphics_pipeline = nullptr;
	GraphicsPipelineKey                                                        m_last_graphics_pipeline_key {};
	uint64_t                                                                   m_last_retired_poll_tick = UINT64_MAX;
	std::unordered_map<uint64_t, Pipeline>                                     m_compute_pipelines;
	std::unordered_map<uint64_t, ShaderTessellationInputInfo>                  m_tess_layouts;
	// Records everything first created if a shader store is open, and writes the driver cache.
	ShaderStoreWriter m_store;

	// Graphics pipeline library relinking.
	CommandScheduler*            m_scheduler = nullptr;
	std::mutex                   m_library_link_mutex;
	std::mutex                   m_link_mutex;
	std::condition_variable_any  m_link_ready;
	std::deque<LinkJob>          m_link_jobs;
	std::vector<LinkResult>      m_link_results;
	// Mirrors m_link_results under the mutex, so the render thread can skip the lock while the
	// worker has nothing to publish.
	std::atomic<bool>            m_link_has_results {false};
	std::vector<RetiredPipeline> m_retired;
	std::atomic<uint32_t>        m_link_outstanding {0};
	bool                         m_link_stop = false;
	// Declared last, so they join before the state they read is destroyed.
	std::vector<std::jthread> m_link_threads;

	template <typename InputInfo>
	const ShaderModule* GetProgram(const ShaderParams& params, InputInfo& input_info,
	                               ShaderRecompiler::IR::PushData::Window& push_data);
	ShaderModule& CompileModule(Program& program, const ProgramKey& key,
	                            ShaderRecompiler::CompileOptions       options,
	                            ShaderRecompiler::TranslateResult      translated,
	                            ShaderRecompiler::IR::PushData::Window push_data);
	void InitializeDriverCache();
	// Marks the driver cache changed and, once per interval, has the store thread write it.
	void CheckpointDriverCache();
	void WriteDriverCache() const;

	// True when a relink may be queued, which also means a scheduler exists to retire with.
	[[nodiscard]] bool GraphicsPipelineLibraryEnabled() const noexcept;
	void               PollPipelineLinks();
	void               QueuePipelineLink(const GraphicsPipelineKey& key, Pipeline& pipeline);
	void               RetirePipeline(vk::Pipeline handle, uint64_t tick);
	void               DestroyRetiredPipelines(bool force);
	void               RunPipelineLinkThread();

	// pipelineSerialization.cpp
	void WarmUp(const std::filesystem::path& path);
	bool LoadRecord(std::span<const uint8_t>& records);
	void StoreModule(const ProgramKey& key, const Program& program, const ShaderModule& module,
	                 const std::vector<uint32_t>& spirv);
	void StorePipeline(const GraphicsPipelineKey& key);
	void StoreLayout(uint64_t key, const ShaderTessellationInputInfo& layout);
	// Every module by id, with id 0 naming an absent stage.
	[[nodiscard]] ModuleMap MapModules() const;
	// False when a stage id of the key is not in `modules`.
	bool CreateGraphicsPipeline(Pipeline& pipeline, const GraphicsPipelineKey& key,
	                            const ModuleMap& modules);
};

// The shader store of the running title; empty unless --shader-cache is on in a Release build
// without debug dumps, which change the SPIR-V.
std::filesystem::path ShaderStorePath();
// Host capabilities that change the emitted SPIR-V.
ShaderRecompiler::Spirv::Profile SpirvProfile(const GraphicContext& graphics);

// Stages are indexed like GraphicsPipelineKey::stage_ids. Returns true when the pipeline came
// from the graphics pipeline library path, which is what makes a relink possible.
bool CreatePipelineInternal(GraphicContext& graphics, PipelineCache::Pipeline& pipeline,
                            const GraphicsPipelineKey&                 key,
                            const std::array<const ShaderModule*, 4>& stages,
                            vk::PipelineCache                          driver_cache,
                            bool                                       allow_pipeline_library,
                            PipelineLibraryCache*                      library_cache = nullptr);
void CreatePipelineInternal(GraphicContext& graphics, PipelineCache::Pipeline& pipeline,
                            const ShaderModule& module, vk::PipelineCache driver_cache);
// Links retained pipeline libraries into one pipeline. Returns null when the driver rejects the
// link. `driver_cache` may be null when the link runs off the thread that owns the cache.
vk::Pipeline LinkPipelineLibraries(GraphicContext& graphics, vk::PipelineLayout layout,
                                   std::span<const vk::Pipeline> libraries,
                                   bool                          link_time_optimization,
                                   vk::PipelineCache             driver_cache);

} // namespace Libs::Graphics

#endif // EMULATOR_SRC_GRAPHICS_HOST_GPU_RENDERER_PIPELINECACHE_H_
