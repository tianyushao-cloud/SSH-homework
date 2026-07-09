#include "guardian/credential_provider.hpp"
#include <httplib.h>
#include <nlohmann/json.hpp>
#include <stdexcept>

namespace guardian {

CredentialProvider::CredentialProvider(const Config& config)
    : rpc_url_(config.credential_rpc_url), rpc_token_(config.credential_rpc_token) {}

bool CredentialProvider::verify_client(std::string_view username,
                                       std::string_view password,
                                       std::string_view client_address) const {
  if (rpc_url_.empty()) return false;
  httplib::Client client(rpc_url_);
  client.set_connection_timeout(10);
  client.set_read_timeout(10);
  httplib::Headers headers{{"Authorization", "Bearer " + rpc_token_}};
  nlohmann::json request{{"username", username}, {"password", password},
                         {"client_address", client_address}};
  const auto response = client.Post("/v1/client-auth/verify", headers,
                                    request.dump(), "application/json");
  if (!response || response->status != 200) return false;
  const auto body = nlohmann::json::parse(response->body, nullptr, false);
  return !body.is_discarded() && body.value("allowed", false);
}

Credential CredentialProvider::fetch(const Backend& backend) const {
  if (rpc_url_.empty())
    throw std::runtime_error("credential RPC URL is not configured");
  httplib::Client client(rpc_url_);
  client.set_connection_timeout(10);
  client.set_read_timeout(10);
  httplib::Headers headers{{"Authorization", "Bearer " + rpc_token_}};
  nlohmann::json request{{"credential_ref", backend.credential_ref},
                         {"backend_id", backend.id}};
  const auto response =
      client.Post("/v1/credentials/resolve", headers, request.dump(),
                  "application/json");
  if (!response || response->status != 200)
    throw std::runtime_error("credential RPC failed");
  const auto body = nlohmann::json::parse(response->body);
  const std::string type = body.at("type");
  if (type == "password")
    return PasswordCredential{body.at("password")};
  if (type == "private_key")
    return PrivateKeyCredential{body.at("private_key_pem"),
                                body.value("passphrase", "")};
  throw std::runtime_error("unsupported credential type");
}

}  // namespace guardian
