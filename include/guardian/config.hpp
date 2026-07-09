#pragma once

#include "guardian/types.hpp"
#include <cstddef>
#include <filesystem>
#include <string>
#include <vector>

namespace guardian {

struct RuleConfig {
  std::string id;
  std::string pattern;
  RuleAction action{RuleAction::allow};
  std::string message;
};

struct Config {
  std::string listen_address{"0.0.0.0"};
  std::uint16_t listen_port{2222};
  std::filesystem::path host_key;
  std::size_t max_sessions{2000};
  std::size_t max_line_bytes{8192};
  std::string admin_address{"127.0.0.1"};
  std::uint16_t admin_port{8080};
  std::string admin_token;
  std::filesystem::path audit_path{"audit/commands.jsonl"};
  std::string credential_rpc_url;
  std::string credential_rpc_token;
  std::vector<Backend> backends;
  std::vector<RuleConfig> rules;
};

Config load_config(const std::filesystem::path& path);

}  // namespace guardian
