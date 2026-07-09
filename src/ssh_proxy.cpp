#include "guardian/ssh_proxy.hpp"
#include "guardian/command_decoder.hpp"
#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#else
#include <netdb.h>
#include <sys/socket.h>
#endif
#include <libssh/libssh.h>
#include <libssh/server.h>
#include <algorithm>
#include <array>
#include <chrono>
#include <cstring>
#include <iostream>
#include <mutex>
#include <optional>
#include <stdexcept>
#include <thread>
#include <variant>
#include <vector>

namespace guardian {
namespace {

struct SessionHandle {
  ssh_session value{ssh_new()};
  ~SessionHandle() {
    if (value) {
      ssh_disconnect(value);
      ssh_free(value);
    }
  }
  SessionHandle(const SessionHandle&) = delete;
  SessionHandle& operator=(const SessionHandle&) = delete;
  SessionHandle() = default;
};

struct ChannelHandle {
  ssh_channel value{};
  ~ChannelHandle() {
    if (value) {
      ssh_channel_send_eof(value);
      ssh_channel_close(value);
      ssh_channel_free(value);
    }
  }
  ChannelHandle(const ChannelHandle&) = delete;
  ChannelHandle& operator=(const ChannelHandle&) = delete;
  ChannelHandle() = default;
};

std::string now_iso8601() {
  const auto now = std::chrono::system_clock::now();
  const auto time = std::chrono::system_clock::to_time_t(now);
  std::tm tm{};
#ifdef _WIN32
  gmtime_s(&tm, &time);
#else
  gmtime_r(&time, &tm);
#endif
  char output[32]{};
  std::strftime(output, sizeof(output), "%Y-%m-%dT%H:%M:%SZ", &tm);
  return output;
}

std::pair<std::string, std::string> split_principal(const std::string& value) {
  const auto separator = value.rfind('@');
  if (separator == std::string::npos || separator == 0 ||
      separator + 1 == value.size())
    return {value, ""};
  return {value.substr(0, separator), value.substr(separator + 1)};
}

std::string peer_address(ssh_session session) {
  sockaddr_storage address{};
#ifdef _WIN32
  int size = sizeof(address);
#else
  socklen_t size = sizeof(address);
#endif
  const auto fd = ssh_get_fd(session);
  if (fd == SSH_INVALID_SOCKET ||
      getpeername(fd, reinterpret_cast<sockaddr*>(&address), &size) != 0)
    return "unknown";
  char host[NI_MAXHOST]{};
  char service[NI_MAXSERV]{};
  if (getnameinfo(reinterpret_cast<sockaddr*>(&address), size, host,
                  sizeof(host), service, sizeof(service),
                  NI_NUMERICHOST | NI_NUMERICSERV) != 0)
    return "unknown";
  return std::string(host) + ":" + service;
}

const Backend* find_backend(const Config& config, std::string_view id) {
  const auto it = std::find_if(config.backends.begin(), config.backends.end(),
      [id](const Backend& backend) { return backend.id == id; });
  return it == config.backends.end() ? nullptr : &*it;
}

bool verify_backend_host_key(ssh_session session, const Backend& backend) {
  if (backend.host_key_sha256.empty()) return false;  // fail closed
  ssh_key key{};
  unsigned char* hash{};
  std::size_t hash_len{};
  char* fingerprint{};
  bool matches = false;
  if (ssh_get_server_publickey(session, &key) == SSH_OK &&
      ssh_get_publickey_hash(key, SSH_PUBLICKEY_HASH_SHA256, &hash, &hash_len) ==
          SSH_OK) {
    fingerprint =
        ssh_get_fingerprint_hash(SSH_PUBLICKEY_HASH_SHA256, hash, hash_len);
    if (fingerprint)
      matches = backend.host_key_sha256 == fingerprint;
  }
  if (fingerprint) ssh_string_free_char(fingerprint);
  if (hash) ssh_clean_pubkey_hash(&hash);
  if (key) ssh_key_free(key);
  return matches;
}

void connect_backend(ssh_session session, const Backend& backend,
                     const Credential& credential) {
  const int port = backend.port;
  // Avoid optional post-quantum KEX implementations whose availability
  // differs across libssh crypto backends; these algorithms remain modern
  // and widely interoperable for the course-project target.
  constexpr char kKeyExchange[] =
      "curve25519-sha256,curve25519-sha256@libssh.org,"
      "ecdh-sha2-nistp256,diffie-hellman-group14-sha256";
  ssh_options_set(session, SSH_OPTIONS_HOST, backend.host.c_str());
  ssh_options_set(session, SSH_OPTIONS_PORT, &port);
  ssh_options_set(session, SSH_OPTIONS_USER, backend.username.c_str());
  ssh_options_set(session, SSH_OPTIONS_KEY_EXCHANGE, kKeyExchange);
  const long timeout_seconds = 10;
  ssh_options_set(session, SSH_OPTIONS_TIMEOUT, &timeout_seconds);
  if (ssh_connect(session) != SSH_OK)
    throw std::runtime_error(std::string("backend connect: ") +
                             ssh_get_error(session));
  if (!verify_backend_host_key(session, backend))
    throw std::runtime_error("backend host key pin mismatch");

  int result = SSH_AUTH_ERROR;
  const auto retry_auth = [](auto&& operation) {
    const auto deadline =
        std::chrono::steady_clock::now() + std::chrono::seconds(60);
    int value;
    do {
      value = operation();
      if (value != SSH_AUTH_AGAIN) return value;
      std::this_thread::sleep_for(std::chrono::milliseconds(2));
    } while (std::chrono::steady_clock::now() < deadline);
    return value;
  };
  if (const auto* password = std::get_if<PasswordCredential>(&credential)) {
    result = retry_auth([&] {
      return ssh_userauth_password(session, nullptr, password->password.c_str());
    });
  } else {
    const auto& private_key = std::get<PrivateKeyCredential>(credential);
    ssh_key key{};
    const char* passphrase =
        private_key.passphrase.empty() ? nullptr : private_key.passphrase.c_str();
    if (ssh_pki_import_privkey_base64(private_key.private_key_pem.c_str(),
                                     passphrase, nullptr, nullptr, &key) != SSH_OK)
      throw std::runtime_error("invalid backend private key");
    result = retry_auth(
        [&] { return ssh_userauth_publickey(session, nullptr, key); });
    ssh_key_free(key);
  }
  if (result != SSH_AUTH_SUCCESS)
    throw std::runtime_error(
        "backend authentication failed (code=" + std::to_string(result) +
        "): " + ssh_get_error(session));
}

int write_all(ssh_channel channel, std::string_view data) {
  std::size_t offset = 0;
  while (offset < data.size()) {
    const int count = ssh_channel_write(channel, data.data() + offset,
                                        static_cast<std::uint32_t>(
                                            data.size() - offset));
    if (count <= 0) return SSH_ERROR;
    offset += static_cast<std::size_t>(count);
  }
  return SSH_OK;
}

std::string policy_message(const RuleDecision& decision) {
  const auto prefix =
      decision.action == RuleAction::deny ? "\r\n[SSH Guardian] BLOCK: "
                                          : "\r\n[SSH Guardian] WARN: ";
  return prefix + (decision.message.empty() ? decision.rule_id : decision.message)
         + "\r\n";
}

}  // namespace

struct SshProxy::Impl {
  const Config& config;
  SessionRegistry& sessions;
  RuleEngine rules;
  AuditLog audit;
  CredentialProvider credentials;
  std::atomic_bool stopping{false};
  ssh_bind bind{nullptr};
  std::mutex workers_mutex;
  std::vector<std::thread> workers;
  std::atomic_uint64_t next_id{1};
  std::atomic_size_t active_sessions{0};

