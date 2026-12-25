// infinit — single source of truth for General Calculator actions.
// SPDX-License-Identifier: Apache-2.0
//
// Every action name, its aliases, the plugin that owns it and whether a
// numeric-only answer is inherent to it live here instead of being repeated in
// kernel.cpp, internal.cpp and the plugins.  Lookup is case-insensitive.  The
// table is immutable after the first call, so concurrent isolates share it
// without locking.
#pragma once

#include <algorithm>
#include <cctype>
#include <initializer_list>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

#include "kernel/geometry_actions.hpp"

namespace calc_kernel {

struct ActionSpec {
    std::string canonical;      // the name plugins compare against
    std::string plugin_id;      // owning plugin
    bool numeric_allowed;       // numeric-only output is inherent (a CDF, a test)
};

class ActionRegistry {
public:
    static const ActionRegistry& instance() {
        static const ActionRegistry registry = buildDefault();
        return registry;
    }

    static std::string toLower(std::string_view text) {
        std::string out;
        out.reserve(text.size());
        for (unsigned char c : text)
            out.push_back(static_cast<char>(std::tolower(c)));
        return out;
    }

    std::optional<ActionSpec> lookup(std::string_view name) const {
        const auto it = map_.find(toLower(name));
        if (it == map_.end()) return std::nullopt;
        return it->second;
    }

    bool isAction(std::string_view name) const {
        return map_.find(toLower(name)) != map_.end();
    }

    // Unique canonical actions, sorted, for UI menus and documentation.
    std::vector<ActionSpec> canonicalActions() const {
        std::vector<ActionSpec> out;
        out.reserve(canonical_.size());
        for (const auto& name : canonical_) out.push_back(map_.at(name));
        return out;
    }

    // JSON array of every alias so the Dart layer never repeats the list.
    std::string exportJsonList() const {
        std::vector<std::pair<std::string, ActionSpec>> rows(map_.begin(), map_.end());
        std::sort(rows.begin(), rows.end(),
                  [](const auto& a, const auto& b) { return a.first < b.first; });
        std::string json = "[";
        bool first = true;
        for (const auto& [alias, spec] : rows) {
            if (!first) json += ",";
            first = false;
            json += "{\"name\":\"" + alias + "\",\"canonical\":\"" + spec.canonical +
                    "\",\"plugin\":\"" + spec.plugin_id + "\",\"numeric\":" +
                    (spec.numeric_allowed ? "true" : "false") + "}";
        }
        json += "]";
        return json;
    }

private:
    std::unordered_map<std::string, ActionSpec> map_;
    std::vector<std::string> canonical_;

    // aliases[0] is the canonical name; the rest are accepted spellings.
    void add(std::initializer_list<std::string_view> aliases,
             const std::string& plugin_id, bool numeric_allowed = false) {
        if (aliases.size() == 0) return;
        const std::string canonical = toLower(*aliases.begin());
        const ActionSpec spec{canonical, plugin_id, numeric_allowed};
        if (!map_.count(canonical)) canonical_.push_back(canonical);
        for (const auto alias : aliases) map_[toLower(alias)] = spec;
    }

    // Names that are distinct actions rather than aliases of the first one.
    void group(std::initializer_list<std::string_view> names,
               const std::string& plugin_id, bool numeric_allowed = false) {
        for (const auto name : names) add({name}, plugin_id, numeric_allowed);
    }

