#include "guardian/command_decoder.hpp"
#include "guardian/rule_engine.hpp"
#include <cstdlib>
#include <iostream>

using namespace guardian;

static void require(bool value, const char* message) {
  if (!value) {
    std::cerr << "FAIL: " << message << '\n';
    std::exit(1);
  }
}

int main() {
  RuleEngine rules({
      {"deny-rm", R"((^|[;&|]\s*)rm\s+-rf\s+/)", RuleAction::deny, "blocked"},
      {"warn-sudo", R"((^|\s)sudo(\s|$))", RuleAction::warn, "warn"},
  });
  require(rules.evaluate("echo ok").action == RuleAction::allow, "allow");
  require(rules.evaluate("rm -rf /").action == RuleAction::deny, "deny");
  require(rules.evaluate("echo x; rm -rf /tmp").action == RuleAction::deny,
          "compound deny");
  require(rules.evaluate("sudo id").action == RuleAction::warn, "warn");
  RuleEngine precedence({
      {"warn-all", R"(rm)", RuleAction::warn, "warn"},
      {"deny-rm", R"(rm\s+-rf)", RuleAction::deny, "deny"},
  });
  require(precedence.evaluate("rm -rf /tmp").action == RuleAction::deny,
          "deny must take precedence over warn");

  CommandDecoder decoder(64);
  auto first = decoder.feed("echx\b");
  require(first.empty(), "partial line");
  auto second = decoder.feed("o ok\r\nwhoami\n");
  require(second.size() == 2, "line count");
  require(second[0] == "echo ok", "backspace");
  require(second[1] == "whoami", "lf");

  CommandDecoder opaque(64);
  opaque.feed("\x1b[A");
  require(opaque.opaque(), "escape sequence must become opaque");
  std::cout << "all tests passed\n";
}
