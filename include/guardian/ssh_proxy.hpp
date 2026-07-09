#pragma once

#include "guardian/audit_log.hpp"
#include "guardian/config.hpp"
#include "guardian/credential_provider.hpp"
#include "guardian/rule_engine.hpp"
#include "guardian/session_registry.hpp"
#include <atomic>
#include <memory>

namespace guardian {

class SshProxy {
 public:
  SshProxy(const Config& config, SessionRegistry& sessions);
  ~SshProxy();
  void run();
  void stop();

 private:
  struct Impl;
  std::unique_ptr<Impl> impl_;
};

}  // namespace guardian

