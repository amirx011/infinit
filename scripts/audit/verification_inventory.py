#!/usr/bin/env python3
"""Dynamic verification inventory and skip audit.

Scans the repository test sources (``core/test``, ``core/calc_kernel/test``,
``python/``, ``app/test``) together with the built CTest and pytest
collections, and writes a machine-readable JSON report to git-ignored
``reports/``.  Nothing here maintains a hand-written table: counts and skip
sites are recomputed from the current tree and environment on every run.

Exit codes follow the harness contract: 0 pass, 2 environment/setup error.
"""

from __future__ import annotations

import argparse
import collections
import datetime as _dt
import importlib.metadata
import importlib.util
import json
import os
import pathlib
import platform
import re
import shutil
import subprocess
import sys

ROOT = pathlib.Path(__file__).resolve().parents[2]
DEFAULT_OUT = ROOT / "reports" / "verification_inventory.json"
DEFAULT_BASELINE_LOG = ROOT / "reports" / "baseline_run_tests.log"

DOMAIN_DESCRIPTIONS = {
    "linear_algebra": "Linear algebra workbenches and numeric decompositions",
    "ode": "Ordinary differential equations and numerical ODE solvers",
    "calculus": "Calculus: derivatives, integrals, limits, series and applications",
    "algebra_parser": "Expression/ODE parser, AST, simplification and LaTeX conversion",
    "geometry": "Plane, solid, analytic, projective and differential geometry",
    "pde_bvp_dynamical_transforms": (
        "PDE, boundary value problems, dynamical systems and integral transforms"
    ),
    "discrete_probability_statistics": (
        "Discrete mathematics, probability and statistics"
    ),
    "abi_ffi_auxiliary": (
        "C ABI / FFI boundaries and auxiliary repository tooling "
        "(assistant bridge, scanner bridge, i18n/licence/catalog/version guards)"
    ),
    "unmapped": "Tests that do not belong to one of the mathematical domains above",
}

SOURCE_ROOTS = {
    "linear_algebra": [
        "core/src/algebra/linear_algebra",
    ],
    "ode": [
        "core/src/differential_equations/ode",
        "core/src/differential_equations/numerical",
    ],
    "calculus": [
        "core/src/analysis/calculus",
        "core/calc_kernel/src/calculus",
    ],
    "algebra_parser": [
        "core/src/foundation",
        "core/calc_kernel/src/algebra",
        "core/calc_kernel/src/kernel",
        "core/calc_kernel/src/trigonometry",
    ],
    "geometry": [
        "core/src/geometry",
    ],
    "pde_bvp_dynamical_transforms": [
        "core/src/differential_equations/pde",
        "core/src/differential_equations/boundary_value",
        "core/src/differential_equations/dynamical_systems",
        "core/src/analysis/transforms",
    ],
    "discrete_probability_statistics": [
        "core/src/discrete_mathematics",
        "core/src/probability",
        "core/src/statistics",
        "core/calc_kernel/src/discrete_mathematics",
        "core/calc_kernel/src/probability_statistics",
    ],
    "abi_ffi_auxiliary": [
        "core/include/odecore.h",
        "core/include/infinit_assistant_core.h",
        "core/calc_kernel/include/calc_kernel/c_api.h",
        "core/src/api",
        "scanner/src/scanner_api.cpp",
    ],
}

SOURCE_SUFFIXES = {".c", ".cc", ".cpp", ".h", ".hpp", ".ipp", ".inc"}

DOMAIN_KEYWORDS = {
    "linear_algebra": [
        "linear_algebra", "linalg", "matrix", "cholesky", "eigen", "svd",
        "gram_schmidt", "determinant", "nullspace", "row_space", "lu_factor",
        "qr_factor", "rank(", "kernel(", "tensor", "orthogonal_complement",
    ],
    "ode": [
        "solveODE", "ode_solve", "ode_", "differential_equations/ode",
        "undetermined_coefficients", "variation_of_parameters", "wronskian",
        "euler_equations", "riccati", "bernoulli", "clairaut", "equilibrium",
        "rk4", "ode_stiff", "ode_linear", "series_power", "frobenius",
    ],
    "calculus": [
        "calculus", "integral", "integrate(", "derivative", "diff(",
        "limit", "taylor", "lhopital", "partial", "mvt", "calculus_apps",
        "calculus_more", "extremum", "critical point",
    ],
    "algebra_parser": [
        "parseExpr", "parseODEExpr", "simplify", "expand(", "factor(",
        "polynomial", "poly_algebra", "latex_conv", "latex_doc", "parser",
        "human_parser", "rational", "expression",
    ],
    "geometry": [
        "geometry", "geom_", "conic", "quadric", "bezier", "voronoi",
        "projective", "barycentric", "triangle", "sphere", "plane",
        "curvature", "surface", "riemann_metric", "clipping", "hull",
    ],
    "pde_bvp_dynamical_transforms": [
        "pde", "bvp", "sturm_liouville", "fourier", "laplace", "dynamical",
        "phase_portrait", "trajector", "harmonic", "heat", "wave",
        "characteristics", "boundary_value", "predator_prey", "linear_system",
        "system_", "matrix_dynamics", "liapunov", "limit_cycle",
    ],
    "discrete_probability_statistics": [
        "discrete", "probability", "statistics", "combinatoric", "graph",
        "group", "number_theory", "recurrence", "markov", "distribution",
        "expectation", "joint", "regression", "likelihood", "proportion",
        "statsmodels", "scipy.stats", "pmf", "cdf", "pdf",
    ],
    "abi_ffi_auxiliary": [
        "infinit_assistant_core", "infinit_core_", "assistant_bridge",
        "odecore.h", "calc_kernel", "c_api", "cancel_token", "i18n_guard",
        "license_policy", "model_catalog", "version_bump", "scanner_api",
        "native_engine", "ffi", "assistant_core_bridge",
    ],
}

