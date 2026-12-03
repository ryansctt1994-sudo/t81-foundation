#pragma once

#include <memory>
#include "t81/axion/context.hpp"
#include "t81/axion/verdict.hpp"

namespace t81::axion {
class Engine {
public:
  virtual ~Engine() = default;
  virtual Verdict evaluate(const SyscallContext& context) = 0;
  // Whether evaluate() reads SyscallContext::trace_reasons. Populating it copies a view of
  // every prior axion_log entry on every step (O(steps^2) over a run), so engines that never
  // inspect trace history should return false. Defaults to true to preserve behaviour for
  // existing custom engines.
  [[nodiscard]] virtual bool wants_trace_reasons() const { return true; }
};

std::unique_ptr<Engine> make_allow_all_engine();
std::unique_ptr<Engine> make_instruction_counting_engine(std::size_t max_instructions);
}  // namespace t81::axion
