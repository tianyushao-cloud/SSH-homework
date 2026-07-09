#pragma once

#include "guardian/config.hpp"
#include <string>
#include <string_view>
#include <variant>

namespace guardian {

struct PasswordCredential { std::string password; };
struct PrivateKeyCredential {
  std::string private_key_pem;
  std::string passphrase;
};
using Credential = std::variant<PasswordCredential, PrivateKeyCredential>;

class CredentialProvider {
 public:
  explicit CredentialProvider(const Config& config);
  bool verify_client(std::string_view username, std::string_view password,
                     std::string_view client_address) const;
  Credential fetch(const Backend& backend) const;

 private:
  std::string rpc_url_;
  std::string rpc_token_;
};

}  // namespace guardian