  Impl(const Config& cfg, SessionRegistry& registry)
      : config(cfg), sessions(registry), rules(cfg.rules), audit(cfg.audit_path),
        credentials(cfg) {}

  ~Impl() {
    stop();
    std::lock_guard lock(workers_mutex);
    for (auto& worker : workers)
      if (worker.joinable()) worker.join();
  }

  void stop() { stopping.store(true); }

  void authenticate_client(ssh_session client, std::string& principal,
                           std::string& local_user, const Backend*& backend,
                           std::string_view client_address) {
    bool authenticated = false;
    while (!authenticated && !stopping.load()) {
      ssh_message message = ssh_message_get(client);
      if (!message) throw std::runtime_error("client disconnected during auth");
      if (ssh_message_type(message) == SSH_REQUEST_AUTH &&
          ssh_message_subtype(message) == SSH_AUTH_METHOD_PASSWORD) {
        principal = ssh_message_auth_user(message);
        const auto [user, backend_id] = split_principal(principal);
        const char* password = ssh_message_auth_password(message);
        backend = find_backend(config, backend_id);
        if (backend && password &&
            credentials.verify_client(user, password, client_address)) {
          local_user = user;
          ssh_message_auth_reply_success(message, 0);
          authenticated = true;
        } else {
          ssh_message_reply_default(message);
        }
      } else {
        ssh_message_reply_default(message);
      }
      ssh_message_free(message);
    }
    if (!authenticated) throw std::runtime_error("client authentication failed");
  }

