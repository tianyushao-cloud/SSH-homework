#include "guardian/rule_engine.hpp"

namespace guardian {

RuleEngine::RuleEngine(const std::vector<RuleConfig>& rules) {
  rules_.reserve(rules.size());
  for (const auto& rule : rules)
    rules_.push_back({rule, std::regex(rule.pattern, std::regex::ECMAScript |
                                                   std::regex::icase)});
}

RuleDecision RuleEngine::evaluate(std::string_view command) const {
  const std::string text(command);
  RuleDecision best;
  for (const auto& rule : rules_) {
    if (!std::regex_search(text, rule.regex)) continue;
    RuleDecision candidate{rule.config.action, rule.config.id,
                           rule.config.message};
    if (candidate.action == RuleAction::deny) return candidate;
    if (candidate.action == RuleAction::warn &&
        best.action == RuleAction::allow)
      best = std::move(candidate);
  }
  return best;
}

}  // namespace guardian
