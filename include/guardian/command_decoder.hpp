#pragma once

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace guardian {

// A conservative interactive-shell line decoder. It understands CR/LF and
// backspace, rejects control-rich/full-screen input, and caps buffered bytes.
class CommandDecoder {
 public:
  explicit CommandDecoder(std::size_t max_line_bytes);
  std::vector<std::string> feed(std::string_view bytes);
  bool opaque() const noexcept { return opaque_; }
  std::string take_pending();

 private:
  std::size_t limit_;
  std::string pending_;
  bool saw_cr_{false};
  bool opaque_{false};
};

}  // namespace guardian

