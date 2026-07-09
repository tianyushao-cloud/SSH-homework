#include "guardian/audit_log.hpp"
#include <chrono>
#include <fstream>
#include <nlohmann/json.hpp>

namespace guardian {
namespace {
std::string action_name(RuleAction action) {
  switch (action) {
    case RuleAction::allow: return "allow";
    case RuleAction::warn: return "warn";
    case RuleAction::deny: return "deny";
  }
  return "unknown";
}
}

AuditLog::AuditLog(const std::filesystem::path& path) : path_(path) {
  if (!path_.parent_path().empty())
    std::filesystem::create_directories(path_.parent_path());
}

void AuditLog::command(std::string_view session_id, std::string_view client,
                       std::string_view user, std::string_view backend,
                       std::string_view text, const RuleDecision& decision) {
  const auto now = std::chrono::system_clock::now();
  nlohmann::json event{
      {"timestamp_ms", std::chrono::duration_cast<std::chrono::milliseconds>(
                           now.time_since_epoch()).count()},
      {"session_id", session_id}, {"client", client}, {"user", user},
      {"backend", backend}, {"command", text},
      {"action", action_name(decision.action)}, {"rule_id", decision.rule_id},
      {"message", decision.message}};
  std::lock_guard lock(mutex_);
  std::ofstream output(path_, std::ios::app);
  output << event.dump() << '\n';
}

}  // namespace guardian

