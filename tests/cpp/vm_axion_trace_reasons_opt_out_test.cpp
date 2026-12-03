// Engines that do not read SyscallContext::trace_reasons can opt out of having it populated.
// Building it copies a view of every prior axion_log entry per step, which made long runs
// O(steps^2) under the default allow-all engine (20k steps ~10s, 40k steps ~44s in Release).
#include <cstddef>
#include <iostream>
#include <memory>

#include "t81/axion/engine.hpp"
#include "t81/isa/program.hpp"
#include "t81/vm/vm.hpp"

namespace {
int failures = 0;

void expect(bool cond, const char* msg) {
  if (!cond) {
    std::cerr << "vm_axion_trace_reasons_opt_out_test failure: " << msg << "\n";
    ++failures;
  }
}

struct Observed {
  std::size_t calls = 0;
  std::size_t max_trace_reasons = 0;
};

class RecordingEngine : public t81::axion::Engine {
public:
  RecordingEngine(Observed* out, bool wants) : out_(out), wants_(wants) {}
  t81::axion::Verdict evaluate(const t81::axion::SyscallContext& ctx) override {
    ++out_->calls;
    if (ctx.trace_reasons.size() > out_->max_trace_reasons) {
      out_->max_trace_reasons = ctx.trace_reasons.size();
    }
    return {t81::axion::VerdictKind::Allow, "recording engine"};
  }
  [[nodiscard]] bool wants_trace_reasons() const override { return wants_; }

private:
  Observed* out_;
  bool wants_;
};

// A short counted loop: r1 = 30; loop { r1 = r1 - r2(=1); if r1 > 0 jump loop } halt.
t81::tisc::Program counted_loop() {
  using t81::tisc::Opcode;
  t81::tisc::Program p;
  p.insns = {
      {Opcode::LoadImm, 1, 30, 0},        // 0
      {Opcode::LoadImm, 2, 1, 0},         // 1
      {Opcode::LoadImm, 3, 0, 0},         // 2
      {Opcode::Sub, 1, 1, 2},             // 3
      {Opcode::Cmp, 1, 3, 0},             // 4
      {Opcode::JumpIfPositive, 3, 0, 0},  // 5
      {Opcode::Halt, 0, 0, 0},            // 6
  };
  return p;
}

std::size_t run(Observed* obs, bool wants) {
  auto vm = t81::vm::make_interpreter_vm(std::make_unique<RecordingEngine>(obs, wants));
  vm->load_program(counted_loop());
  auto r = vm->run_to_halt();
  expect(r.has_value(), "counted loop should halt cleanly");
  expect(vm->state().contexts[0].registers[1] == 0, "loop should count r1 down to 0");
  return vm->state().axion_log.size();
}
}  // namespace

int main() {
  // Built-in engines that ignore trace history opt out.
  expect(!t81::axion::make_allow_all_engine()->wants_trace_reasons(),
         "allow-all engine should not request trace_reasons");
  expect(!t81::axion::make_instruction_counting_engine(10)->wants_trace_reasons(),
         "instruction-counting engine should not request trace_reasons");

  // Default (opted-in) custom engine still receives the full history.
  Observed in;
  const std::size_t log_in = run(&in, /*wants=*/true);
  expect(in.calls > 0, "engine should be consulted");
  expect(log_in > 1, "run should produce axion_log history");
  expect(in.max_trace_reasons > 0, "opted-in engine should see trace history");

  // Opted-out engine is consulted just as often but never receives the history.
  Observed out;
  const std::size_t log_out = run(&out, /*wants=*/false);
  expect(out.calls == in.calls, "opt-out must not change how often the engine is consulted");
  expect(log_out == log_in, "opt-out must not change the axion_log itself");
  expect(out.max_trace_reasons == 0, "opted-out engine should receive empty trace_reasons");

  if (failures == 0) std::cout << "vm_axion_trace_reasons_opt_out_test passed\n";
  return failures == 0 ? 0 : 1;
}
