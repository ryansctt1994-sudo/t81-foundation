// Property + differential fuzz target for T81BigInt.
// Build as a libFuzzer target with -DT81_FUZZ_TARGET -fsanitize=fuzzer; otherwise a seeded
// standalone main runs it as a ctest regression test.
// - Signed operands of arbitrary size (the stock harness only builds non-negatives).
// - Ring identities, ordering, div/mod (Euclidean: 0 <= r < |b|), negation.
// - Differential vs __int128 on operands that fit in 62 bits, compared via to_string().
// - Unexpected exception types abort instead of being swallowed.
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <random>
#include <stdexcept>
#include <string>
#include <vector>

#include "t81/types/T81BigInt.hpp"

using t81::v1::T81BigInt;

namespace {
[[noreturn]] void fail(const char* what, const T81BigInt& a, const T81BigInt& b) {
  std::fprintf(stderr, "PROPERTY FAILED: %s\n a=%s\n b=%s\n", what, a.to_string().c_str(),
               b.to_string().c_str());
  std::abort();
}

#if defined(__SIZEOF_INT128__)
#define T81_HAVE_INT128 1
__extension__ typedef __int128 i128;
__extension__ typedef unsigned __int128 u128;

std::string i128_to_string(i128 v) {
  if (v == 0) return "0";
  bool neg = v < 0;
  u128 m = neg ? static_cast<u128>(-(v + 1)) + 1 : static_cast<u128>(v);
  std::string s;
  while (m) {
    s.insert(s.begin(), char('0' + int(m % 10)));
    m /= 10;
  }
  return neg ? "-" + s : s;
}
#endif

T81BigInt big_from_bytes(const uint8_t* d, size_t n) {
  if (n == 0) return T81BigInt(0);
  const bool neg = d[0] & 1;
  T81BigInt res(0), mult(1), base(256);
  for (size_t i = 1; i < n; ++i) {
    res = res + mult * T81BigInt(static_cast<std::int64_t>(d[i]));
    mult = mult * base;
  }
  return neg ? -res : res;
}

[[maybe_unused]] std::int64_t small_from_bytes(const uint8_t* d, size_t n) {
  std::uint64_t u = 0;
  for (size_t i = 0; i < n && i < 8; ++i) u |= std::uint64_t(d[i]) << (8 * i);
  std::int64_t v = static_cast<std::int64_t>(u >> 2);  // 62-bit magnitude range
  return (u & 1) ? -v : v;
}

void check_props(const T81BigInt& a, const T81BigInt& b) {
  const T81BigInt zero(0);
  if (!((a + b) - b == a)) fail("(a+b)-b == a", a, b);
  if (!(a + b == b + a)) fail("a+b == b+a", a, b);
  if (!(a * b == b * a)) fail("a*b == b*a", a, b);
  if (!(a - a == zero)) fail("a-a == 0", a, b);
  if (!(-(-a) == a)) fail("-(-a) == a", a, b);
  if (!(a + (-a) == zero)) fail("a+(-a) == 0", a, b);
  if (!(a * (b + T81BigInt(1)) == a * b + a)) fail("a*(b+1) == a*b+a", a, b);
  if ((a < b) + (b < a) + (a == b) != 1) fail("trichotomy", a, b);
  if (a.is_negative() != (a < zero)) fail("is_negative == (a<0)", a, b);
  if (!b.is_zero()) {
    auto [q, r] = T81BigInt::div_mod(a, b);
    if (!(q * b + r == a)) fail("q*b+r == a", a, b);
    if (r.is_negative() || !(r < b.abs())) fail("0 <= r < |b|", a, b);
    if (!(a / b == q) || !(a % b == r)) fail("operator/ % agree with div_mod", a, b);
    if (!((a * b) / b == a)) fail("(a*b)/b == a", a, b);
  }
}

#if defined(T81_HAVE_INT128)
void check_differential(std::int64_t x, std::int64_t y) {
  const T81BigInt a(x), b(y);
  const i128 X = x, Y = y;
  auto eq = [&](const char* op, const T81BigInt& got, i128 want) {
    if (got.to_string() != i128_to_string(want)) {
      std::fprintf(stderr, "DIFFERENTIAL FAILED: %s x=%lld y=%lld got=%s want=%s\n", op,
                   (long long)x, (long long)y, got.to_string().c_str(),
                   i128_to_string(want).c_str());
      std::abort();
    }
  };
  eq("x", a, X);
  eq("+", a + b, X + Y);
  eq("-", a - b, X - Y);
  eq("*", a * b, X * Y);
  if (y != 0) {
    i128 q = X / Y, r = X % Y;  // truncating; convert to Euclidean
    if (r < 0) {
      r += (Y < 0 ? -Y : Y);
      q += (Y < 0 ? 1 : -1);
    }
    eq("/", a / b, q);
    eq("%", a % b, r);
  }
}
#endif
}  // namespace

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
  if (size < 2) return 0;
  try {
#if defined(T81_HAVE_INT128)
    if (size >= 16) check_differential(small_from_bytes(data, 8), small_from_bytes(data + 8, 8));
#endif
    const size_t split = 1 + data[0] % (size - 1);
    check_props(big_from_bytes(data + 1, split - 1), big_from_bytes(data + split, size - split));
  } catch (const std::overflow_error&) {
  } catch (const std::domain_error&) {
  }
  return 0;
}

#ifndef T81_FUZZ_TARGET
int main() {
  std::mt19937 rng(81);
  std::uniform_int_distribution<std::size_t> len_dist(2, 96);
  std::uniform_int_distribution<int> byte_dist(0, 255);
  constexpr int kIterations = 3000;
  for (int i = 0; i < kIterations; ++i) {
    std::vector<uint8_t> data(len_dist(rng));
    for (auto& b : data) b = static_cast<uint8_t>(byte_dist(rng));
    LLVMFuzzerTestOneInput(data.data(), data.size());
  }
  std::printf("fuzz_bigint_props: %d seeded inputs passed\n", kIterations);
  return 0;
}
#endif