  void relay_shell(const std::string& id, const std::string& principal,
                   const std::string& client_address, const Backend& backend,
                   ssh_channel client,
                   ssh_channel upstream) {
    CommandDecoder decoder(config.max_line_bytes);
    std::array<char, 32768> buffer{};
    while (!stopping.load() && ssh_channel_is_open(client) &&
           ssh_channel_is_open(upstream) && !ssh_channel_is_eof(client) &&
           !ssh_channel_is_eof(upstream)) {
      bool progressed = false;
      const int from_client = ssh_channel_read_nonblocking(
          client, buffer.data(), static_cast<std::uint32_t>(buffer.size()), 0);
      if (from_client > 0) {
        progressed = true;
        for (int i = 0; i < from_client; ++i) {
          const char ch = buffer[static_cast<std::size_t>(i)];
          const auto lines = decoder.feed(std::string_view(&ch, 1));
          if (decoder.opaque()) {
            write_all(client,
                      "\r\n[SSH Guardian] BLOCK: 不支持的终端控制序列，"
                      "会话已关闭以防止策略绕过\r\n");
            return;
          }
          if (lines.empty()) {
            if (ch != '\r' && ch != '\n')
              write_all(upstream, std::string_view(&ch, 1));
            continue;
          }
          const auto& command = lines.front();
          RuleDecision decision = rules.evaluate(command);
          if (!command.empty() && command.back() == '\\') {
            decision = {RuleAction::deny, "multiline-command",
                        "禁止跨行命令以防止过滤规则绕过"};
          }
          audit.command(id, client_address, principal, backend.id, command,
                        decision);
          if (decision.action == RuleAction::deny) {
            write_all(upstream, "\x03");  // cancel buffered terminal input
            write_all(client, policy_message(decision));
          } else {
            if (decision.action == RuleAction::warn)
              write_all(client, policy_message(decision));
            write_all(upstream, "\r");
          }
        }
        sessions.add_bytes(id, static_cast<std::uint64_t>(from_client), 0);
      }
      for (int stream = 0; stream <= 1; ++stream) {
        const int from_backend = ssh_channel_read_nonblocking(
            upstream, buffer.data(), static_cast<std::uint32_t>(buffer.size()),
            stream);
        if (from_backend > 0) {
          progressed = true;
          const int written = stream == 0
              ? ssh_channel_write(client, buffer.data(), from_backend)
              : ssh_channel_write_stderr(client, buffer.data(), from_backend);
          if (written < 0) return;
          sessions.add_bytes(id, 0, static_cast<std::uint64_t>(from_backend));
        }
      }
      if (!progressed) std::this_thread::sleep_for(std::chrono::milliseconds(2));
    }
  }

