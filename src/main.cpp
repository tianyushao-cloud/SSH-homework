#include "guardian/admin_server.hpp"
#include "guardian/config.hpp"
#include "guardian/ssh_proxy.hpp"
#include <csignal>
#include <exception>
#include <iostream>

namespace {
guardian::SshProxy* g_proxy = nullptr;
void on_signal(int) {
  if (g_proxy) g_proxy->stop();
}
}

int main(int argc, char** argv) {
  try {
    const auto path = argc > 1 ? argv[1] : "config/proxy.json";
    auto config = guardian::load_config(path);
    guardian::SessionRegistry sessions;
    guardian::AdminServer admin(config, sessions);
    guardian::SshProxy proxy(config, sessions);
    g_proxy = &proxy;
    std::signal(SIGINT, on_signal);
    std::signal(SIGTERM, on_signal);
    admin.start();
    std::cout << "admin: http://" << config.admin_address << ':'
              << config.admin_port << "/?token=<admin-token>\n";
    proxy.run();
    admin.stop();
    g_proxy = nullptr;
    return 0;
  } catch (const std::exception& e) {
    std::cerr << "fatal: " << e.what() << '\n';
    return 1;
  }
}