# Deterministic filename routing for well-known suites, so a mixed regression
# file does not bounce between domains from one keyword tweak to the next.
FILENAME_DOMAINS = {
    "test_linear.cpp": "linear_algebra",
    "test_linalg_suite.py": "linear_algebra",
    "test_linalg_advanced.py": "linear_algebra",
    "test_linalg_topics.py": "linear_algebra",
    "test_matrix_topics.py": "linear_algebra",
    "linalg_advanced_test.dart": "linear_algebra",
    "test_ode.cpp": "ode",
    "test_ode_policy.cpp": "ode",
    "test_ode_numeric.cpp": "ode",
    "test_advanced_ode.cpp": "ode",
    "test_trajectory_topics.py": "ode",
    "test_agentic_suite.py": "ode",
    "test_curriculum_topics.py": "ode",
    "test_topic_edges.py": "ode",
    "test_calculus.cpp": "calculus",
    "test_calculus_apps.cpp": "calculus",
    "test_calculus_more.cpp": "calculus",
    "test_calculus_topics.cpp": "calculus",
    "test_limits.cpp": "calculus",
    "test_main.cpp": "calculus",
    "derivative_page_test.dart": "calculus",
    "integral_page_test.dart": "calculus",
    "test_geometry.cpp": "geometry",
    "test_geometry_topics.py": "geometry",
    "geometry_workbench_test.dart": "geometry",
    "test_pde.cpp": "pde_bvp_dynamical_transforms",
    "test_pde_series.cpp": "pde_bvp_dynamical_transforms",
    "test_bvp.cpp": "pde_bvp_dynamical_transforms",
    "test_dynamical.cpp": "pde_bvp_dynamical_transforms",
    "test_systems_topics.py": "pde_bvp_dynamical_transforms",
    "test_pde_topics.py": "pde_bvp_dynamical_transforms",
    "test_laplace_oracle.py": "pde_bvp_dynamical_transforms",
    "test_laplace_topics.py": "pde_bvp_dynamical_transforms",
    "test_numerical_topics.py": "pde_bvp_dynamical_transforms",
    "test_discrete.cpp": "discrete_probability_statistics",
    "discrete_test.cpp": "discrete_probability_statistics",
    "discrete_topics_test.cpp": "discrete_probability_statistics",
    "probability_test.cpp": "discrete_probability_statistics",
    "test_discrete_probability_oracle.py": "discrete_probability_statistics",
    "test_simplify.cpp": "algebra_parser",
    "test_latex_conv.cpp": "algebra_parser",
    "test_latex_doc.cpp": "algebra_parser",
    "human_parser_test.cpp": "algebra_parser",
    "test_assistant_bridge.cpp": "abi_ffi_auxiliary",
    "test_assistant_contract.cpp": "abi_ffi_auxiliary",
    "test_ffi_leaks.cpp": "abi_ffi_auxiliary",
    "assistant_core_bridge_test.dart": "abi_ffi_auxiliary",
    "assistant_verification_test.dart": "abi_ffi_auxiliary",
    "native_engine_test.dart": "abi_ffi_auxiliary",
    "assistant_engine_test.dart": "abi_ffi_auxiliary",
    "assistant_orchestrator_test.dart": "abi_ffi_auxiliary",
    "scanner_engine_test.dart": "abi_ffi_auxiliary",
    "scanner_neural_read_test.dart": "abi_ffi_auxiliary",
    "test_i18n_guard.py": "abi_ffi_auxiliary",
    "test_license_policy.py": "abi_ffi_auxiliary",
    "test_mathrecog_golden.py": "abi_ffi_auxiliary",
    "test_verify_model_catalog.py": "abi_ffi_auxiliary",
    "test_version_bump.py": "abi_ffi_auxiliary",
    "math_catalogue_test.dart": "algebra_parser",
    "math_corpus_test.dart": "algebra_parser",
    "math_editor_test.dart": "algebra_parser",
    "math_input_test.dart": "algebra_parser",
    "math_text_test.dart": "algebra_parser",
    "matrix_input_test.dart": "algebra_parser",
    "scalar_parse_test.dart": "algebra_parser",
    "persian_digits_test.dart": "algebra_parser",
}

