#include "common/pkg/ps5Package.h"

#include "common/archive.h"
#include "common/pkg/packageError.h"
#include "common/pkg/packageSource.h"

namespace Common::Pkg {

namespace {

constexpr int64_t MaxLayoutSize = 256LL << 20;
constexpr uint64_t MaxParamJsonSize = 4ull << 20;
constexpr const char* ImageFileName = "pfs_image.dat";
constexpr const char* LayoutFileName = "naps_pkg_layout.dat";

} // namespace

Ps5Package::Ps5Package(std::shared_ptr<PackageSource> source, Ps5Fih fih, Ps5Cnt cnt,
                       std::unique_ptr<Ps5OuterPfs> outer)
    : m_source(std::move(source)),
      m_fih(fih),
      m_cnt(std::move(cnt)),
      m_outer(std::move(outer)) {}

std::unique_ptr<Ps5Package> Ps5Package::Open(std::shared_ptr<PackageSource> source) {
	Ps5Fih fih = Ps5Fih::Read(*source);
	Ps5Cnt cnt = Ps5Cnt::Read(*source, fih.cntOffset);
	auto outer = Ps5OuterPfs::Open(source, fih.pfsOffset, fih.pfsSize, fih.superblockOffset);
	return std::unique_ptr<Ps5Package>(new Ps5Package(std::move(source), fih, std::move(cnt),
	                                                  std::move(outer)));
}

Ps5Package::Tree Ps5Package::LoadTree() {
	if (m_treeLoaded && m_inner) {
		return Tree {m_inner.get(), m_files, m_filesSize};
	}
	auto imageInode = m_outer->Find(ImageFileName);
	if (!imageInode) {
		PkgFail(PkgError::Corrupt, "The PS5 package's outer PFS has no pfs_image.dat.");
	}
	auto layoutInode = m_outer->Find(LayoutFileName);
	if (!layoutInode) {
		PkgFail(PkgError::Corrupt,
		         "The PS5 package's outer PFS has no naps_pkg_layout.dat; images without a "
		         "NAPS layout are not supported.");
	}
	Ps5OuterFile layoutFile = m_outer->OpenFile(*layoutInode);
	if (layoutFile.Size() > MaxLayoutSize) {
		PkgFail(PkgError::Corrupt, "naps_pkg_layout.dat is far larger than any layout.");
	}
	Ps5OuterFile imageFile = m_outer->OpenFile(*imageInode);
	std::vector<uint8_t> layout = layoutFile.ReadAll();
	// Ps5InnerImage::Open takes (image, blob); image is a value type holding a
	// shared_ptr<PackageSource>, so copying is cheap and safe.
	m_inner = Ps5InnerImage::Open(imageFile, layout);
	m_files = m_inner->ListFiles();
	m_filesSize = 0;
	for (const auto& file: m_files) {
		m_filesSize += file.size;
	}
	m_treeLoaded = true;
	return Tree {m_inner.get(), m_files, m_filesSize};
}

namespace {

constexpr size_t kMaxJsonString = 64;

void SkipJsonSpace(const std::string& text, size_t& pos) {
	while (pos < text.size() &&
	       (text[pos] == ' ' || text[pos] == '\t' || text[pos] == '\n' || text[pos] == '\r')) {
		++pos;
	}
}

bool AppendJsonCodePoint(std::string& out, uint32_t code) {
	if (code < 0x80) {
		out.push_back(static_cast<char>(code));
	} else if (code < 0x800) {
		out.push_back(static_cast<char>(0xC0u | (code >> 6)));
		out.push_back(static_cast<char>(0x80u | (code & 0x3Fu)));
	} else if (code >= 0xD800 && code <= 0xDFFF) {
		return false; // A lone surrogate cannot be a valid title.
	} else {
		out.push_back(static_cast<char>(0xE0u | (code >> 12)));
		out.push_back(static_cast<char>(0x80u | ((code >> 6) & 0x3Fu)));
		out.push_back(static_cast<char>(0x80u | (code & 0x3Fu)));
	}
	return true;
}

// Decodes a JSON string. `pos` must point at the opening quote and is left one
// past the closing quote on success.
bool DecodeJsonString(const std::string& text, size_t& pos, std::string& out) {
	if (pos >= text.size() || text[pos] != '"') {
		return false;
	}
	++pos;
	out.clear();
	while (pos < text.size()) {
		const char c = text[pos++];
		if (c == '"') {
			return true;
		}
		if (c != '\\') {
			out.push_back(c);
		} else {
			if (pos >= text.size()) {
				return false;
			}
			const char escaped = text[pos++];
			switch (escaped) {
				case '"': out.push_back('"'); break;
				case '\\': out.push_back('\\'); break;
				case '/': out.push_back('/'); break;
				case 'b': out.push_back('\b'); break;
				case 'f': out.push_back('\f'); break;
				case 'n': out.push_back('\n'); break;
				case 'r': out.push_back('\r'); break;
				case 't': out.push_back('\t'); break;
				case 'u': {
					if (text.size() - pos < 4) {
						return false;
					}
					uint32_t code = 0;
					for (int i = 0; i < 4; ++i) {
						const char hex = text[pos++];
						code <<= 4;
						if (hex >= '0' && hex <= '9') {
							code |= static_cast<uint32_t>(hex - '0');
						} else if (hex >= 'a' && hex <= 'f') {
							code |= static_cast<uint32_t>(hex - 'a' + 10);
						} else if (hex >= 'A' && hex <= 'F') {
							code |= static_cast<uint32_t>(hex - 'A' + 10);
						} else {
							return false;
						}
					}
					if (!AppendJsonCodePoint(out, code)) {
						return false;
					}
					break;
				}
				default: return false;
			}
		}
		if (out.size() > kMaxJsonString) {
			return false;
		}
	}
	return false;
}

bool SkipJsonValue(const std::string& text, size_t& pos);

// Skips one balanced object or array; `pos` starts at the opening bracket.
bool SkipJsonContainer(const std::string& text, size_t& pos) {
	const char open = text[pos];
	const char close = open == '{' ? '}' : ']';
	int depth = 0;
	while (pos < text.size()) {
		const char c = text[pos];
		if (c == '"') {
			std::string ignored;
			if (!DecodeJsonString(text, pos, ignored)) {
				return false;
			}
			continue;
		}
		++pos;
		if (c == open) {
			++depth;
		} else if (c == close && --depth == 0) {
			return true;
		}
	}
	return false;
}

bool SkipJsonValue(const std::string& text, size_t& pos) {
	SkipJsonSpace(text, pos);
	if (pos >= text.size()) {
		return false;
	}
	const char c = text[pos];
	if (c == '"') {
		std::string ignored;
		return DecodeJsonString(text, pos, ignored);
	}
	if (c == '{' || c == '[') {
		return SkipJsonContainer(text, pos);
	}
	const size_t start = pos;
	while (pos < text.size() && text[pos] != ',' && text[pos] != '}' && text[pos] != ']' &&
	       text[pos] != ' ' && text[pos] != '\t' && text[pos] != '\n' && text[pos] != '\r') {
		++pos;
	}
	return pos > start;
}

// Returns the decoded value of a string member of the root JSON object, or an
// empty string when the member is absent or is not a string. Scanning only the
// root object keeps a nested "titleId" (for example inside "extra") from
// shadowing the package's own title.
std::string ExtractTopLevelJsonString(const std::vector<uint8_t>& json, const char* key) {
	const std::string text(json.begin(), json.end());
	size_t pos = 0;
	SkipJsonSpace(text, pos);
	if (pos >= text.size() || text[pos] != '{') {
		return {};
	}
	++pos;
	while (true) {
		SkipJsonSpace(text, pos);
		if (pos >= text.size() || text[pos] == '}') {
			return {};
		}
		std::string name;
		if (!DecodeJsonString(text, pos, name)) {
			return {};
		}
		SkipJsonSpace(text, pos);
		if (pos >= text.size() || text[pos] != ':') {
			return {};
		}
		++pos;
		if (name == key) {
			SkipJsonSpace(text, pos);
			if (pos >= text.size() || text[pos] != '"') {
				return {};
			}
			std::string value;
			if (!DecodeJsonString(text, pos, value)) {
				return {};
			}
			return value;
		}
		if (!SkipJsonValue(text, pos)) {
			return {};
		}
		SkipJsonSpace(text, pos);
		if (pos >= text.size() || text[pos] != ',') {
			return {};
		}
		++pos;
	}
}

bool LooksLikeTitleId(const std::string& id) {
	// PPSA01234 / CUSA01234 / etc: 4 letters + 5 digits (9 chars).
	if (id.size() != 9) {
		return false;
	}
	for (int i = 0; i < 4; ++i) {
		char c = id[static_cast<size_t>(i)];
		if (!((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z'))) {
			return false;
		}
	}
	for (int i = 4; i < 9; ++i) {
		char c = id[static_cast<size_t>(i)];
		if (!(c >= '0' && c <= '9')) {
			return false;
		}
	}
	return true;
}

// The package title comes from the top-level titleId of sce_sys/param.json.
// The content ID is only a fallback for packages whose param.json cannot
// supply a usable title.
std::string TitleIdFromParamJson(const std::vector<uint8_t>& bytes) {
	const std::string title = ExtractTopLevelJsonString(bytes, "titleId");
	return LooksLikeTitleId(title) ? title : std::string();
}

} // namespace

std::string Ps5Package::GetTitleId() const noexcept {
	for (const auto& file: m_cnt.files) {
		if (file.name == "param.json") {
			std::string title = TitleIdFromParamJson(file.bytes);
			if (!title.empty()) {
				return title;
			}
			break;
		}
	}
	// Fallback: UP9000-PPSA01234_00-... -> PPSA01234 (offset 7, length 9).
	const std::string& content = m_cnt.contentId;
	if (content.size() >= 16 && content[6] == '-' && content[16] == '_') {
		std::string fallback = content.substr(7, 9);
		if (LooksLikeTitleId(fallback)) {
			return fallback;
		}
	}
	return {};
}

bool Ps5Package::TitleIdsMatch(const std::string& baseTitle,
                               const std::string& updateTitle) noexcept {
	if (baseTitle.empty() || updateTitle.empty()) {
		return false;
	}
	if (baseTitle.size() != updateTitle.size()) {
		return false;
	}
	for (size_t i = 0; i < baseTitle.size(); ++i) {
		char a = baseTitle[i];
		char b = updateTitle[i];
		if (a >= 'a' && a <= 'z') {
			a = static_cast<char>(a - 'a' + 'A');
		}
		if (b >= 'a' && b <= 'z') {
			b = static_cast<char>(b - 'a' + 'A');
		}
		if (a != b) {
			return false;
		}
	}
	return true;
}

bool Ps5Package::TryReadTitleId(const std::filesystem::path& path,
                                std::string& titleId) noexcept {
	titleId.clear();
	try {
		auto source = PackageSource::Open(path, nullptr);
		std::shared_ptr<PackageSource> shared(std::move(source));
		auto package = Ps5Package::Open(shared);
		titleId = package->GetTitleId();
		return !titleId.empty();
	} catch (...) {
		titleId.clear();
	}
	// A .zar archive stores the game directory, so its title comes from the
	// same sce_sys/param.json field the PKG path uses. Reading it here gives
	// .zar bases a defined title source instead of leaving the overlay check
	// unable to confirm the association.
	try {
		auto reader = Common::OpenArchive(path);
		if (!reader) {
			return false;
		}
		auto entry = reader->Find("sce_sys/param.json");
		if (!entry || !entry->is_file || entry->size == 0 ||
		    entry->size > MaxParamJsonSize) {
			return false;
		}
		std::vector<uint8_t> bytes(static_cast<size_t>(entry->size));
		if (reader->Read(entry->id, 0, static_cast<uint32_t>(bytes.size()), bytes.data()) !=
		    bytes.size()) {
			return false;
		}
		titleId = TitleIdFromParamJson(bytes);
		return !titleId.empty();
	} catch (...) {
		titleId.clear();
		return false;
	}
}

bool Ps5Package::IsCompatibleUpdate(const Ps5Package& base, const Ps5Package& update,
                                    std::string* error) {
	const std::string baseTitle = base.GetTitleId();
	const std::string updateTitle = update.GetTitleId();
	if (!TitleIdsMatch(baseTitle, updateTitle)) {
		if (error != nullptr) {
			*error = "Update title '" + updateTitle + "' does not match base title '" +
			         baseTitle + "'.";
		}
		return false;
	}
	// v1 scope: complete-file replacement only. Delta/cross-package formats are
	// rejected by the overlay when encountered; classification here stays on
	// title association so future delta detection can hook in without changing
	// callers.
	return true;
}

} // namespace Common::Pkg
