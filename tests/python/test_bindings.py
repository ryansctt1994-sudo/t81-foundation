import sys
import os

import pytest

for _p in ("build", os.path.join("build", "lib")):
    sys.path.append(os.path.abspath(_p))
t81_python = pytest.importorskip("t81_python", reason="t81_python bindings not built (requires pybind11)")

def test_t81int():
    a = t81_python.T81Int(42)
    b = t81_python.T81Int(10)
    c = a + b
    print(f"42 + 10 = {c}")
    # Repr test
    print(f"Repr: {repr(a)}")

def test_t729tensor():
    t = t81_python.T729DynamicTensor([2, 2], [1.0, 2.0, 3.0, 4.0])
    print(f"Tensor shape: {t.shape}")
    print(f"Tensor data: {t.data}")
    assert t.shape == [2, 2]
    assert t.data == [1.0, 2.0, 3.0, 4.0]

def test_vm():
    source = """
    fn main() -> i32 {
        var x = 10;
        var y = 20;
        return x + y;
    }
    """
    assert t81_python.compile_and_run(source) == 30

    vm_temp = t81_python.make_interpreter_vm()
    program = t81_python.compile(source)
    ret_reg = program.entry_result_register
    assert ret_reg is not None
    vm_temp.load_program(program)
    vm_temp.run_to_halt()
    result = vm_temp.get_register(ret_reg)
    print(f"VM result: {result}")
    print("Trace:")
    for t in vm_temp.trace:
        print(f"  {t}")

    assert result == 30

    # Test explicit VM usage and register mutation
    program = t81_python.compile(source)
    vm = t81_python.make_interpreter_vm()
    vm.load_program(program)

    # Mutate register before running (though it will be overwritten by the program)
    vm.set_register(1, 100)
    print(f"R1 before run: {vm.get_register(1)}")
    assert vm.get_register(1) == 100

    vm.run_to_halt()
    print(f"R{ret_reg} after run: {vm.get_register(ret_reg)}")
    assert vm.get_register(ret_reg) == 30

    # Check axion log for mutation
    print("Axion Log:")
    for entry in vm.axion_log:
        print(f"  {entry}")

    mutation_found = any("register mutation R1" in entry for entry in vm.axion_log)
    assert mutation_found

def test_compile_and_run_without_main_raises():
    program = t81_python.compile("fn helper() -> i32 { return 1; }")
    assert program.entry_result_register is None
    with pytest.raises(RuntimeError, match="no main entry point"):
        t81_python.compile_and_run("fn helper() -> i32 { return 1; }")


if __name__ == "__main__":
    test_t81int()
    test_t729tensor()
    test_vm()
    print("All Python binding tests passed!")
