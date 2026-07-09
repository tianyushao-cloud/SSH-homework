#include "guardian/config.hpp"
#include <fstream>
#include <nlohmann/json.hpp>
#include <stdexcept>

namespace guardian {
namespace {
RuleAction parse_action(const std::string& value) {
  if (value == "allow") return RuleAction::allow;
  if (value == "warn") return RuleAction::warn;
  if (value == "deny") return RuleAction::deny;
  throw std::runtime_error("invalid rule action: " + value);
}
}

Config load_config(const std::filesystem::path& path) {
  std::ifstream input(path);
  if (!input) throw std::runtime_error("cannot open config: " + path.string());
  nlohmann::json j;
  input >> j;

  Config c;
  const auto& listen = j.at("listen");
  c.listen_address = listen.value("address", c.listen_address);
  c.listen_port = listen.value("port", c.listen_port);
  c.host_key = listen.at("host_key").get<std::string>();
  c.max_sessions = listen.value("max_sessions", c.max_sessions);
  c.max_line_bytes = j.value("max_line_bytes", c.max_line_bytes);

  if (j.contains("admin")) {
    c.admin_address = j["admin"].value("address", c.admin_address);
    c.admin_port = j["admin"].value("port", c.admin_port);
    c.admin_token = j["admin"].value("token", "");
  }
  if (j.contains("audit"))
    c.audit_path = j["audit"].value("path", c.audit_path.string());
  if (j.contains("credential_rpc")) {
    c.credential_rpc_url = j["credential_rpc"].value("url", "");
    c.credential_rpc_token = j["credential_rpc"].value("token", "");
  }
  for (const auto& item : j.at("backends")) {
    Backend b;
    b.id = item.at("id");
    b.host = item.at("host");
    b.port = item.value("port", 22);
    b.username = item.at("username");
    b.credential_ref = item.at("credential_ref");
    b.host_key_sha256 = item.value("host_key_sha256", "");
    c.backends.push_back(std::move(b));
  }
  for (const auto& item : j.at("rules")) {
    RuleConfig r;
    r.id = item.at("id");
    r.pattern = item.at("pattern");
    r.action = parse_action(item.at("action"));
    r.message = item.value("message", "");
    c.rules.push_back(std::move(r));
  }
  if (c.backends.empty()) throw std::runtime_error("at least one backend is required");
  if (c.admin_token.empty())
    throw std::runtime_error("admin.token must not be empty");
  return c;
}
}  // namespace guardian
