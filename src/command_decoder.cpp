#include "guardian/command_decoder.hpp"
#include <stdexcept>

namespace guardian {

CommandDecoder::CommandDecoder(std::size_t max_line_bytes) : limit_(max_line_bytes) {
  if (limit_ == 0) throw std::invalid_argument("line limit must be positive");
}

std::vector<std::string> CommandDecoder::feed(std::string_view bytes) {
  std::vector<std::string> lines;
  for (unsigned char ch : bytes) {
    if (ch == '\n' && saw_cr_) {
      saw_cr_ = false;
      continue;
    }
    saw_cr_ = false;
    if (ch == '\r' || ch == '\n') {
      lines.push_back(pending_);
      pending_.clear();
      saw_cr_ = ch == '\r';
    } else if (ch == 0x08 || ch == 0x7f) {
      if (!pending_.empty()) pending_.pop_back();
    } else if (ch == 0x1b || (ch < 0x20 && ch != '\t')) {
      opaque_ = true;
    } else {
      if (pending_.size() >= limit_) {
        opaque_ = true;
        pending_.clear();
      } else {
        pending_.push_back(static_cast<char>(ch));
      }
    }
  }
  return lines;
}

std::string CommandDecoder::take_pending() {
  std::string out = std::move(pending_);
  pending_.clear();
  return out;
}

}  // namespace guardian

