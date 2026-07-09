#pragma once

#include "guardian/config.hpp"
#include "guardian/session_registry.hpp"
#include <atomic>
#include <memory>
#include <thread>

namespace httplib { class Server; }

namespace guardian {

class AdminServer {
 public:
  AdminServer(const Config& config, SessionRegistry& sessions);
  ~AdminServer();
  void start();
  void stop();

 private:
  const Config& config_;
  SessionRegistry& sessions_;
  std::unique_ptr<httplib::Server> server_;
  std::thread thread_;
};

}  // namespace guardian

