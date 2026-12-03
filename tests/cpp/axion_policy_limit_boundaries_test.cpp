// Exact-boundary checks for Axion resource limits, on both evaluation paths:
// the structured Policy fields and the compiled policy bytecode.
// A limit N allows usage == N and denies N + 1.
#include <functional>
#include <iostream>
#include <string>

#include "t81/axion/policy.hpp"
#include "t81/axion/policy_engine.hpp"

using namespace t81::axion;

namespace {
int failures = 0;

void expect(bool cond, const std::string& msg) {
  if (!cond) {
    std::cerr << "axion_policy_limit_boundaries_test failure: " << msg << "\n";
    ++failures;
  }
}

VerdictKind evaluate(const std::string& dsl, bool bytecode,
                     const std::function<void(SyscallContext&)>& setup) {
  auto parsed = parse_policy(dsl);
  expect(parsed.has_value(), "parse_policy failed for " + dsl);
  if (!parsed.has_value()) return VerdictKind::Deny;
  Policy policy = std::move(parsed.value());
  if (bytecode) {
    policy.compile_to_bytecode();
    expect(!policy.bytecode.empty(), "bytecode should be emitted for " + dsl);
  } else {
    expect(policy.bytecode.empty(), "structured path expects no bytecode for " + dsl);
  }
  PolicyEngine engine(std::move(policy));
  SyscallContext ctx{};
  ctx.current_tier = 1;
  setup(ctx);
  return engine.evaluate(ctx).kind;
}

void check_boundary(const std::string& clause, std::size_t limit,
                    const std::function<void(SyscallContext&, std::size_t)>& set) {
  const std::string dsl = "(policy (tier 1) (" + clause + " " + std::to_string(limit) + "))";
  for (bool bytecode : {false, true}) {
    const std::string path = bytecode ? " [bytecode]" : " [structured]";
    const auto at = evaluate(dsl, bytecode, [&](SyscallContext& c) { set(c, limit); });
    const auto over = evaluate(dsl, bytecode, [&](SyscallContext& c) { set(c, limit + 1); });
    expect(at == VerdictKind::Allow, clause + " should allow usage == limit" + path);
    expect(over == VerdictKind::Deny, clause + " should deny usage == limit + 1" + path);
  }
}
}  // namespace

int main() {
  check_boundary("max-instructions", 10,
                 [](SyscallContext& c, std::size_t v) { c.instruction_count = v; });
  check_boundary("max-stack", 100, [](SyscallContext& c, std::size_t v) { c.stack_usage = v; });
  check_boundary("max-recursion", 4,
                 [](SyscallContext& c, std::size_t v) { c.recursion_depth = v; });

  if (failures == 0) std::cout << "axion_policy_limit_boundaries_test passed\n";
  return failures == 0 ? 0 : 1;
}
