import os
import sys

import pytest

for _p in ("build", os.path.join("build", "lib")):
    sys.path.append(os.path.abspath(_p))
t81_python = pytest.importorskip("t81_python", reason="t81_python bindings not built (requires pybind11)")


def test_tensor_bindings_roundtrip():
    val1 = t81_python.T81Int(10)
    val2 = t81_python.T81Int(20)
    assert str(val1 + val2) == str(t81_python.T81Int(30))

    t1 = t81_python.Tensor1D3(t81_python.T81Int(5))
    assert t1.size() == 3
    assert str(t1[0]) == str(t81_python.T81Int(5))

    t2 = t81_python.Tensor2D33(t81_python.T81Int(1))
    t2[1, 1] = t81_python.T81Int(42)
    assert str(t2[1, 1]) == str(t81_python.T81Int(42))
    t3 = t2 + t2
    assert str(t3[1, 1]) == str(t81_python.T81Int(84))
