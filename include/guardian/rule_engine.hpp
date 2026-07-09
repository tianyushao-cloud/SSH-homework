#pragma once

#include "guardian/config.hpp"
#include <regex>
#include <string_view>
#include <vector>

namespace guardian {

class RuleEngine {
 public:
  explicit RuleEngine(const std::vector<RuleConfig>& rules);
  RuleDecision evaluate(std::string_view command) const;

 private:
  struct CompiledRule {
    RuleConfig config;
    std::regex regex;
  };
  std::vector<CompiledRule> rules_;
};

}  // namespace guardian

