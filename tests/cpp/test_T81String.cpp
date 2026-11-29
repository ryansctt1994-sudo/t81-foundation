#include <cassert>
#include <iostream>
#include "t81/types/T81String.hpp"

using namespace t81;

int main() {
  std::cout << "Running T81String tests...\n";

  // Construction
  [[maybe_unused]] T81String empty;
  assert(empty.empty());
  assert(empty.length() == 0);

  T81String hello("Hello");
  assert(!hello.empty());
  assert(hello.length() == 5);

  // Construction from string
  T81String lit("World");
  assert(lit.length() == 5);

  // Concatenation
  T81String space(" ");
  [[maybe_unused]] T81String combined = hello + space + lit;
  assert(combined.length() == hello.length() + 1 + lit.length());

  // Comparison
  T81String hello2("Hello");
  assert(hello == hello2);
  assert(hello != lit);

  // Hash
  assert(hello.hash() == hello2.hash());
  assert(hello.hash() != lit.hash());

  // String view access
  [[maybe_unused]] std::string_view sv = hello.sv();
  assert(sv == "Hello");

  // Printable bytes are preserved and nonprintable bytes become spaces.
  const T81String mixed("aZ 42!?~\t\n");
  assert(mixed.sv() == "aZ 42!?~  ");

  std::cout << "All T81String tests PASSED!\n";
  return 0;
}
