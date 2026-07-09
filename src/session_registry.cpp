#include "guardian/session_registry.hpp"

namespace guardian {

void SessionRegistry::upsert(SessionSnapshot session) {
  std::lock_guard lock(mutex_);
  sessions_.insert_or_assign(session.id, std::move(session));
}
void SessionRegistry::erase(const std::string& id) {
  std::lock_guard lock(mutex_);
  sessions_.erase(id);
}
void SessionRegistry::add_bytes(const std::string& id, std::uint64_t up,
                                std::uint64_t down) {
  std::lock_guard lock(mutex_);
  if (auto it = sessions_.find(id); it != sessions_.end()) {
    it->second.bytes_up += up;
    it->second.bytes_down += down;
  }
}
std::vector<SessionSnapshot> SessionRegistry::list() const {
  std::lock_guard lock(mutex_);
  std::vector<SessionSnapshot> result;
  result.reserve(sessions_.size());
  for (const auto& [_, value] : sessions_) result.push_back(value);
  return result;
}
std::size_t SessionRegistry::size() const {
  std::lock_guard lock(mutex_);
  return sessions_.size();
}

}  // namespace guardian