TOPIC_DOMAIN_PATTERNS = [
    ("linear_algebra", re.compile(
        r"linalg|matrix|eigen|linear_solve|linear_system|gram_schmidt|"
        r"least_squares|svd|qr|lu|span|basis|rank|nullspace|diagonalize|"
        r"orthogonal|projection|similarity|fft|tensor|game|optimization",
        re.I,
    )),
    ("pde_bvp_dynamical_transforms", re.compile(
        r"pde|bvp|sturm|fourier|laplace|inverse_laplace|convolution|"
        r"transform|heat|wave|characteristics|dynamical|phase_portrait|"
        r"critical_points|predator_prey|liapunov|limit_cycle|system_|"
        r"linear_system|matrix_dynamics|discontinuous_forcing|impulse|"
        r"step_functions",
        re.I,
    )),
    ("discrete_probability_statistics", re.compile(
        r"discrete|probab|combin|graph|group|number_theory|recurrence|"
        r"markov|distribution|expectation|joint|regression|estimation|"
        r"proportion|statist|genfunc|finite_field|logic|relation|"
        r"divid|conquer|enumerat|more_distributions",
        re.I,
    )),
    ("geometry", re.compile(
        r"geom|conic|quadric|bezier|voronoi|projective|barycentric|"
        r"triangles|circles|polygons|solid|sphere|plane|surface|curve|"
        r"mesh|riemann|geodesic|curvature|transform_2d|transform_3d|"
        r"implicit|scene|plotting",
        re.I,
    )),
    ("calculus", re.compile(
        r"calculus|integral|derivative|limit|taylor|series|partial|lhopital|"
        r"mvt|continuity|tangent|optimize|behaviour|envelope|orthogonal|"
        r"wronskian|integral_apps|integration_techniques|conversion",
        re.I,
    )),
    ("ode", re.compile(
        r"ode|euler|riccati|bernoulli|clairaut|rk4|heun|multistep|"
        r"special_legendre|special_bessel|bessel|spring_mass|damped|"
        r"cooling|logistic|mixing|circuit|falling_body|growth_decay|"
        r"error_convergence|stiff|series_",
        re.I,
    )),
]


def _run(cmd: list[str], *, cwd: pathlib.Path = ROOT, timeout: float = 120) -> subprocess.CompletedProcess:
    return subprocess.run(
        cmd,
        cwd=str(cwd),
        capture_output=True,
        text=True,
        timeout=timeout,
        check=False,
    )


def _git_commit() -> str:
    try:
        result = _run(["git", "rev-parse", "HEAD"], timeout=10)
        return result.stdout.strip() if result.returncode == 0 else "unknown"
    except (OSError, subprocess.SubprocessError):
        return "unknown"


def _first_line(cmd: list[str]) -> str:
    try:
        result = _run(cmd, timeout=15)
    except (OSError, subprocess.SubprocessError):
        return "unavailable"
    text = (result.stdout or result.stderr).strip()
    return text.splitlines()[0] if text else "unavailable"


def _python_package_version(name: str) -> str:
    try:
        return importlib.metadata.version(name)
    except importlib.metadata.PackageNotFoundError:
        return "missing"


def _flutter_version() -> str:
    candidates = []
    env = os.environ.get("FLUTTER_BIN")
    if env:
        candidates.append(pathlib.Path(env))
    which = shutil.which("flutter")
    if which:
        candidates.append(pathlib.Path(which))
    candidates += [
        pathlib.Path.home() / "flutter" / "bin" / "flutter",
        pathlib.Path.home() / "toolchains" / "flutter-sdk" / "bin" / "flutter",
    ]
    for candidate in candidates:
        if candidate.is_file() and os.access(candidate, os.X_OK):
            try:
                result = _run([str(candidate), "--version"], timeout=30)
            except (OSError, subprocess.SubprocessError):
                continue
            lines = result.stdout.splitlines()
            for line in lines:
                if line.lower().startswith("flutter "):
                    return line.strip()
            return lines[0].strip() if lines else "unknown"
    return "unavailable"


def toolchain_versions() -> dict[str, str]:
    return {
        "commit": _git_commit(),
        "os": platform.platform(),
        "machine": platform.machine(),
        "cmake": _first_line(["cmake", "--version"]),
        "compiler": _first_line(["c++", "--version"]),
        "clang": _first_line(["clang", "--version"]),
        "python": platform.python_version(),
        "sympy": _python_package_version("sympy"),
        "scipy": _python_package_version("scipy"),
        "networkx": _python_package_version("networkx"),
        "statsmodels": _python_package_version("statsmodels"),
        "pytest": _python_package_version("pytest"),
        "flutter": _flutter_version(),
    }


def _relative(path: pathlib.Path) -> str:
    try:
        return path.relative_to(ROOT).as_posix()
    except ValueError:
        return str(path)


