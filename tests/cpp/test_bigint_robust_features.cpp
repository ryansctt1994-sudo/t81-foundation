#include <cassert>
#include <iostream>
#include <string>
#include <vector>
#include "t81/bigint.hpp"

using namespace t81::v1;

void test_division_features() {
  T81BigInt a(7625597484987LL);
  T81BigInt b(2);
  T81BigInt q = a / b;
  T81BigInt r = a % b;

  assert(q.to_int64() == 3812798742493LL);
  assert(r.to_int64() == 1LL);

  T81BigInt aa = a * a;
  T81BigInt q2 = aa / a;
  assert(q2 == a);
}

void test_gcd_features() {
  T81BigInt a(12);
  T81BigInt b(18);
  T81BigInt g = T81BigInt::gcd(a, b);
  assert(g.to_int64() == 6);
}

void test_string_features() {
  T81BigInt a(81);
  std::string s = a.to_base81_string();
  assert(s == "10");
  T81BigInt b = T81BigInt::from_base81_string("10");
  assert(b == a);
}

void test_compat_api() {
  T81BigInt a = T81BigInt::from_i64(10);
  T81BigInt b = T81BigInt::from_i64(20);

  assert(T81BigInt::add(a, b).to_int64() == 30);
  assert(T81BigInt::sub(b, a).to_int64() == 10);
  assert(T81BigInt::mul(a, b).to_int64() == 200);
  assert(T81BigInt::div(b, a).to_int64() == 2);
  assert(T81BigInt::mod(b, a).to_int64() == 0);
  assert(T81BigInt::cmp(a, b) == -1);
}

// Regression: adding two large negative single-limb values went through the
// near-capacity fallback, which dropped the sign. Found by fuzz_bigint_libfuzzer
// once assertions were enabled. Operands are from the minimized crash input.
static T81BigInt from_decimal(const std::string& s) {
  T81BigInt r(0), ten(10);
  const bool neg = !s.empty() && s[0] == '-';
  for (size_t i = neg ? 1 : 0; i < s.size(); ++i) r = r * ten + T81BigInt(s[i] - '0');
  return neg ? -r : r;
}

void test_large_negative_single_limb_add() {
  const T81BigInt x = from_decimal("78535695123576131511604129198621932836");
  const T81BigInt y = from_decimal("98195604137696590602404830391080981877");
  const std::string sum = "176731299261272722114008959589702914713";
  assert((x + y).to_string() == sum);
  T81BigInt neg_sum = (-x) + (-y);
  assert(neg_sum.is_negative());
  assert(neg_sum.to_string() == "-" + sum);
  assert(((-x) - y) == neg_sum);
  assert((neg_sum + x + y).is_zero());
  (void)neg_sum;
}

int main() {
  test_division_features();
  test_gcd_features();
  test_string_features();
  test_compat_api();
  test_large_negative_single_limb_add();
  std::cout << "Robust BigInt Features Tests Passed" << std::endl;
  return 0;
}
