"""Run actual pool lookup/range guards/prefetch queueing with fake GPU/background dependencies: tests/test_import_windows.py,
the one kept up with vk_memory.cpp (this copy, from before the tests moved there, runs it).

python nx2/test_import_windows.py [--cxx clang++]
"""
import runpy
import sys
from pathlib import Path

RUN_ALL_ARGS = ["--cxx", "g++"]

if __name__ == "__main__":
    test = Path(__file__).resolve().parents[1] / "tests" / "test_import_windows.py"
    sys.argv[0] = str(test)
    runpy.run_path(str(test), run_name="__main__")