def _read_text(path: pathlib.Path) -> str:
    try:
        return path.read_text(encoding="utf-8", errors="replace")
    except OSError:
        return ""


def _count_lines(path: pathlib.Path) -> int:
    return len(_read_text(path).splitlines())


def classify_test_file(path: pathlib.Path) -> tuple[str, str]:
    name = path.name
    if name in FILENAME_DOMAINS:
        return FILENAME_DOMAINS[name], "filename"
    if path.suffix == ".dart":
        # Most app/test files exercise UI wiring rather than mathematics.
        # Keyword counts over widget tests are too noisy, so only files listed
        # explicitly above or clearly named for a domain are counted there.
        return "unmapped", "flutter_ui_or_unlisted"
    text = _read_text(path)
    lower_name = name.lower()
    lowered = text.lower()
    best = "unmapped"
    best_score = 0
    for domain, words in DOMAIN_KEYWORDS.items():
        score = 0
        for word in words:
            needle = word.lower()
            if needle in lower_name:
                score += 6
            score += lowered.count(needle)
        if score > best_score:
            best_score = score
            best = domain
    if best_score == 0:
        return "unmapped", "no_domain_keywords"
    return best, "content_keywords"


def scan_sources() -> dict[str, dict]:
    sources: dict[str, dict] = {}
    for domain, roots in SOURCE_ROOTS.items():
        files: list[pathlib.Path] = []
        for rel in roots:
            target = ROOT / rel
            if target.is_file():
                files.append(target)
            elif target.is_dir():
                for candidate in sorted(target.rglob("*")):
                    if candidate.is_file() and candidate.suffix in SOURCE_SUFFIXES:
                        files.append(candidate)
        unique = sorted(set(files))
        sources[domain] = {
            "files": len(unique),
            "lines": sum(_count_lines(path) for path in unique),
            "paths": [_relative(path) for path in unique],
        }
    return sources


def _python_collection() -> tuple[list[str], str]:
    python_dir = ROOT / "python"
    if not (python_dir / "tests").is_dir():
        return [], "missing python/tests"
    try:
        result = _run(
            [sys.executable, "-m", "pytest", "--collect-only", "-q"],
            cwd=python_dir,
            timeout=180,
        )
    except (OSError, subprocess.SubprocessError) as error:
        return [], f"pytest collect failed: {error}"
    nodeids: list[str] = []
    for line in result.stdout.splitlines():
        stripped = line.strip()
        if "::" in stripped and stripped.startswith("tests/"):
            nodeids.append(stripped)
        elif "::" in stripped and stripped.endswith(".py") is False:
            nodeids.append(stripped)
    if not nodeids and result.returncode not in (0, 5):
        return [], f"pytest collect rc={result.returncode}: {(result.stderr or result.stdout)[:200]}"
    return nodeids, "pytest --collect-only -q"


def _count_flutter_cases(path: pathlib.Path) -> int:
    text = _read_text(path)
    return len(re.findall(r"\b(?:testWidgets|test)\s*\(", text))


def _parse_ctest_targets() -> dict[str, str]:
    """Map CTest case name to its source file via CMakeLists declarations."""
    target_source: dict[str, str] = {}
    cmake_files = [
        ROOT / "core" / "CMakeLists.txt",
        ROOT / "core" / "calc_kernel" / "CMakeLists.txt",
    ]
    for cmake in cmake_files:
        text = _read_text(cmake)
        # Paths in calc_kernel/CMakeLists.txt are relative to that subdirectory;
        # keep the prefix so core/<source> resolves to the real test file.
        prefix = "calc_kernel/" if cmake.parent.name == "calc_kernel" else ""
        for match in re.finditer(
            r"add_executable\(\s*([A-Za-z0-9_]+)\s+([^\)]+)\)", text
        ):
            target = match.group(1)
            args = [arg.strip() for arg in match.group(2).split() if arg.strip()]
            source = args[0] if args else ""
            if prefix and source and not source.startswith(prefix):
                source = prefix + source
            target_source[target] = source
    test_target: dict[str, str] = {}
    for cmake in cmake_files:
        text = _read_text(cmake)
        for match in re.finditer(
            r"add_test\(\s*NAME\s+([A-Za-z0-9_]+)\s+COMMAND\s+([A-Za-z0-9_]+)", text
        ):
            name, target = match.group(1), match.group(2)
            test_target[name] = target_source.get(target, "")
        if "foreach(sweep_case" in text:
            passes = re.search(r"foreach\(sweep_case RANGE 1 (\d+)\)", text)
            if passes:
                for index in range(1, int(passes.group(1)) + 1):
                    test_target[f"sweep_{index}"] = "test/test_sweep.cpp"
    return test_target


