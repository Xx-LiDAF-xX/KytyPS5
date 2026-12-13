#include "common/archiveReader.h"

#include <mutex>
#include <string>
#include <thread>
#include <unordered_map>
#include <utility>

namespace Common {

class ArchiveReader::ErrorState {
public:
	[[nodiscard]] bool HasError() const {
		std::lock_guard lock(m_mutex);
		const auto      it = m_thread_errors.find(std::this_thread::get_id());
		return it != m_thread_errors.end() && it->second.failed;
	}

	[[nodiscard]] std::string LastError() const {
		std::lock_guard lock(m_mutex);
		const auto      it = m_thread_errors.find(std::this_thread::get_id());
		return it != m_thread_errors.end() ? it->second.message : std::string {};
	}

	void SetError(std::string message) {
		std::lock_guard lock(m_mutex);
		auto&           slot = m_thread_errors[std::this_thread::get_id()];
		slot.message         = std::move(message);
		slot.failed          = true;
	}

	void ClearError() {
		std::lock_guard lock(m_mutex);
		const auto      it = m_thread_errors.find(std::this_thread::get_id());
		if (it != m_thread_errors.end()) {
			it->second.failed = false;
			it->second.message.clear();
		}
	}

private:
	struct ThreadSlot {
		bool        failed = false;
		std::string message;
	};

	mutable std::mutex                             m_mutex;
	std::unordered_map<std::thread::id, ThreadSlot> m_thread_errors;
};

ArchiveReader::ArchiveReader(): m_error(std::make_shared<ErrorState>()) {}

bool ArchiveReader::HasError() const {
	return m_error && m_error->HasError();
}

std::string ArchiveReader::LastError() const {
	return m_error ? m_error->LastError() : std::string {};
}

void ArchiveReader::SetError(std::string message) {
	if (!m_error) {
		m_error = std::make_shared<ErrorState>();
	}
	m_error->SetError(std::move(message));
}

void ArchiveReader::ClearError() {
	if (m_error) {
		m_error->ClearError();
	}
}

} // namespace Common
