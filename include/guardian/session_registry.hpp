#pragma once

#include "guardian/types.hpp"
#include <mutex>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

namespace guardian {

class SessionRegistry {
 public:
  void upsert(SessionSnapshot session);
  void erase(const std::string& id);
  void add_bytes(const std::string& id, std::uint64_t up, std::uint64_t down);
  std::vector<SessionSnapshot> list() const;
  std::size_t size() const;

 private:
  mutable std::mutex mutex_;
  std::unordered_map<std::string, SessionSnapshot> sessions_;
};

}  // namespace guardian

