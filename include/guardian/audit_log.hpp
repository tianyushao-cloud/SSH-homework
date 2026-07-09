#pragma once

#include "guardian/types.hpp"
#include <filesystem>
#include <mutex>
#include <string_view>

namespace guardian {

class AuditLog {
 public:
  explicit AuditLog(const std::filesystem::path& path);
  void command(std::string_view session_id, std::string_view client,
               std::string_view user, std::string_view backend,
               std::string_view text, const RuleDecision& decision);

 private:
  std::filesystem::path path_;
  std::mutex mutex_;
};

}  // namespace guardian