def _sweep_domain_map() -> dict[int, str]:
    """Map each sweep case index to a domain from its row kind/topic."""
    path = ROOT / "core" / "test" / "sweep_cases.inc"
    text = _read_text(path)
    mapping: dict[int, str] = {}
    index = 0
    for match in re.finditer(r"\{'([A-Z])'\s*,\s*\"([^\"]*)\"", text):
        index += 1
        kind, spec = match.group(1), match.group(2)
        topic = spec.split("|", 1)[0]
        domain = "unmapped"
        if kind == "D":
            domain = "calculus"
        elif kind == "I":
            domain = "calculus"
        elif kind == "L":
            domain = "calculus"
        elif kind == "W":
            domain = "ode"
        elif kind == "G":
            domain = "ode"
        elif kind == "O":
            domain = "ode"
        elif kind == "T":
            for candidate, pattern in TOPIC_DOMAIN_PATTERNS:
                if pattern.search(topic):
                    domain = candidate
                    break
            # `linear_system` / `matrix_eigen` are dynamical systems in the
            # topic catalogue, not static linear algebra workbenches.
            if topic in {"linear_system", "matrix_eigen"}:
                domain = "pde_bvp_dynamical_transforms"
        mapping[index] = domain
    return mapping


def _ctest_collection() -> tuple[dict[str, list[str]], str]:
    result = _run(["ctest", "--test-dir", str(ROOT / "core" / "build"), "-N"], timeout=60)
    names: list[str] = []
    if result.returncode == 0:
        for line in result.stdout.splitlines():
            match = re.match(r"\s*Test\s+#\d+:\s+(\S+)", line)
            if match:
                names.append(match.group(1))
        count_source = "ctest -N"
    else:
        count_source = "fallback: add_test declarations"
        cmake = _read_text(ROOT / "core" / "CMakeLists.txt") + _read_text(
            ROOT / "core" / "calc_kernel" / "CMakeLists.txt"
        )
        names = re.findall(r"add_test\(\s*NAME\s+([A-Za-z0-9_]+)", cmake)
        if "foreach(sweep_case" in cmake:
            names += [f"sweep_{i}" for i in range(1, 251)]
    target_map = _parse_ctest_targets()
    sweep_map = _sweep_domain_map()
    by_domain: dict[str, list[str]] = collections.defaultdict(list)
    for name in names:
        if name.startswith("sweep_"):
            try:
                domain = sweep_map.get(int(name.split("_", 1)[1]), "unmapped")
            except ValueError:
                domain = "unmapped"
            by_domain[domain].append(name)
            continue
        source = target_map.get(name, "")
        if source:
            source_name = pathlib.Path(source).name
            domain, _ = classify_test_file(ROOT / "core" / source)
            # Calc-kernel test executables have distinct names.
            if source_name == "test_main.cpp" and "calc_kernel" in source:
                domain = "algebra_parser"
            by_domain[domain].append(name)
        else:
            by_domain["unmapped"].append(name)
    return dict(by_domain), count_source


def _function_source(text: str, function_name: str) -> str:
    match = re.search(
        rf"^def\s+{re.escape(function_name)}\s*\(.*?(?=^def\s|\Z)",
        text,
        flags=re.M | re.S,
    )
    return match.group(0) if match else ""


def _classify_python_nodeid(nodeid: str) -> str:
    relative = nodeid.split("::", 1)[0]
    path = ROOT / "python" / relative
    if not path.is_file():
        path = ROOT / relative
    if path.name in FILENAME_DOMAINS:
        return FILENAME_DOMAINS[path.name]
    lowered_name = path.name.lower()
    for domain, words in DOMAIN_KEYWORDS.items():
        if any(word.lower() in lowered_name for word in words):
            return domain
    # Mixed suites: score the test function body first, then its file.
    parts = nodeid.split("::")
    function = parts[-1].split("[", 1)[0] if len(parts) > 1 else ""
    text = _read_text(path)
    body = _function_source(text, function) if function else ""
    for candidate, source in ((body, True), (text, False)):
        lowered = candidate.lower()
        if not lowered:
            continue
        best = "unmapped"
        best_score = 0
        for domain, words in DOMAIN_KEYWORDS.items():
            score = sum(lowered.count(word.lower()) for word in words)
            # A test function's own name/keywords are stronger evidence than a
            # whole mixed file.
            if source and function:
                score += sum(
                    2 for word in words if word.lower() in function.lower()
                )
            if score > best_score:
                best_score = score
                best = domain
        if best_score:
            return best
    return "unmapped"


def _python_by_domain(nodeids: list[str]) -> dict[str, list[str]]:
    by_domain: dict[str, list[str]] = collections.defaultdict(list)
    for nodeid in nodeids:
        by_domain[_classify_python_nodeid(nodeid)].append(nodeid)
    return dict(by_domain)


def _flutter_by_domain() -> tuple[dict[str, list[dict]], int]:
    by_domain: dict[str, list[dict]] = collections.defaultdict(list)
    total = 0
    test_dir = ROOT / "app" / "test"
    if not test_dir.is_dir():
        return {}, 0
    for path in sorted(test_dir.rglob("*_test.dart")):
        cases = _count_flutter_cases(path)
        total += cases
        domain, method = classify_test_file(path)
        by_domain[domain].append(
            {
                "file": _relative(path),
                "cases": cases,
                "domain_method": method,
            }
        )
    return dict(by_domain), total


