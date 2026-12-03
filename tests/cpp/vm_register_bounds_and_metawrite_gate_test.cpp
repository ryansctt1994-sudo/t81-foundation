// Register-index bounds must trap (not touch memory), and an Axion Deny on METAWRITE
// must stop the write. Each negative case has a positive control showing the same
// program does perform the effect when it is allowed.
#include <cstdint>
#include <iostream>
#include <memory>
#include <string>

#include "t81/axion/engine.hpp"
#include "t81/axion/reasons.hpp"
#include "t81/isa/program.hpp"
#include "t81/vm/state.hpp"
#include "t81/vm/vm.hpp"

namespace {
int failures = 0;

void expect(bool cond, const std::string& msg) {
  if (!cond) {
    std::cerr << "vm_register_bounds_and_metawrite_gate_test failure: " << msg << "\n";
    ++failures;
  }
}

class DenyMetaWriteEngine : public t81::axion::Engine {
public:
  t81::axion::Verdict evaluate(const t81::axion::SyscallContext& ctx) override {
    if (ctx.syscall == t81::axion::reasons::kMetaWrite) {
      return {t81::axion::VerdictKind::Deny, "test: deny METAWRITE"};
    }
    return {t81::axion::VerdictKind::Allow, "test: allow"};
  }
};

using t81::tisc::Opcode;

void check_register_index_traps(std::int32_t reg, const std::string& label) {
  t81::tisc::Program p;
  p.insns = {{Opcode::LoadImm, reg, 5, 0}, {Opcode::Halt, 0, 0, 0}};
  auto vm = t81::vm::make_interpreter_vm();
  vm->load_program(p);
  auto r = vm->run_to_halt();
  expect(!r.has_value(), label + ": out-of-range register should trap");
  if (!r.has_value()) {
    expect(r.error() == t81::vm::Trap::DecodeFault, label + ": expected DecodeFault");
  }
}

t81::tisc::Program metawrite_register_program() {
  // r1 = 77; r2 = 5; MetaWrite(value=r1, segment=Registers, addr=r2) => r5 = 77
  t81::tisc::Program p;
  p.insns = {
      {Opcode::LoadImm, 1, 77, 0},
      {Opcode::LoadImm, 2, 5, 0},
      {Opcode::MetaWrite, 1, static_cast<std::int64_t>(t81::vm::MemorySegmentKind::Registers), 2},
      {Opcode::Halt, 0, 0, 0},
  };
  return p;
}
}  // namespace

int main() {
  {
    // Positive control: the last valid register is writable.
    auto vm = t81::vm::make_interpreter_vm();
    t81::tisc::Program probe;
    probe.insns = {{Opcode::Halt, 0, 0, 0}};
    vm->load_program(probe);
    const auto n = static_cast<std::int32_t>(vm->state().contexts[0].registers.size());
    expect(n > 1, "register file should not be empty");

    t81::tisc::Program p;
    p.insns = {{Opcode::LoadImm, n - 1, 5, 0}, {Opcode::Halt, 0, 0, 0}};
    auto ok_vm = t81::vm::make_interpreter_vm();
    ok_vm->load_program(p);
    expect(ok_vm->run_to_halt().has_value(), "last register should be writable");
    expect(ok_vm->state().contexts[0].registers[static_cast<std::size_t>(n - 1)] == 5,
           "last register should hold the loaded value");

    check_register_index_traps(n, "register == size");
    check_register_index_traps(-1, "register == -1");
  }

  {
    // Positive control: with the default engine the MetaWrite takes effect.
    auto vm = t81::vm::make_interpreter_vm();
    vm->load_program(metawrite_register_program());
    expect(vm->run_to_halt().has_value(), "allowed MetaWrite should halt cleanly");
    expect(vm->state().contexts[0].registers[5] == 77, "allowed MetaWrite should set r5");
  }

  {
    // An Axion Deny on METAWRITE must trap and leave the target untouched.
    auto vm = t81::vm::make_interpreter_vm(std::make_unique<DenyMetaWriteEngine>());
    vm->load_program(metawrite_register_program());
    auto r = vm->run_to_halt();
    expect(!r.has_value(), "denied MetaWrite should trap");
    if (!r.has_value()) {
      expect(r.error() == t81::vm::Trap::SecurityFault, "denied MetaWrite: expected SecurityFault");
    }
    expect(vm->state().contexts[0].registers[5] != 77, "denied MetaWrite must not write r5");
  }

  if (failures == 0) std::cout << "vm_register_bounds_and_metawrite_gate_test passed\n";
  return failures == 0 ? 0 : 1;
}
