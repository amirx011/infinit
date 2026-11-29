# Baseline before the bug hunt

Measured on the feature branch before phase 1 changes:

- `ctest --test-dir core/build`: 266 tests, all passing (includes 250 sweep
  cases).
- `python3 -m pytest -q` (python/): 726 tests, all passing.
- `python/tests/compare_cpp.py`: 68 cross-check cases, all passing.
- `flutter analyze`: no issues; `flutter test`: 373 tests, all passing.
- ODE classification on the new 406-case corpus: 90.8% before the fixes.

Note: the 266 count includes the 250 one-per-case sweep tests.