def _scan_test_files() -> list[pathlib.Path]:
    files: list[pathlib.Path] = []
    for rel in ("core/test", "core/calc_kernel/test"):
        root = ROOT / rel
        if root.is_dir():
            files += sorted(root.rglob("*.cpp"))
    python_tests = ROOT / "python" / "tests"
    if python_tests.is_dir():
        files += sorted(python_tests.glob("test_*.py"))
    app_test = ROOT / "app" / "test"
    if app_test.is_dir():
        files += sorted(app_test.rglob("*_test.dart"))
    return files


def build_domains(
    ctest_by_domain: dict[str, list[str]],
    python_by_domain: dict[str, list[str]],
    flutter_by_domain: dict[str, list[dict]],
) -> dict[str, dict]:
    source_info = scan_sources()
    test_files = _scan_test_files()
    file_domains: dict[str, list[str]] = collections.defaultdict(list)
    for path in test_files:
        domain, method = classify_test_file(path)
        file_domains[domain].append(_relative(path))

    domains: dict[str, dict] = {}
    for domain, description in DOMAIN_DESCRIPTIONS.items():
        cases = {
            "native_ctest": len(ctest_by_domain.get(domain, [])),
            "python_pytest": len(python_by_domain.get(domain, [])),
            "flutter_static": sum(
                entry["cases"] for entry in flutter_by_domain.get(domain, [])
            ),
        }
        total_cases = sum(cases.values())
        domains[domain] = {
            "description": description,
            "source": source_info.get(domain, {"files": 0, "lines": 0, "paths": []}),
            "tests": {
                "files": len(file_domains.get(domain, [])),
                "files_list": file_domains.get(domain, []),
                "cases": cases,
                "total_cases": total_cases,
            },
            "test_cases_per_source_file": (
                round(total_cases / source_info[domain]["files"], 2)
                if domain in source_info and source_info[domain]["files"]
                else None
            ),
        }
    return domains


def _classify_python_skip(snippet: str) -> tuple[str, str]:
    if "native library not built" in snippet:
        return "environment_gating", "native core library not built"
    if "importorskip" in snippet:
        match = re.search(r"importorskip\(\s*['\"]([^'\"]+)", snippet)
        module = match.group(1) if match else "optional dependency"
        return "environment_gating", f"optional Python dependency {module!r} not installed"
    if "pytest.skip" in snippet:
        return "environment_gating", "explicit fixture/runtime skip"
    if "@pytest.mark.skip" in snippet:
        return "review", "unconditional/conditional pytest marker"
    return "review", "skip site"


def _scan_python_skips() -> list[dict]:
    entries: list[dict] = []
    tests_dir = ROOT / "python"
    if not tests_dir.is_dir():
        return entries
    lib = ROOT / "core" / "build" / "lib" / "libodecore.so"
    pattern = re.compile(
        r"pytest\.importorskip\([^\n]*|pytest\.skip\([^\n]*|@pytest\.mark\.skip(?:if)?\([^\n]*"
    )
    for path in sorted(tests_dir.rglob("*.py")):
        if "tests" not in path.parts:
            continue
        text = _read_text(path)
        for match in pattern.finditer(text):
            line_no = text.count("\n", 0, match.start()) + 1
            snippet = match.group(0).strip()
            classification, reason = _classify_python_skip(snippet)
            if "native library not built" in snippet:
                locally_active = not lib.exists()
                ci_active = False
            elif "importorskip" in snippet:
                dep = re.search(r"importorskip\(\s*['\"]([^'\"]+)", snippet)
                module = dep.group(1) if dep else ""
                locally_active = importlib.util.find_spec(module) is None if module else True
                ci_active = False  # requirements.lock installs numpy/scipy
            else:
                locally_active = True
                ci_active = True
            entries.append(
                {
                    "suite": "python",
                    "file": _relative(path),
                    "line": line_no,
                    "site": snippet,
                    "classification": classification,
                    "reason": reason,
                    "locally_active": locally_active,
                    "ci_behavior": (
                        "inactive: core library is built before Python tests"
                        if classification == "environment_gating"
                        and "native library" in snippet
                        else (
                            "inactive: requirements.lock installs the dependency"
                            if "importorskip" in snippet
                            else "active: review in CI"
                        )
                    ),
                    "actionable_gap": classification == "review",
                }
            )
    return entries


