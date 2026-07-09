#pragma once

#include <chrono>
#include <cstdint>
#include <string>

namespace guardian {

enum class RuleAction { allow, warn, deny };

struct RuleDecision {
  RuleAction action{RuleAction::allow};
  std::string rule_id;
  std::string message;
};

struct Backend {
  std::string id;
  std::string host;
  std::uint16_t port{22};
  std::string username;
  std::string credential_ref;
  std::string host_key_sha256;
};

struct SessionSnapshot {
  std::string id;
  std::string client;
  std::string user;
  std::string backend;
  std::string state;
  std::string connected_at;
  std::uint64_t bytes_up{};
  std::uint64_t bytes_down{};
};

}  // namespace guardian