  void handle_session(ssh_session raw_client) {
    struct ActiveGuard {
      std::atomic_size_t& count;
      ~ActiveGuard() { count.fetch_sub(1); }
    } active_guard{active_sessions};
    SessionHandle client;
    ssh_free(client.value);
    client.value = raw_client;
    const std::string id = std::to_string(next_id.fetch_add(1));
    const std::string client_address = peer_address(client.value);
    try {
      if (ssh_handle_key_exchange(client.value) != SSH_OK)
        throw std::runtime_error(std::string("key exchange: ") +
                                 ssh_get_error(client.value));
      std::string principal;
      std::string local_user;
      const Backend* backend{};
      authenticate_client(client.value, principal, local_user, backend,
                          client_address);

      const auto credential = credentials.fetch(*backend);
      SessionHandle upstream_session;
      if (!upstream_session.value) throw std::runtime_error("ssh_new failed");
      connect_backend(upstream_session.value, *backend, credential);

      const auto connected_at = now_iso8601();
      sessions.upsert({id, client_address, local_user, backend->id,
                       "authenticated", connected_at, 0, 0});
      ChannelHandle client_channel;
      ChannelHandle upstream_channel;
      upstream_channel.value = ssh_channel_new(upstream_session.value);
      if (!upstream_channel.value ||
          ssh_channel_open_session(upstream_channel.value) != SSH_OK)
        throw std::runtime_error("cannot open backend session channel");

      bool running = true;
      while (running && !stopping.load()) {
        ssh_message message = ssh_message_get(client.value);
        if (!message) break;
        const int type = ssh_message_type(message);
        const int subtype = ssh_message_subtype(message);
        if (type == SSH_REQUEST_CHANNEL_OPEN &&
            subtype == SSH_CHANNEL_SESSION && !client_channel.value) {
          client_channel.value =
              ssh_message_channel_request_open_reply_accept(message);
        } else if (type == SSH_REQUEST_CHANNEL && client_channel.value) {
          if (subtype == SSH_CHANNEL_REQUEST_PTY) {
            const char* term = ssh_message_channel_request_pty_term(message);
            const int width = ssh_message_channel_request_pty_width(message);
            const int height = ssh_message_channel_request_pty_height(message);
            if (ssh_channel_request_pty_size(upstream_channel.value,
                    term ? term : "xterm-256color", width, height) == SSH_OK)
              ssh_message_channel_request_reply_success(message);
          } else if (subtype == SSH_CHANNEL_REQUEST_SHELL) {
            if (ssh_channel_request_shell(upstream_channel.value) == SSH_OK) {
              ssh_message_channel_request_reply_success(message);
              sessions.upsert({id, client_address, local_user, backend->id,
                               "shell", connected_at, 0, 0});
              ssh_message_free(message);
              relay_shell(id, principal, client_address, *backend,
                          client_channel.value, upstream_channel.value);
              running = false;
              continue;
            }
          } else if (subtype == SSH_CHANNEL_REQUEST_EXEC) {
            const char* raw = ssh_message_channel_request_command(message);
            const std::string command = raw ? raw : "";
            const auto decision = rules.evaluate(command);
            audit.command(id, client_address, principal, backend->id, command,
                          decision);
            if (decision.action == RuleAction::deny) {
              ssh_message_channel_request_reply_success(message);
              write_all(client_channel.value, policy_message(decision));
              ssh_channel_request_send_exit_status(client_channel.value, 126);
              ssh_channel_send_eof(client_channel.value);
              running = false;
            } else if (ssh_channel_request_exec(upstream_channel.value,
                                                command.c_str()) == SSH_OK) {
              ssh_message_channel_request_reply_success(message);
              if (decision.action == RuleAction::warn)
                write_all(client_channel.value, policy_message(decision));
              ssh_message_free(message);
              relay_shell(id, principal, client_address, *backend,
                          client_channel.value, upstream_channel.value);
              ssh_channel_request_send_exit_status(
                  client_channel.value,
                  ssh_channel_get_exit_status(upstream_channel.value));
              running = false;
              continue;
            }
          } else {
            // SFTP, forwarding, agent forwarding and environment injection are
            // denied because they bypass command policy.
            ssh_message_reply_default(message);
          }
        } else {
          ssh_message_reply_default(message);
        }
        ssh_message_free(message);
      }
    } catch (const std::exception& e) {
      std::cerr << "session " << id << ": " << e.what() << '\n';
    }
    sessions.erase(id);
  }

  void run() {
    bind = ssh_bind_new();
    if (!bind) throw std::runtime_error("ssh_bind_new failed");
    const int port = config.listen_port;
    ssh_bind_options_set(bind, SSH_BIND_OPTIONS_BINDADDR,
                         config.listen_address.c_str());
    ssh_bind_options_set(bind, SSH_BIND_OPTIONS_BINDPORT, &port);
    ssh_bind_options_set(bind, SSH_BIND_OPTIONS_HOSTKEY,
                         config.host_key.string().c_str());
    if (ssh_bind_listen(bind) != SSH_OK)
      throw std::runtime_error(std::string("listen: ") + ssh_get_error(bind));
    ssh_bind_set_blocking(bind, 0);
    std::cout << "ssh: " << config.listen_address << ':' << config.listen_port
              << '\n';

    while (!stopping.load()) {
      if (active_sessions.load() >= config.max_sessions) {
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
        continue;
      }
      ssh_session accepted = ssh_new();
      if (!accepted) throw std::runtime_error("ssh_new failed");
      if (ssh_bind_accept(bind, accepted) != SSH_OK) {
        ssh_free(accepted);
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
        continue;
      }
      ssh_set_blocking(accepted, 1);
      active_sessions.fetch_add(1);
      std::lock_guard lock(workers_mutex);
      workers.emplace_back([this, accepted] { handle_session(accepted); });
    }
    ssh_bind_free(bind);
    bind = nullptr;
  }
};

SshProxy::SshProxy(const Config& config, SessionRegistry& sessions)
    : impl_(std::make_unique<Impl>(config, sessions)) {}
SshProxy::~SshProxy() = default;
void SshProxy::run() { impl_->run(); }
void SshProxy::stop() { impl_->stop(); }

}  // namespace guardian