def _dart_skip_state(path: pathlib.Path, expr: str) -> tuple[str, str, bool | None, str]:
    lib = ROOT / "core" / "build" / "lib" / "libodecore.so"
    assistant_lib = ROOT / "assistant" / "build" / "libinfinit_llm.so"
    model_dir = ROOT / "app" / "assets" / "scanner" / "model_v2"
    model_present = all(
        (model_dir / name).is_file()
        for name in ("encoder_model.onnx", "decoder_model.onnx", "vocab.txt")
    )
    site = ROOT / "app" / "assets" / "study" / "study_site.html"
    if "_nativeLibrary" in expr:
        active = not assistant_lib.exists()
        return (
            "environment_gating",
            "assistant native library present only after assistant build",
            active,
            "inactive on CI only if the assistant job built libinfinit_llm",
        )
    if "libodecore" in expr:
        # Examples: `!File(lib).existsSync()`, or `existsSync() ? false : msg`.
        if re.search(r"\?\s*false\s*:", expr):
            active = not lib.exists()
        elif expr.strip().startswith("!"):
            active = not lib.exists()
        else:
            active = not lib.exists()
        return (
            "environment_gating",
            "native core library present only after core build",
            active,
            "inactive on CI: native job builds libodecore before Flutter tests",
        )
    if any(token in expr for token in ("_unavailable", "scanner", "model_v2", "onnx")):
        return (
            "environment_gating",
            "scanner model/runtime assets staged at build time",
            not model_present,
            "active on fork CI unless the scanner model/runtime is staged",
        )
    if "siteSkip" in expr or "study" in expr or "study" in path.stem:
        return (
            "environment_gating",
            "private study library requires STUDY_REPO_TOKEN",
            not site.exists(),
            "active on fork PRs without STUDY_REPO_TOKEN",
        )
    if "Platform.isLinux" in expr:
        skip_when_linux = not expr.strip().startswith("!")
        active = (platform.system() == "Linux") if skip_when_linux else (
            platform.system() != "Linux"
        )
        return (
            "platform_gating",
            "golden screenshots are generated on Linux",
            active,
            "active on non-Linux runners, inactive on ubuntu-latest",
        )
    return ("review", "runtime predicate requires review", None, "review")


def _scan_dart_skips() -> list[dict]:
    entries: list[dict] = []
    test_dir = ROOT / "app" / "test"
    if not test_dir.is_dir():
        return entries
    pattern = re.compile(r"\bskip:\s*([^\n]+)")
    for path in sorted(test_dir.rglob("*_test.dart")):
        text = _read_text(path)
        for match in pattern.finditer(text):
            expr = re.sub(r"(?:,|\);?|\))\s*$", "", match.group(1).strip())
            line_no = text.count("\n", 0, match.start()) + 1
            classification, reason, active, ci_behavior = _dart_skip_state(path, expr)
            entries.append(
                {
                    "suite": "flutter",
                    "file": _relative(path),
                    "line": line_no,
                    "site": f"skip: {expr}",
                    "classification": classification,
                    "reason": reason,
                    "locally_active": active,
                    "ci_behavior": ci_behavior,
                    "actionable_gap": classification == "review",
                }
            )
    return entries


def _conditional_tests() -> tuple[list[dict], list[str]]:
    entries: list[dict] = []
    text = _read_text(ROOT / "core" / "CMakeLists.txt")
    for match in re.finditer(
        r"if\(INFINIT_SCANNER_ONNX\)(.*?)endif\(\)", text, flags=re.S
    ):
        block = match.group(1)
        for test in re.finditer(r"add_test\(\s*NAME\s+([A-Za-z0-9_]+)", block):
            entries.append(
                {
                    "suite": "native_ctest",
                    "test": test.group(1),
                    "gate": "INFINIT_SCANNER_ONNX",
                    "classification": "environment_gating",
                    "reason": "registered only when the ONNX recognizer runtime is present",
                }
            )
    # Calc-kernel Python corpora are standalone offline corpora; record them
    # for visibility rather than treating them as skips.
    corpora = []
    corpus_dir = ROOT / "core" / "calc_kernel" / "test"
    if corpus_dir.is_dir():
        for path in sorted(corpus_dir.glob("*_corpus.py")):
            corpora.append(_relative(path))
    return entries, corpora


def summarize_skips(entries: list[dict]) -> dict:
    by_classification = collections.Counter()
    by_suite = collections.Counter()
    active_local = 0
    actionable = 0
    for entry in entries:
        by_classification[entry["classification"]] += 1
        by_suite[entry["suite"]] += 1
        if entry.get("locally_active") is True:
            active_local += 1
        if entry.get("actionable_gap"):
            actionable += 1
    return {
        "total_sites": len(entries),
        "by_classification": dict(sorted(by_classification.items())),
        "by_suite": dict(sorted(by_suite.items())),
        "locally_active_sites": active_local,
        "actionable_gap_sites": actionable,
    }


