// infinit — linear algebra workbenches: extensions implementation.
// SPDX-License-Identifier: Apache-2.0

#include "algebra/linear_algebra/internal.hpp"
#include "algebra/linear_algebra/advanced_linear.hpp"
#include "algebra/linear_algebra/advanced_linear_detail.hpp"

#include <charconv>

namespace ode {

using namespace linalg_detail;

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility push(hidden)
#endif

namespace linalg_detail {

bool parseStrictInt(const std::string& raw, int& out) {
    const std::string t = trimText(raw);
    if (t.empty()) return false;
    int v = 0;
    const auto res =
        std::from_chars(t.data(), t.data() + t.size(), v, 10);
    if (res.ec != std::errc() || res.ptr != t.data() + t.size()) return false;
    out = v;
    return true;
}

// ---------------------------------------------------------------- A^perp
Result linalgOrthogonalComplement(const TopicRequest& req) {
    Result r;
    baseId(r, "linalg_orthogonal_complement", "y");
    SMat A;
    std::string code;
    if (!parseMatrixText(req.matrixText("matrix", "1, 2; 2, 4; 3, 6"), A, code, 8)) {
        failCode(r, code);
        return r;
    }
    const int m = (int)A.size();
    addStep(r, "step.title.write_the_matrix", Sym("A = " + matText(A)));

    const SMat At = transposeMatrix(A);
    addStep(r, "step.title.write_the_matrix", Sym("A^T = " + matText(At)),
            "step.note.the_orthogonal_complement_is_the_null_space_of_the_transpose");
    const Rref g = rowReduce(At, true);
    for (const auto& op : g.ops) addStep(r, "step.title.eliminate", Sym(op));
    addStep(r, "step.title.row_reduce", Sym(matText(g.m)),
            "step.note.row_operations_do_not_change_the_row_space");

    const int rank = (int)g.pivots.size();
    const std::vector<std::vector<Ex>> basis = nullBasisFrom(g, m);
    addStep(r, "step.title.read_the_rank",
            Sym("rank(A) = " + std::to_string(rank) +
                ",   dim(N(A^T)) = " + std::to_string(m - rank)));
    addStep(r, "step.title.find_the_null_space", Sym(basisTupleText(basis)),
            "step.note.the_null_space_vectors_solve_a_v_0");

    bool orthogonal = true;
    for (const auto& y : basis) {
        for (int j = 0; j < (int)A.front().size(); ++j) {
            const Ex d = dotProduct(y, columnVector(A, j));
            if (!zeroEx(d)) orthogonal = false;
        }
    }
    addCheck(r, "check.residual_is_orthogonal_to_the_columns", orthogonal, "",
             "", "A^T y = 0");
    addCheck(r, "check.basis_vectors_are_independent",
             (int)basis.size() == m - rank, "", "",
             "dim = " + std::to_string(m - rank));

    r.solution = Sym("N(A^T) = " + basisTupleText(basis) +
                     ",   dim = " + std::to_string(m - rank));
    for (size_t i = 0; i < basis.size(); ++i)
        r.functions.push_back("y_" + std::to_string(i + 1) + " = " +
                              vectorText(basis[i]));
    if (g.symbolic) r.assumptions.push_back("assumption.generic_symbolic_pivots");
    return r;
}

// ---------------------------------------------------------------- graphs
Result linalgGraph(const TopicRequest& req) {
    Result r;
    baseId(r, "linalg_graph", "x");
    int n = 0;
    if (!parseStrictInt(req.text("nodes", "3"), n)) {
        failCode(r, "linalg_bad_matrix");
        return r;
    }
    if (n < 2 || n > 8) {
        failCode(r, "linalg_too_large");
        return r;
    }
    std::string raw = req.text("edges", "1-2, 2-3, 3-1");
    replaceAll(raw, "\xE2\x88\x92", "-");
    std::vector<std::pair<int, int>> edges;
    std::string cur;
    for (size_t i = 0; i <= raw.size(); ++i) {
        if (i == raw.size() || raw[i] == ',' || raw[i] == ';' ||
            raw[i] == '\n') {
            const std::string token = trimText(cur);
            cur.clear();
            if (token.empty()) continue;
            const size_t dash = token.find('-');
            if (dash == std::string::npos) {
                failCode(r, "linalg_bad_matrix");
                return r;
            }
            int a = 0, b = 0;
            if (!parseStrictInt(token.substr(0, dash), a) ||
                !parseStrictInt(token.substr(dash + 1), b)) {
                failCode(r, "linalg_bad_matrix");
                return r;
            }
            if (a < 1 || b < 1 || a > n || b > n || a == b) {
                failCode(r, "linalg_bad_matrix");
                return r;
            }
            if (edges.size() >= 64) {
                failCode(r, "linalg_too_large");
                return r;
            }
            edges.emplace_back(a - 1, b - 1);
        } else {
            cur.push_back(raw[i]);
        }
    }
    if (edges.empty()) {
        failCode(r, "linalg_bad_matrix");
        return r;
    }

    SMat B(edges.size(), std::vector<Ex>(n, Num(0)));
    for (size_t e = 0; e < edges.size(); ++e) {
        B[e][edges[e].first] = Num(1);
        B[e][edges[e].second] = Num(-1);
    }
    addStep(r, "step.title.write_the_matrix", Sym("B = " + matText(B)),
            "step.note.the_incidence_matrix_records_the_edges");

    const Rref g = rowReduce(B, true);
    for (const auto& op : g.ops) addStep(r, "step.title.eliminate", Sym(op));
    addStep(r, "step.title.row_reduce", Sym(matText(g.m)),
            "step.note.row_operations_do_not_change_the_row_space");
    const int rank = (int)g.pivots.size();
    const int components = n - rank;
    addStep(r, "step.title.read_the_rank",
            Sym("rank(B) = " + std::to_string(rank) +
                ",   components = " + std::to_string(components)));

    const std::vector<std::vector<Ex>> potentials = nullBasisFrom(g, n);
    const Rref left = rowReduce(transposeMatrix(B), false);
    const std::vector<std::vector<Ex>> cycles =
        nullBasisFrom(left, (int)edges.size());
    addStep(r, "step.title.find_the_null_space",
            Sym("potentials: " + basisTupleText(potentials)),
            "step.note.node_potentials_are_constant_on_each_component");
    addStep(r, "step.title.find_the_left_null_space",
            Sym("cycles: " + basisTupleText(cycles)),
            "step.note.the_left_null_space_is_the_cycle_space");

    bool potentialsOk = true;
    for (const auto& p : potentials) {
        const std::vector<Ex> prod = multiplyMatrixVector(B, p);
        for (const auto& e : prod)
            if (!zeroEx(e)) potentialsOk = false;
    }
    addCheck(r, "check.null_space_vector_satisfies_a_v_0", potentialsOk, "",
             "", "B x = 0");
    bool cyclesOk = true;
    for (const auto& c : cycles) {
        const std::vector<Ex> prod = multiplyMatrixVector(
            transposeMatrix(B), c);
        for (const auto& e : prod)
            if (!zeroEx(e)) cyclesOk = false;
    }
    addCheck(r, "check.null_space_vector_satisfies_a_v_0", cyclesOk, "",
             "", "B^T y = 0");

    r.solution = Sym("components = " + std::to_string(components) +
                     ",   rank(B) = " + std::to_string(rank) +
                     ",   cycle dimension = " +
                     std::to_string((int)edges.size() - rank));
    for (size_t i = 0; i < potentials.size(); ++i)
        r.functions.push_back("potential_" + std::to_string(i + 1) + " = " +
                              vectorText(potentials[i]));
    for (size_t i = 0; i < cycles.size(); ++i)
        r.functions.push_back("cycle_" + std::to_string(i + 1) + " = " +
                              vectorText(cycles[i]));

    const std::string lapFlag = trimText(req.text("laplacian", ""));
    if (!lapFlag.empty() && lapFlag != "0" && lapFlag != "false") {
        const SMat L = multiplyMatrices(transposeMatrix(B), B);
        addStep(r, "step.title.build_structured_matrix",
                Sym("L = B^T B = " + matText(L)));
        const std::vector<Ex> ones((size_t)n, Num(1));
        const std::vector<Ex> rowSums = multiplyMatrixVector(L, ones);
        bool rowSumOk = true;
        for (const auto& e : rowSums)
            if (!zeroEx(e)) rowSumOk = false;
        addCheck(r, "check.laplacian_row_sums_are_zero", rowSumOk, "", "",
                 "L 1 = 0");

        std::vector<std::vector<double>> Ld(
            (size_t)n, std::vector<double>((size_t)n, 0.0));
        bool numericOk = true;
        double lscale = 0.0;
        for (int i = 0; i < n; ++i)
            for (int j = 0; j < n; ++j) {
                bool ok = false;
                const double value = evalReal(L[i][j], {}, &ok);
                if (!ok || !std::isfinite(value)) numericOk = false;
                Ld[i][j] = value;
                lscale = std::max(lscale, std::fabs(value));
            }
        std::vector<double> evals;
        std::vector<std::vector<double>> evecs;
        const bool eigOk = numericOk && jacobiEigen(Ld, evals, evecs);
        double minEv = 0.0;
        double prodNonzero = 1.0;
        if (eigOk) {
            minEv = evals.empty() ? 0.0 : evals[0];
            for (const double ev : evals)
                minEv = std::min(minEv, ev);
            for (const double ev : evals)
                if (std::fabs(ev) > 1e-9 * std::max(1.0, lscale))
                    prodNonzero *= ev;
        }
        addCheck(r, "check.laplacian_is_positive_semidefinite",
                 eigOk && minEv >= -1e-8 * std::max(1.0, lscale), "", "",
                 "min eigenvalue = " + numStr(minEv, 6));

        SMat minor((size_t)(n - 1),
                   std::vector<Ex>((size_t)(n - 1), Num(0)));
        for (int i = 1; i < n; ++i)
            for (int j = 1; j < n; ++j) minor[i - 1][j - 1] = L[i][j];
        const Determinant cof = determinantByElimination(minor);
        const Ex treeCount = tidy(cof.value);
        bool cofactorOk = eigOk && std::isfinite(prodNonzero);
        if (cofactorOk) {
            bool ok = false;
            const double cofNum = evalReal(treeCount, {}, &ok);
            const double expectedTrees = prodNonzero / static_cast<double>(n);
            cofactorOk = ok && std::isfinite(cofNum) &&
                         std::fabs(cofNum - expectedTrees) <=
                             1e-6 * std::max({1.0, std::fabs(cofNum),
                                              std::fabs(expectedTrees)});
        }
        addCheck(r, "check.matrix_tree_cofactor_matches_spanning_trees",
                 cofactorOk, "", "",
                 "cofactor = " + plain(treeCount));
        r.functions.push_back("L = " + matText(L));
        r.functions.push_back("spanning_trees = " + plain(treeCount));
        r.solution = Sym("components = " + std::to_string(components) +
                         ",   rank(B) = " + std::to_string(rank) +
                         ",   cycle dimension = " +
                         std::to_string((int)edges.size() - rank) +
                         ",   L = " + matText(L) +
                         ",   spanning trees = " + plain(treeCount));
    }
    return r;
}

// ---------------------------------------------------------------- DFT
void fftRec(std::vector<std::complex<double>>& a, bool invert) {
    const int n = (int)a.size();
    if (n <= 1) return;
    if ((n & (n - 1)) != 0) {
        const double pi = std::acos(-1.0);
        const double sign = invert ? 1.0 : -1.0;
        std::vector<std::complex<double>> out(
            n, std::complex<double>(0.0, 0.0));
        for (int k = 0; k < n; ++k) {
            std::complex<double> sum(0.0, 0.0);
            for (int j = 0; j < n; ++j) {
                const double ang =
                    sign * 2.0 * pi * static_cast<double>(k) *
                    static_cast<double>(j) / static_cast<double>(n);
                sum += a[j] * std::complex<double>(std::cos(ang), std::sin(ang));
            }
            out[k] = invert ? sum / static_cast<double>(n) : sum;
        }
        a.swap(out);
        return;
    }
    for (int i = 1, j = 0; i < n; ++i) {
        int bit = n >> 1;
        for (; j & bit; bit >>= 1) j ^= bit;
        j ^= bit;
        if (i < j) std::swap(a[i], a[j]);
    }
    const double pi = std::acos(-1.0);
    for (int len = 2; len <= n; len <<= 1) {
        // Forward DFT uses the negative exponent, like the DFT matrix F
        // built below; the inverse uses the positive one.
        const double ang = 2.0 * pi / len * (invert ? 1.0 : -1.0);
        const std::complex<double> wlen(std::cos(ang), std::sin(ang));
        for (int i = 0; i < n; i += len) {
            std::complex<double> w(1.0, 0.0);
            for (int j = 0; j < len / 2; ++j) {
                const std::complex<double> u = a[i + j];
                const std::complex<double> v = a[i + j + len / 2] * w;
                a[i + j] = u + v;
                a[i + j + len / 2] = u - v;
                w *= wlen;
            }
        }
    }
    if (invert) {
        for (auto& x : a) x /= (double)n;
    }
}

Result linalgFft(const TopicRequest& req) {
    Result r;
    baseId(r, "linalg_fft", "X");
    std::vector<Ex> signal;
    std::string code;
    if (!parseVectorText(req.text("signal", "1, 2, 3, 4"), signal, code, 16)) {
        if (code == "linalg_too_large") code = "linalg_fft_length";
        failCode(r, code);
        return r;
    }
    const int n = (int)signal.size();
    if (n < 2 || n > 16 || (n & (n - 1)) != 0) {
        failCode(r, "linalg_fft_length");
        return r;
    }
    std::vector<double> x(n, 0.0);
    for (int i = 0; i < n; ++i) {
        if (hasSymbols(signal[i])) {
            failCode(r, "linalg_numeric_required");
            return r;
        }
        bool ok = false;
        x[i] = evalReal(signal[i], {}, &ok);
        if (!ok || !std::isfinite(x[i])) {
            failCode(r, "linalg_numeric_required");
            return r;
        }
    }
    addStep(r, "step.title.write_the_vectors", Sym("x = " + tupleText(signal)));

    if (n == 4) {
        SMat F(4, std::vector<Ex>(4, Num(1)));
        const char* entries[4][4] = {
            {"1", "1", "1", "1"},
            {"1", "-i", "-1", "i"},
            {"1", "-1", "1", "-1"},
            {"1", "i", "-1", "-i"},
        };
        for (int i = 0; i < 4; ++i)
            for (int j = 0; j < 4; ++j) F[i][j] = Sym(entries[i][j]);
        addStep(r, "step.title.build_the_dft_matrix", Sym("F_4 = " + matText(F)),
                "step.note.the_dft_matrix_has_roots_of_unity_as_entries");
    }

    std::vector<std::complex<double>> a(n);
    for (int i = 0; i < n; ++i) a[i] = std::complex<double>(x[i], 0.0);
    fftRec(a, false);
    std::string spectrum;
    for (int k = 0; k < n; ++k) {
        if (k) spectrum += ",  ";
        spectrum += "X_" + std::to_string(k) + " = " +
                    complexText(a[k].real(), a[k].imag());
    }
    addStep(r, "step.title.evaluate", Sym(spectrum),
            "step.note.the_fft_evaluates_the_same_sum_as_the_dft");

    std::vector<std::complex<double>> back = a;
    fftRec(back, true);
    bool inverseOk = true;
    for (int i = 0; i < n; ++i)
        if (std::fabs(back[i].real() - x[i]) > 1e-8 ||
            std::fabs(back[i].imag()) > 1e-8)
            inverseOk = false;
    addCheck(r, "check.inverse_dft_reconstructs_the_signal", inverseOk, "", "",
             "F^{-1} F x = x");
    std::string backText;
    for (int i = 0; i < n; ++i) {
        if (i) backText += ",   ";
        backText += "x_" + std::to_string(i + 1) + " = " +
                    complexText(back[i].real(), back[i].imag());
    }
    addStep(r, "step.title.numeric_value",
            Sym("F^{-1}(F(x)) = (" + backText + ")"),
            "step.note.the_numeric_value_is_an_approximation");

    r.solution = Sym(spectrum);
    for (int k = 0; k < n; ++k)
        r.functions.push_back("X_" + std::to_string(k) + " = " +
                              complexText(a[k].real(), a[k].imag()));
    return r;
}

// ---------------------------------------------------------------- similarity
Result linalgSimilarity(const TopicRequest& req) {
    Result r;
    baseId(r, "linalg_similarity", "B");
    SMat A, P;
    std::string code;
    if (!parseMatrixText(req.matrixText("matrix", "1, 2; 3, 4"), A, code, 8)) {
        failCode(r, code);
        return r;
    }
    if (!parseMatrixText(req.text("change", "1, 1; 0, 1"), P, code, 8)) {
        failCode(r, code);
        return r;
    }
    if (A.size() != A.front().size() || P.size() != P.front().size() ||
        A.size() != P.size()) {
        failCode(r, "linalg_not_square");
        return r;
    }
    const int n = (int)A.size();
    addStep(r, "step.title.write_the_matrix",
            Sym("A = " + matText(A) + ",   P = " + matText(P)));

    const Inverse inv = inverseByGaussJordan(P, true);
    if (!inv.ok) {
        failCode(r, "linalg_singular_matrix");
        return r;
    }
    if (inv.symbolic)
        r.assumptions.push_back("assumption.generic_symbolic_pivots");
    addStep(r, "step.title.invert_the_matrix",
            Sym("P^{-1} = " + matText(inv.value)),
            "step.note.the_inverse_is_read_off_the_right_half");
    addCheck(r, "check.inverse_times_the_matrix_is_the_identity",
             matricesEqual(multiplyMatrices(P, inv.value), identityMatrix(n)),
             "", "", "P P^{-1} = I");
    const SMat B = multiplyMatrices(multiplyMatrices(inv.value, A), P);
    addStep(r, "step.title.multiply_the_matrix",
            Sym("B = P^{-1} A P = " + matText(B)),
            "step.note.similar_matrices_share_trace_determinant_and_eigenvalues");

    Ex traceA = Num(0), traceB = Num(0);
    for (int i = 0; i < n; ++i) {
        traceA = Add(traceA, A[i][i]);
        traceB = Add(traceB, B[i][i]);
    }
    addCheck(r, "check.similar_matrices_share_the_trace",
             zeroEx(Add(traceA, Mul(Num(-1), traceB))), "", "",
             "tr(A) = tr(B)");
    addCheck(r, "check.similar_matrices_share_the_determinant",
             zeroEx(Add(determinantByCofactors(A),
                        Mul(Num(-1), determinantByCofactors(B)))),
             "", "", "det(A) = det(B)");

    r.solution = Sym("B = P^{-1} A P = " + matText(B));
    r.functions.push_back("B = " + matText(B));
    r.functions.push_back("P^{-1} = " + matText(inv.value));
    return r;
}

// ---------------------------------------------------------------- exp(At)
Result linalgMatrixExp(const TopicRequest& req) {
    Result r;
    baseId(r, "linalg_matrix_exp", "t");
    const std::string rawMatrix =
        req.matrixText("matrix", "0, 1; -1, 0");
    // A complex-valued numeric matrix is handled by the dense complex
    // exponential; the symbolic real route below is kept unchanged for the
    // exact e^{At} cases.
    linalg_adv::CMat complexA;
    std::string complexCode;
    bool complexInput = false;
    if (linalg_adv::parseComplexMatrix(rawMatrix, complexA, complexCode, 80)) {
        for (const auto& row : complexA) {
            for (const linalg_adv::C& z : row) {
                if (std::fabs(z.imag()) >
                    1e-12 * std::max(1.0, std::abs(z))) {
                    complexInput = true;
                    break;
                }
            }
            if (complexInput) break;
        }
    }
    if (complexInput) {
        const int n = (int)complexA.size();
        if (n == 0 || (int)complexA.front().size() != n) {
            failCode(r, "linalg_not_square");
            return r;
        }
        for (const auto& row : complexA) {
            if ((int)row.size() != n) {
                failCode(r, "linalg_ragged_matrix");
                return r;
            }
        }
        const double scale =
            std::max(1e-300, linalg_adv::maxAbs(complexA));
        addStep(r, "step.title.write_the_matrix",
                Sym("A = " +
                    linalg_adv::complexMatrixText(complexA, 6, scale)));
        linalg_adv::CMat E;
        std::string ecode;
        if (!linalg_adv::detail::matrixExp(complexA, E, &ecode)) {
            failCode(r, ecode.empty() ? "linalg_matrix_exp_overflow" : ecode);
            return r;
        }
        linalg_adv::CMat negA = complexA;
        for (auto& row : negA)
            for (linalg_adv::C& z : row) z = -z;
        linalg_adv::CMat Eneg;
        if (!linalg_adv::detail::matrixExp(negA, Eneg, &ecode)) {
            failCode(r, ecode.empty() ? "linalg_matrix_exp_overflow" : ecode);
            return r;
        }
        const linalg_adv::CMat I =
            linalg_adv::detail::identityC(n);
        const linalg_adv::CMat group =
            linalg_adv::multiplyC(E, Eneg);
        const double groupRes =
            linalg_adv::frobeniusNorm(
                linalg_adv::subtractC(group, I)) /
            std::max({1e-300, linalg_adv::frobeniusNorm(E),
                      linalg_adv::frobeniusNorm(Eneg),
                      linalg_adv::frobeniusNorm(group)});
        addStep(r, "step.title.exponentiate_the_diagonal",
                Sym("e^{A} = " +
                    linalg_adv::complexMatrixText(E, 8, scale)),
                "step.note.the_exponential_of_a_complex_matrix");
        addCheck(r, "check.matrix_exponential_inverse_holds",
                 groupRes <= 1e-7, "", "",
                 "||exp(A) exp(-A) - I|| / scale = " +
                     numStr(groupRes, 6));
        const linalg_adv::CMat iA =
            linalg_adv::detail::scaleC(complexA, linalg_adv::C(0.0, 1.0));
        if (linalg_adv::isHermitian(iA)) {
            const double unitaryRes =
                linalg_adv::frobeniusNorm(linalg_adv::subtractC(
                    linalg_adv::multiplyC(linalg_adv::adjoint(E), E), I)) /
                std::max({1e-300, linalg_adv::frobeniusNorm(E) *
                                      linalg_adv::frobeniusNorm(E)});
            addCheck(r, "check.complex_exponential_is_unitary",
                     unitaryRes <= 1e-7, "", "",
                     "||exp(A)^H exp(A) - I|| = " +
                         numStr(unitaryRes, 6));
        }
        const std::string expText =
            "e^{A} = " + linalg_adv::complexMatrixText(E, 8, scale);
        r.functions.push_back(expText);
        r.functions.push_back("||exp(A) exp(-A) - I|| / scale = " +
                              numStr(groupRes, 6));
        r.solution = Sym(expText + ",   residual = " + numStr(groupRes, 6));
        return r;
    }
    SMat A;
    std::string code;
    if (!parseMatrixText(rawMatrix, A, code, 8)) {
        failCode(r, code);
        return r;
    }
    if (A.size() != A.front().size()) {
        failCode(r, "linalg_not_square");
        return r;
    }
    const int n = (int)A.size();
    double numericScale = 0.0;
    for (const auto& row : A)
        for (const auto& entry : row) {
            bool ok = false;
            const double v = evalReal(entry, {}, &ok);
            if (ok && std::isfinite(v))
                numericScale = std::max(numericScale, std::fabs(v));
        }
    const double aScale = std::max(1e-300, numericScale);
    addStep(r, "step.title.write_the_matrix", Sym("A = " + matText(A)));

    if (n == 1) {
        const Ex e = Fn("exp", {Mul(A[0][0], Sym("t"))});
        r.solution = Sym("e^{At} = [" + plain(e) + "]");
        r.functions.push_back("e^{At} = [" + plain(e) + "]");
        addStep(r, "step.title.exponentiate_the_diagonal",
                Sym("e^{At} = [" + plain(e) + "]"),
                "step.note.the_exponential_of_a_diagonal_entry_is_a_scalar_exponential");
        return r;
    }

    if (n == 2) {
        const Ex trace = Add(A[0][0], A[1][1]);
        const Ex det = Add(Mul(A[0][0], A[1][1]),
                           Mul(Num(-1), Mul(A[0][1], A[1][0])));
        const Ex disc = Add(Mul(trace, trace), Mul(Num(-4), det));
        if (hasSymbols(disc)) {
            // The sign of the discriminant is unknown, so the closed 2x2
            // formula is not available; fall through to diagonalization.
        } else {
        bool ok = false;
        const double d = evalReal(disc, {}, &ok);
        if (!ok || !std::isfinite(d)) {
            failCode(r, "linalg_numeric_required");
            return r;
        }
        addStep(r, "step.title.compute_trace_and_determinant",
                Sym("tr(A) = " + plain(trace) + ",   det(A) = " + plain(det) +
                    ",   discriminant = " + plain(disc)),
                "step.note.the_trace_and_determinant_give_the_eigenvalues");

        const Ex half = Mul(trace, Num(Rational(1, 2)));
        SMat M(n, std::vector<Ex>(n, Num(0)));
        for (int i = 0; i < n; ++i)
            for (int j = 0; j < n; ++j)
                M[i][j] = (i == j) ? simp(Add(A[i][j], Mul(Num(-1), half)))
                                   : A[i][j];
        const Ex alpha = Fn("exp", {Mul(half, Sym("t"))});
        SMat E(n, std::vector<Ex>(n, Num(0)));
        if (std::fabs(d) < 1e-12 * std::max(1e-300, aScale * aScale)) {
            for (int i = 0; i < n; ++i)
                for (int j = 0; j < n; ++j) {
                    const Ex id = (i == j) ? Num(1) : Num(0);
                    E[i][j] = simp(Mul(alpha, Add(id, Mul(Sym("t"), M[i][j]))));
                }
            addStep(r, "step.title.exponentiate_the_diagonal",
                    Sym("e^{At} = e^{tr(A)t/2} (I + t (A - tr(A)/2 I))"),
                    "step.note.a_repeated_eigenvalue_adds_a_linear_term");
        } else if (d > 0) {
            const Ex root = simp(Sqrt(disc));
            const Ex halfRoot = Mul(root, Num(Rational(1, 2)));
            const Ex ch = Fn("cosh", {Mul(halfRoot, Sym("t"))});
            const Ex sh = Fn("sinh", {Mul(halfRoot, Sym("t"))});
            const Ex coef = Mul(Num(2), sh, Pow(root, Num(-1)));
            for (int i = 0; i < n; ++i)
                for (int j = 0; j < n; ++j) {
                    const Ex id = (i == j) ? Num(1) : Num(0);
                    E[i][j] = simp(Mul(alpha, Add(Mul(ch, id),
                                                  Mul(coef, M[i][j]))));
                }
            addStep(r, "step.title.exponentiate_the_diagonal",
                    Sym("e^{At} = e^{tr(A)t/2} (cosh(dt/2) I + "
                        "(2/d) sinh(dt/2) (A - tr(A)/2 I)),   d = sqrt(disc)"),
                    "step.note.real_eigenvalues_give_hyperbolic_functions");
        } else {
            const Ex omega = simp(Sqrt(Mul(Num(-1), disc)));
            const Ex halfOmega = Mul(omega, Num(Rational(1, 2)));
            const Ex co = Fn("cos", {Mul(halfOmega, Sym("t"))});
            const Ex si = Fn("sin", {Mul(halfOmega, Sym("t"))});
            const Ex coef = Mul(Num(2), si, Pow(omega, Num(-1)));
            for (int i = 0; i < n; ++i)
                for (int j = 0; j < n; ++j) {
                    const Ex id = (i == j) ? Num(1) : Num(0);
                    E[i][j] = simp(Mul(alpha, Add(Mul(co, id),
                                                  Mul(coef, M[i][j]))));
                }
            addStep(r, "step.title.exponentiate_the_diagonal",
                    Sym("e^{At} = e^{tr(A)t/2} (cos(wt/2) I + "
                        "(2/w) sin(wt/2) (A - tr(A)/2 I)),   w = sqrt(-disc)"),
                    "step.note.complex_eigenvalues_give_rotation_and_decay");
        }

        SMat atZero(n, std::vector<Ex>(n, Num(0)));
        for (int i = 0; i < n; ++i)
            for (int j = 0; j < n; ++j)
                atZero[i][j] = tidy(substitute(E[i][j], "t", Num(0)));
        addCheck(r, "check.exponential_at_zero_is_the_identity",
                 isIdentity(atZero), "", "", "e^{0} = I");
        r.solution = Sym("e^{At} = " + matText(E));
        r.functions.push_back("e^{At} = " + matText(E));
        return r;
        }
    }

    const Diagonalization d = diagonalizeMatrix(A);
    if (!d.ok) {
        failCode(r, d.code);
        return r;
    }
    SMat E(n, std::vector<Ex>(n, Num(0)));
    for (int i = 0; i < n; ++i)
        E[i][i] = Fn("exp", {Mul(d.eigenvalues[i], Sym("t"))});
    SMat expAt;
    if (d.numeric) {
        // P and P^{-1} hold decimal symbols, so multiplying them would leave
        // products like "0.42*0.12*exp(...)".  Combine the coefficients as
        // complex doubles and emit one rounded term per eigenvalue, pairing
        // conjugates into real cos/sin terms.
        const std::vector<std::complex<double>>& lam = d.cValues;
        const size_t m = lam.size();
        expAt.assign(n, std::vector<Ex>(n, Num(0)));
        for (int i = 0; i < n; ++i) {
            for (int j = 0; j < n; ++j) {
                std::vector<bool> used(m, false);
                std::vector<Ex> terms;
                for (size_t k = 0; k < m; ++k) {
                    if (used[k]) continue;
                    used[k] = true;
                    const std::complex<double> ck = d.cP[i][k] * d.cPinv[k][j];
                    if (std::fabs(lam[k].imag()) <= 1e-9 * aScale) {
                        if (std::abs(ck) < 1e-12 * aScale) continue;
                        terms.push_back(
                            Mul(approxEx(ck.real()),
                                Fn("exp", {Mul(approxEx(lam[k].real()),
                                              Sym("t"))})));
                        continue;
                    }
                    size_t partner = m;
                    for (size_t k2 = k + 1; k2 < m; ++k2) {
                        if (used[k2]) continue;
                        if (std::abs(lam[k2] - std::conj(lam[k])) <
                            1e-6 * std::max({std::abs(lam[k]),
                                             std::abs(lam[k2]),
                                             1e-12 * aScale})) {
                            partner = k2;
                            break;
                        }
                    }
                    if (partner == m) {
                        failCode(r, "linalg_eigenvalues_unavailable");
                        return r;
                    }
                    used[partner] = true;
                    std::complex<double> ck2 =
                        d.cP[i][partner] * d.cPinv[partner][j];
                    // Work with the positive-imaginary eigenvalue so the
                    // cos/sin signs below are fixed.  The order of the
                    // eigenpairs is arbitrary.
                    std::complex<double> cPos = ck, cNeg = ck2;
                    double b = lam[k].imag();
                    if (b < 0) {
                        std::swap(cPos, cNeg);
                        b = -b;
                    }
                    const double cosCoef = cPos.real() + cNeg.real();
                    const double sinCoef = cNeg.imag() - cPos.imag();
                    const double a = lam[k].real();
                    Ex inside = Add(
                        Mul(approxEx(cosCoef),
                            Fn("cos", {Mul(approxEx(b), Sym("t"))})),
                        Mul(approxEx(sinCoef),
                            Fn("sin", {Mul(approxEx(b), Sym("t"))})));
                    if (std::fabs(a) < 1e-12 * aScale) {
                        terms.push_back(inside);
                    } else {
                        terms.push_back(
                            Mul(Fn("exp", {Mul(approxEx(a), Sym("t"))}),
                                inside));
                    }
                }
                expAt[i][j] = terms.empty() ? Num(0) : Add(terms);
            }
        }
    } else {
        expAt = multiplyMatrices(multiplyMatrices(d.P, E), d.Pinv);
        for (auto& row : expAt)
            for (auto& e : row) e = tidy(simp(e));
    }
    addStep(r, "step.title.build_the_diagonal_factorization",
            Sym("A = P D P^{-1},   D = " + matText(d.D)),
            "step.note.d_is_diagonal_with_the_eigenvalues_on_its_diagonal");
    addStep(r, "step.title.exponentiate_the_diagonal",
            Sym("e^{Dt} = " + matText(E)),
            "step.note.the_exponential_of_a_diagonal_entry_is_a_scalar_exponential");
    addStep(r, "step.title.multiply_the_matrix",
            Sym("e^{At} = P e^{Dt} P^{-1} = " + matText(expAt)),
            "step.note.similarity_moves_the_exponential_back_to_a");

    SMat atZero(n, std::vector<Ex>(n, Num(0)));
    for (int i = 0; i < n; ++i)
        for (int j = 0; j < n; ++j)
            atZero[i][j] = tidy(substitute(expAt[i][j], "t", Num(0)));
    addCheck(r, "check.exponential_at_zero_is_the_identity",
             d.numeric ? isIdentityNumeric(atZero) : isIdentity(atZero), "", "",
             "e^{0} = I");
    r.solution = Sym("e^{At} = " + matText(expAt));
    r.functions.push_back("e^{At} = " + matText(expAt));
    return r;
}

} // namespace linalg_detail

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility pop
#endif

} // namespace ode