    static ActionRegistry buildDefault() {
        ActionRegistry r;
        // Algebra and equations.
        r.add({"simplify", "sqrt", "root"}, "poly_algebra");
        r.add({"expand"}, "poly_algebra");
        r.add({"factor", "factorize"}, "poly_algebra");
        r.add({"partial_fractions", "apart"}, "poly_algebra");
        r.group({"conj", "re", "im", "arg"}, "poly_algebra");
        r.group({"qmul", "qconj", "qnorm", "qinv"}, "poly_algebra");
        r.add({"solve", "roots"}, "solveset");
        r.add({"solve_complex", "complex_roots"}, "solveset");
        r.add({"inequality"}, "solveset");
        r.add({"solve_system"}, "workbench_bridge");
        // Calculus.
        r.add({"differentiate", "diff", "derivative"}, "calculus");
        r.add({"integrate", "integral", "int"}, "calculus");
        r.add({"limit", "lim"}, "gruntz");
        r.add({"sum"}, "calculus");
        r.add({"series"}, "calculus");
        r.add({"product"}, "calculus");
        r.add({"taylor", "maclaurin"}, "calculus");
        r.add({"subs"}, "calculus");
        r.add({"evalf"}, "calculus", /*numeric_allowed=*/true);
        r.add({"nsolve", "numeric_solve"}, "calculus",
              /*numeric_allowed=*/true);
        r.add({"implicit_diff"}, "calculus");
        r.add({"parametric_diff"}, "calculus");
        r.add({"series_test"}, "calculus");
        // Matrices and linear algebra.  Each operation keeps its canonical
        // name so an explicit action and a call can be checked against each
        // other; the workbench bridge owns all of them.
        r.group({"matrix", "det", "inverse", "rank", "transpose", "multiply",
                 "product_matrix", "rref", "trace", "eigenvalues"},
                "workbench_bridge");
        r.add({"matrix_add", "add_matrices"}, "workbench_bridge");
        r.add({"matrix_subtract", "subtract_matrices"}, "workbench_bridge");
        r.add({"matrix_scale", "scale_matrix", "matrix_scalar"},
              "workbench_bridge");
        // Advanced linear algebra: complex/Hermitian foundations, normal and
        // spectral forms, preconditioned Krylov solvers, regularization,
        // matrix equations and matrix functions.
        r.add({"hermitian_transpose", "conj_transpose"}, "workbench_bridge");
        r.group({"is_hermitian", "is_unitary", "complex_qr",
                 "complex_cholesky", "hermitian_eigen", "schur", "polar", "qz",
                 "generalized_eigen", "jordan", "ldlt",
                 "sparse_preconditioned_solve", "lanczos", "arnoldi",
                 "randomized_svd", "tikhonov", "tsvd", "sylvester", "riccati",
                 "matrix_sqrt", "matrix_log", "linalg_tensor_ops",
                 "linalg_matrix_calculus", "linalg_gershgorin",
                 "linalg_eigen_transforms", "linalg_perturbation",
                 "linalg_structured", "linalg_markov", "linalg_orthogonal"},
                "workbench_bridge");
        r.group({"opt_rayleigh", "opt_kkt_qp", "opt_convex_2d",
                 "calc_inequality_verify", "complex_analysis"},
                "workbench_bridge");
        r.add({"ode", "dsolve"}, "workbench_bridge");
        r.add({"ode_system", "numeric_ode_system"}, "workbench_bridge");
        r.add({"ode_complex", "complex_ode"}, "workbench_bridge");
        r.add({"pde"}, "workbench_bridge");
        // Geometry workbenches.  Exact/approximate geometry answers are not
        // numeric-only, so StrictExact may keep their closed-form steps.
        for (const auto name : detail::kGeometryActionNames)
            r.add({name}, "workbench_bridge");
        // Exact discrete mathematics and number theory.
        r.add({"prime_factor", "factor_integer"}, "number_theory");
        r.group({"isprime", "gcd", "lcm"}, "number_theory");
        r.group({"comb", "perm", "crt", "modinv", "stirling1", "stirling2",
                 "derangement", "bell", "catalan", "partition", "fib", "lucas",
                 "euler_phi", "carmichael", "jacobi", "primitive_root"},
                "discrete_prob");
        r.add({"recurrence"}, "discrete_prob");
        r.group({"berlekamp_massey"}, "discrete_prob");
        r.group({"truth_table", "relation_analyze", "graph_shortest", "graph_mst",
                 "graph_maxflow", "graph_trees", "graph_scc", "graph_bridges",
                 "graph_bipartite", "graph_chromatic", "graph_bellman_ford"},
                "discrete_prob");
        // Exact probability.
        r.group({"bayes", "total_prob", "binom_pmf", "binom_cdf", "geom_pmf",
                 "geom_cdf", "negbinom_pmf", "hypergeom_pmf",
                 "markov", "markov_power", "mgf_binom", "mgf_pmf",
                 "moments"},
                "discrete_prob");
        // Numeric statistics: a numeric-only answer is inherent.  The Poisson
        // mass and distribution functions are evaluated in floating point;
        // the Jacobian determinant stays symbolic and exact.
        r.group({"poisson_pmf", "poisson_cdf",
                 "norm_pdf", "norm_cdf", "norm_quantile", "gamma_cdf", "beta_cdf",
                 "chi2_cdf", "t_cdf", "f_cdf", "t_quantile", "chi2_quantile",
                 "f_quantile", "gamma_quantile", "beta_quantile", "exp_cdf",
                 "weibull_cdf", "lognormal_cdf", "describe", "pearson", "spearman",
                 "linreg", "multireg", "ztest", "ttest1", "ttest2", "chisq_gof",
                 "chisq_ind", "anova", "ci_mean"},
                "discrete_prob", true);
        r.add({"jacobian_det"}, "discrete_prob");
        return r;
    }
};

} // namespace calc_kernel