def parse_baseline_log(path: pathlib.Path) -> dict:
    info: dict = {"path": _relative(path), "present": path.is_file()}
    if not path.is_file():
        return info
    text = _read_text(path)
    info["exit"] = "unknown"
    exit_match = re.search(r"EXIT:(\d+)", text)
    if exit_match:
        info["exit"] = int(exit_match.group(1))
    ctest_totals = collections.Counter()
    for match in re.finditer(
        r"\d+/\d+\s+Test\s+#\d+:\s+\S+\s+\.+\s+(Passed|Failed|Skipped)",
        text,
    ):
        ctest_totals[match.group(1).lower()] += 1
    if ctest_totals:
        info["ctest"] = {
            "passed": ctest_totals["passed"],
            "failed": ctest_totals["failed"],
            "skipped": ctest_totals["skipped"],
        }
    pytest_section = re.search(
        r"== SymPy oracle tests ==\n(.*?)(?=\n== |\Z)", text, flags=re.S
    )
    if pytest_section:
        body = pytest_section.group(1)
        summary_line = None
        for line in body.splitlines():
            stripped = line.strip()
            if re.search(r"\b\d+ (passed|failed|skipped|error)", stripped):
                summary_line = stripped
        if summary_line:
            summary = {}
            for value, key in re.findall(
                r"(\d+) (passed|failed|skipped|error)", summary_line
            ):
                summary[key] = int(value)
            if summary:
                info["pytest"] = summary
    compare_section = re.search(
        r"== native ↔ SymPy cross-check ==\n(.*?)(?=\n== |\Z)", text, flags=re.S
    )
    if compare_section:
        match = re.search(
            r"(\d+) passed, (\d+) skipped, (\d+) failure", compare_section.group(1)
        )
        if match:
            info["compare_cpp"] = {
                "passed": int(match.group(1)),
                "skipped": int(match.group(2)),
                "failed": int(match.group(3)),
            }
    if "All tests passed!" in text:
        info["flutter"] = "passed"
    elif "Some tests failed." in text:
        info["flutter"] = "failed"
    elif "Flutter SDK not found" in text:
        info["flutter"] = "skipped_no_sdk"
    flutter_progress = [
        line.strip()
        for line in text.splitlines()
        if re.match(r"^\d+:\d+\s+\+\d+", line.strip())
    ]
    if flutter_progress:
        match = re.match(r"^\d+:\d+\s+\+(\d+)(?:\s+~(\d+))?", flutter_progress[-1])
        if match:
            info["flutter_progress"] = {
                "passed": int(match.group(1)),
                "skipped": int(match.group(2) or 0),
            }
    return info


def build_inventory(*, include_toolchain: bool = True) -> dict:
    ctest_domains, ctest_source = _ctest_collection()
    python_nodeids, python_source = _python_collection()
    python_domains = _python_by_domain(python_nodeids)
    flutter_domains, flutter_total = _flutter_by_domain()
    domains = build_domains(ctest_domains, python_domains, flutter_domains)
    skip_entries = _scan_python_skips() + _scan_dart_skips()
    conditional, corpora = _conditional_tests()
    return {
        "schema_version": "1.0",
        "generated_at": _dt.datetime.now(_dt.timezone.utc).replace(microsecond=0).isoformat(),
        "toolchain": toolchain_versions() if include_toolchain else {"commit": _git_commit()},
        "baseline": parse_baseline_log(DEFAULT_BASELINE_LOG),
        "suites": {
            "native_ctest": {
                "total_cases": sum(len(v) for v in ctest_domains.values()),
                "by_domain": {k: len(v) for k, v in sorted(ctest_domains.items())},
                "count_source": ctest_source,
            },
            "python_pytest": {
                "total_collected": len(python_nodeids),
                "by_domain": {k: len(v) for k, v in sorted(python_domains.items())},
                "count_source": python_source,
            },
            "flutter_static": {
                "total_cases": flutter_total,
                "by_domain": {
                    k: sum(e["cases"] for e in v)
                    for k, v in sorted(flutter_domains.items())
                },
                "count_source": "static test/testWidgets declarations in app/test/*_test.dart",
            },
            "calc_kernel_python_corpora": corpora,
        },
        "domains": domains,
        "skip_audit": {
            "summary": summarize_skips(skip_entries),
            "entries": skip_entries,
            "conditional_tests": conditional,
        },
    }


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--out", type=pathlib.Path, default=DEFAULT_OUT)
    parser.add_argument(
        "--no-toolchain",
        action="store_true",
        help="Skip probing compiler/Flutter versions (tests of the scanner itself).",
    )
    args = parser.parse_args(argv)
    try:
        inventory = build_inventory(include_toolchain=not args.no_toolchain)
    except Exception as error:  # pragma: no cover - setup error path
        print(f"verification_inventory: {error}", file=sys.stderr)
        return 2
    args.out.parent.mkdir(parents=True, exist_ok=True)
    args.out.write_text(
        json.dumps(inventory, ensure_ascii=False, indent=2, sort_keys=False) + "\n",
        encoding="utf-8",
    )
    skip_summary = inventory["skip_audit"]["summary"]
    print(
        "verification_inventory: "
        f"{inventory['suites']['native_ctest']['total_cases']} CTest, "
        f"{inventory['suites']['python_pytest']['total_collected']} pytest, "
        f"{inventory['suites']['flutter_static']['total_cases']} Flutter static cases; "
        f"{skip_summary['total_sites']} skip sites "
        f"({skip_summary['locally_active_sites']} active locally, "
        f"{skip_summary['actionable_gap_sites']} review); wrote {args.out}"
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
