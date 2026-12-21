# Infinit Code File Refactoring Rules

## 1. Purpose

Keep the Infinit codebase maintainable by reviewing large files and
separating code according to clear responsibilities. Refactoring must
preserve existing behavior and must not introduce unnecessary
architectural complexity.

## 2. File-Length Thresholds

Use line count as a review signal, not as an automatic command to split
a file.

-   **Under 500 lines:** No split is required based on line count alone.
    Review the file if it contains multiple unrelated responsibilities.
-   **500 lines or more:** The agent must assess whether the file should
    be split into cohesive components or implementation fragments.
-   **800 lines or more:** Splitting should be treated as a
    high-priority consideration. If the file remains intact, provide a
    concrete technical justification.
-   Do not split a file merely to meet a line-count target.

Count actual source lines consistently. Do not manipulate line counts
with artificial formatting, excessive blank lines, or compressed code.

## 3. Split by Responsibility

When splitting is appropriate:

-   Group code by feature, domain, algorithm, or responsibility.
-   Keep related functions, data structures, and helpers together.
-   Prefer cohesive modules with clear purpose and boundaries.
-   Avoid splitting a single logical algorithm across many tiny files
    without a clear benefit.
-   Avoid creating files that only forward calls or contain trivial
    wrappers unless required by the architecture.
-   Preserve readability and discoverability.

## 4. Preserve Behavior and Interfaces

Refactoring must be behavior-preserving unless the user explicitly
authorizes functional changes.

Do not unintentionally change:

-   Public APIs or exported symbols.
-   C++ ABI or FFI contracts between C++ and Dart/Flutter.
-   Function signatures, data layouts, symbol names, or linkage.
-   Mathematical algorithms, solution semantics, result formats, or
    step-by-step explanations.
-   Error handling, validation rules, or existing edge-case behavior.

For C++ code, carefully check namespace scope, internal linkage, symbol
duplication, header dependencies, and build-system configuration.

## 5. Implementation Files and `.inc` Fragments

-   Implementation code lives in real `.cpp` translation units under its
    mathematical domain (`core/src/foundation/`, `analysis/`,
    `differential_equations/`, `geometry/`, `algebra/`,
    `discrete_mathematics/`, `probability/`, `statistics/`, `visualization/`,
    `workbenches/`, `api/`, and the matching calc-kernel branches) with a
    per-domain `internal.hpp` for declarations shared inside that domain
    (for example `core/src/differential_equations/ode/*.cpp` and
    `core/src/differential_equations/ode/internal.hpp`). Include internal
    headers by their root-qualified domain path from `core/src`.
-   Do not add `.inc` implementation fragments or pure-include facade
    `.cpp` files. `scripts/audit/check_sources.sh` rejects every `.inc`
    except the test fixture `core/test/sweep_cases.inc`.
-   Keep public entry/dispatch files as real translation units. Put private
    cross-TU helpers, types, and constants in a hidden `*_detail` namespace;
    preserve public namespaces, signatures, exported symbols, and the C ABI.
-   Do not hoist implementation-only classes into `internal.hpp`. Keep their
    class bodies in the owning `.cpp` and expose only the minimal hidden
    factory or helper declaration needed by the entry translation unit.
-   Register every new `.cpp` in the matching domain source list in
    `core/CMakeLists.txt` or `core/calc_kernel/CMakeLists.txt`. Core and
    calc-kernel domains build as OBJECT libraries compiled once and linked
    into both static and shared `odecore`; keep scanner/ONNX/OpenCV compile
    definitions and include directories scoped to the scanner objects and
    calc-kernel include directories scoped to the API objects.
-   Any structural move must be verified with the project build, `ctest`,
    the audit guards (including `check_sources.sh`), and a comparison of the
    shared library's exported symbols.

## 6. Apply the Rules to Tests

Large test files must also be reviewed using the same thresholds.

-   Organize tests by feature, algorithm, or behavior.
-   Keep regression tests for previously fixed bugs.
-   Preserve coverage when moving tests; do not delete or weaken tests
    merely to simplify a refactor.
-   Avoid excessive fragmentation of test suites.

## 7. Required Verification

After each meaningful refactoring step:

1.  Review the diff and confirm that the change is structural rather
    than functional.
2.  Run the relevant formatter and static analysis tools, where
    configured.
3.  Build the affected targets.
4.  Run relevant unit, regression, and integration tests.
5.  For mathematical code, run applicable symbolic or numerical
    verification tests, including residual checks where appropriate.
6.  Verify Flutter/Dart ↔ C++ FFI integration when affected.
7.  Report the commands executed and their actual results.

Do not claim that a build or test passed if it was not run. If
verification cannot be completed, state exactly what remains unverified.

## 8. Safe Refactoring Workflow

-   Make small, reviewable changes rather than performing a broad
    rewrite.
-   Inspect dependencies and call sites before moving code.
-   Refactor one cohesive area at a time.
-   Avoid unrelated cleanup, feature additions, or behavior changes in
    the same patch.
-   Keep names descriptive and consistent with existing project
    conventions.
-   If the correct split is uncertain or could affect architecture, ask
    the user before proceeding.
-   If a file is already well-organized and cohesive, it may remain
    above the threshold with a clear justification.

## 9. Completion Report

For each refactoring task, report:

-   Files reviewed and files split.
-   The responsibility-based rationale for each split.
-   Any interfaces or build configuration affected.
-   Verification commands run and their outcomes.
-   Any remaining risks or unverified areas.

## Core Rule

**500 lines triggers a review; 800 lines triggers a high-priority
review. Neither threshold justifies an arbitrary split. Maintainability,
cohesion, and behavior preservation take precedence over line count.**
