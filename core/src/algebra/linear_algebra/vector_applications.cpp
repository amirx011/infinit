// infinit — linear algebra workbenches: vector_applications implementation.
// SPDX-License-Identifier: Apache-2.0

#include "algebra/linear_algebra/internal.hpp"
#include "algebra/linear_algebra/advanced_linear.hpp"

namespace ode {

using namespace linalg_detail;

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility push(hidden)
#endif

namespace linalg_detail {

// ---------------------------------------------------------------- applications
bool entryHasImagUnit(const Ex& e) {
    if (!e) return false;
    if (e->isSym("i") || e->isSym("j")) return true;
    for (const Ex& a : e->args)
        if (entryHasImagUnit(a)) return true;
    return false;
}

Ex conjugateEx(const Ex& e) {
    if (!e) return e;
    if (e->isSym("i")) return Mul(Num(-1), e);
    if (e->isNum() || e->isSym()) return e;
    if (e->isAdd()) {
        std::vector<Ex> terms;
        terms.reserve(e->args.size());
        for (const auto& a : e->args) terms.push_back(conjugateEx(a));
        return Add(terms);
    }
    if (e->isMul()) {
        std::vector<Ex> factors;
        factors.reserve(e->args.size());
        for (const auto& a : e->args) factors.push_back(conjugateEx(a));
        return Mul(factors);
    }
    if (e->isPow() && e->args.size() == 2)
        return Pow(conjugateEx(e->args[0]), conjugateEx(e->args[1]));
    if (e->isFunc("conj") && e->args.size() == 1) return e->args[0];
    if (e->isFunc()) {
        std::vector<Ex> args;
        args.reserve(e->args.size());
        for (const auto& a : e->args) args.push_back(conjugateEx(a));
        return Fn(e->name, args);
    }
    return e;
}

Ex dotProduct(const std::vector<Ex>& a, const std::vector<Ex>& b) {
    Ex s = Num(0);
    for (size_t i = 0; i < a.size() && i < b.size(); ++i)
        s = Add(s, Mul(conjugateEx(a[i]), b[i]));
    return simp(s);
}

std::vector<Ex> scaleVector(const std::vector<Ex>& v, const Ex& c) {
    std::vector<Ex> out(v.size(), Num(0));
    for (size_t i = 0; i < v.size(); ++i) out[i] = simp(Mul(c, v[i]));
    return out;
}

std::vector<Ex> subtractVectors(const std::vector<Ex>& a,
                                const std::vector<Ex>& b) {
    std::vector<Ex> out(a.size(), Num(0));
    for (size_t i = 0; i < a.size(); ++i)
        out[i] = simp(Add(a[i], Mul(Num(-1), b[i])));
    return out;
}

// Deep-clean a vector before it feeds a dot product.  `simp` is enough for
// numbers, but a symbolic residual like v - B c only cancels after the strong
// simplifier, and the norm must see the cancelled entries.
std::vector<Ex> tidyVector(const std::vector<Ex>& v) {
    std::vector<Ex> out(v.size(), Num(0));
    for (size_t i = 0; i < v.size(); ++i) out[i] = tidy(v[i]);
    return out;
}

std::vector<Ex> columnVector(const SMat& A, int j) {
    std::vector<Ex> out(A.size(), Num(0));
    for (size_t i = 0; i < A.size(); ++i) out[i] = A[i][j];
    return out;
}

SMat transposeMatrix(const SMat& A) {
    if (A.empty()) return {};
    SMat T(A.front().size(), std::vector<Ex>(A.size(), Num(0)));
    for (size_t i = 0; i < A.size(); ++i)
        for (size_t j = 0; j < A[i].size(); ++j) T[j][i] = A[i][j];
    return T;
}

bool zeroVector(const std::vector<Ex>& v) {
    for (const auto& e : v)
        if (!isProvablyZero(e)) return false;
    return true;
}

std::string vectorListTuple(const std::vector<std::vector<Ex>>& vs) {
    if (vs.empty()) return "{ }";
    std::string s = "{";
    for (size_t i = 0; i < vs.size(); ++i) {
        if (i) s += ", ";
        s += tupleText(vs[i]);
    }
    return s + "}";
}

// Solve the square system G x = b and return the reduced augmented matrix.
bool solveSquareSystem(const SMat& G, const std::vector<Ex>& b,
                       std::vector<Ex>& x, Rref& g) {
    const int n = (int)G.size();
    SMat aug(n, std::vector<Ex>(n + 1, Num(0)));
    for (int i = 0; i < n; ++i) {
        for (int j = 0; j < n; ++j) aug[i][j] = G[i][j];
        aug[i][n] = b[i];
    }
    g = rowReduce(aug, true);
    for (int i = 0; i < n; ++i) {
        bool zeroRow = true;
        for (int j = 0; j < n; ++j)
            if (!isProvablyZero(g.m[i][j])) zeroRow = false;
        if (zeroRow && !isProvablyZero(g.m[i][n])) return false;
    }
    if ((int)g.pivots.size() != n) return false;
    x.assign(n, Num(0));
    for (int i = 0; i < n; ++i) {
        const int p = g.pivots[i];
        if (p >= n) return false;
        x[p] = g.m[i][n];
    }
    return true;
}

SMat gramMatrix(const SMat& B) {
    const int n = (int)B.size();
    const int k = (int)B.front().size();
    SMat G(k, std::vector<Ex>(k, Num(0)));
    for (int i = 0; i < k; ++i)
        for (int j = 0; j < k; ++j)
            G[i][j] = dotProduct(columnVector(B, i), columnVector(B, j));
    return G;
}

std::vector<Ex> matrixTransposeVector(const SMat& A,
                                      const std::vector<Ex>& v) {
    std::vector<Ex> out(A.front().size(), Num(0));
    for (int j = 0; j < (int)A.front().size(); ++j) {
        Ex s = Num(0);
        for (int i = 0; i < (int)A.size(); ++i) s = Add(s, Mul(A[i][j], v[i]));
        out[j] = simp(s);
    }
    return out;
}

// ---------------------------------------------------------------- projection
Result linalgProjection(const TopicRequest& req) {
    Result r;
    baseId(r, "linalg_projection", "p");
    SMat V;
    std::string code;
    if (!parseMatrixText(req.text("basis", "1, 0; 0, 1"), V, code, 8)) {
        failCode(r, code);
        return r;
    }
    if (V.empty() || V.front().empty()) {
        failCode(r, "linalg_bad_matrix");
        return r;
    }
    const int n = (int)V.front().size();
    for (const auto& row : V) {
        if ((int)row.size() != n) {
            failCode(r, "linalg_bad_matrix");
            return r;
        }
    }
    std::string mode = req.text("mode", "vector");
    for (char& c : mode)
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    if (mode == "matrix") {
        addStep(r, "step.title.write_the_vectors", Sym(vectorListText(V, "b_")),
                "step.note.the_columns_of_the_matrix_are_the_vectors");
        const SMat B = columnMatrix(V);
        const SMat G = gramMatrix(B);
        addStep(r, "step.title.build_the_gram_matrix",
                Sym("B^T B = " + matText(G)),
                "step.note.the_normal_equations_make_the_residual_orthogonal");
        const Inverse inv = inverseByGaussJordan(G, true);
        if (!inv.ok) {
            failCode(r, "linalg_dependent_basis");
            return r;
        }
        if (inv.symbolic)
            r.assumptions.push_back("assumption.generic_symbolic_pivots");
        for (const auto& op : inv.ops)
            addStep(r, "step.title.eliminate", Sym(op));
        addStep(r, "step.title.invert_the_matrix",
                Sym("(B^T B)^{-1} = " + matText(inv.value)),
                "step.note.the_inverse_is_read_off_the_right_half");
        const SMat Bt = transposeMatrix(B);
        SMat P = multiplyMatrices(multiplyMatrices(B, inv.value), Bt);
        for (auto& row : P)
            for (Ex& e : row) e = tidy(e);
        const SMat I = identityMatrix(n);
        SMat comp(n, std::vector<Ex>(n, Num(0)));
        for (int i = 0; i < n; ++i)
            for (int j = 0; j < n; ++j)
                comp[i][j] = tidy(Add(I[i][j], Mul(Num(-1), P[i][j])));
        SMat P2 = multiplyMatrices(P, P);
        for (auto& row : P2)
            for (Ex& e : row) e = tidy(e);
        addStep(r, "step.title.compute_the_projection",
                Sym("P = B (B^T B)^{-1} B^T = " + matText(P)),
                "step.note.the_projection_is_the_closest_point_in_the_subspace");
        addStep(r, "step.title.compute_the_projection",
                Sym("I - P = " + matText(comp)),
                "step.note.the_residual_is_orthogonal_to_every_basis_vector");
        addCheck(r, "check.projection_matrix_is_idempotent",
                 matricesEqual(P2, P), "", "", "P^2 = P");
        addCheck(r, "check.projection_matrix_is_symmetric",
                 matricesEqual(transposeMatrix(P), P), "", "", "P^T = P");
        Ex tr = Num(0);
        for (int i = 0; i < n; ++i) tr = simp(Add(tr, P[i][i]));
        const int rank = vectorSetRank(V);
        addCheck(r, "check.projection_matrix_trace_equals_rank",
                 zeroEx(tidy(Add(tr, Mul(Num(-1), Num(rank))))), "", "",
                 "tr(P) = rank(B) = " + std::to_string(rank));
        r.functions.push_back("P = " + matText(P));
        r.functions.push_back("I - P = " + matText(comp));
        r.solution = Sym("P = " + matText(P) + ",   I - P = " + matText(comp));
        return r;
    }
    std::vector<Ex> v;
    if (!parseVectorText(req.text("vector", "3, 4"), v, code)) {
        failCode(r, code);
        return r;
    }
    if ((int)v.size() != n) {
        failCode(r, "linalg_dimension_mismatch");
        return r;
    }

    addStep(r, "step.title.write_the_vectors", Sym(vectorListText(V, "b_")),
            "step.note.the_columns_of_the_matrix_are_the_vectors");
    addStep(r, "step.title.write_the_vectors",
            Sym("v = " + tupleText(v)),
            "step.note.the_normal_equations_make_the_residual_orthogonal");

    const SMat B = columnMatrix(V);
    const SMat G = gramMatrix(B);
    const std::vector<Ex> rhs = matrixTransposeVector(B, v);
    addStep(r, "step.title.build_the_gram_matrix",
            Sym("B^T B = " + matText(G) + ",   B^T v = " +
                tupleText(rhs)),
            "step.note.the_normal_equations_make_the_residual_orthogonal");

    std::vector<Ex> c;
    Rref g;
    if (!solveSquareSystem(G, rhs, c, g)) {
        failCode(r, "linalg_dependent_basis");
        return r;
    }
    if (g.symbolic) r.assumptions.push_back("assumption.generic_symbolic_pivots");
    for (const auto& op : g.ops) addStep(r, "step.title.eliminate", Sym(op));
    addStep(r, "step.title.solve_the_normal_equations",
            Sym("c = " + tupleText(c)),
            "step.note.the_normal_equations_make_the_residual_orthogonal");

    const std::vector<Ex> p = tidyVector(linearCombination(V, c));
    const std::vector<Ex> residual = tidyVector(subtractVectors(v, p));
    addStep(r, "step.title.compute_the_projection",
            Sym("proj_W(v) = " + tupleText(p)),
            "step.note.the_projection_is_the_closest_point_in_the_subspace");
    addStep(r, "step.title.compute_the_residual",
            Sym("v - proj_W(v) = " + tupleText(residual)),
            "step.note.the_residual_is_orthogonal_to_every_basis_vector");

    bool orthogonal = true;
    for (int i = 0; i < (int)V.size(); ++i) {
        const Ex d = dotProduct(columnVector(B, i), residual);
        if (!zeroEx(d)) orthogonal = false;
    }
    addCheck(r, "check.residual_is_orthogonal_to_the_basis", orthogonal, "", "",
             "B^T (v - p) = 0");
    addCheck(r, "check.projection_lies_in_the_span",
             combineToTarget(V, p).found, "", "", "p = B c");

    const Ex norm2 = dotProduct(residual, residual);
    const Ex norm = simp(Sqrt(norm2));
    addStep(r, "step.title.compute_the_residual",
            Sym("||v - proj_W(v)|| = " + plain(norm)),
            "step.note.the_norm_measures_the_distance_to_the_subspace");

    r.solution = Sym("proj_W(v) = " + tupleText(p) +
                     ",   v - proj_W(v) = " + tupleText(residual) +
                     ",   distance = " + plain(norm));
    addNumericVectorStep(r, p, "proj_W(v)");
    return r;
}

// ---------------------------------------------------------------- Gram–Schmidt
Result linalgGramSchmidt(const TopicRequest& req) {
    Result r;
    baseId(r, "linalg_gram_schmidt", "q");
    SMat V;
    std::string code;
    if (!parseMatrixText(req.text("vectors", "1, 0; 1, 1; 0, 1"), V, code, 8)) {
        failCode(r, code);
        return r;
    }
    addStep(r, "step.title.write_the_vectors", Sym(vectorListText(V, "v_")),
            "step.note.the_columns_of_the_matrix_are_the_vectors");

    std::vector<std::vector<Ex>> orthogonal;
    std::vector<std::vector<Ex>> orthonormal;
    bool dependent = false;
    for (size_t k = 0; k < V.size(); ++k) {
        std::vector<Ex> u = V[k];
        for (const auto& q : orthogonal) {
            const Ex denom = dotProduct(q, q);
            if (zeroEx(denom)) continue;
            const Ex coeff = simp(Mul(dotProduct(V[k], q), Pow(denom, Num(-1))));
            u = subtractVectors(u, scaleVector(q, coeff));
        }
        u = tidyVector(u);
        if (zeroVector(u)) {
            dependent = true;
            addStep(r, "step.title.orthogonalize_each_vector",
                    Sym("v_" + std::to_string(k + 1) +
                        " is a linear combination of the previous vectors"),
                    "step.note.subtract_the_projection_onto_the_previous_vectors");
            continue;
        }
        addStep(r, "step.title.orthogonalize_each_vector",
                Sym("u_" + std::to_string(orthogonal.size() + 1) + " = " +
                    tupleText(u)),
                "step.note.subtract_the_projection_onto_the_previous_vectors");
        orthogonal.push_back(u);
    }
    if (dependent) r.warnings.push_back("warning.linearly_dependent");

    for (const auto& u : orthogonal) {
        const Ex denom = dotProduct(u, u);
        const Ex norm = simp(Sqrt(denom));
        orthonormal.push_back(scaleVector(u, Pow(norm, Num(-1))));
    }

    addStep(r, "step.title.normalize_the_basis",
            Sym("orthogonal: " + vectorListTuple(orthogonal) +
                ",   orthonormal: " + vectorListTuple(orthonormal)),
            "step.note.the_normalized_vectors_have_unit_length");

    bool orthogonalOk = true;
    for (size_t i = 0; i < orthogonal.size(); ++i)
        for (size_t j = i + 1; j < orthogonal.size(); ++j)
            if (!zeroEx(dotProduct(orthogonal[i], orthogonal[j])))
                orthogonalOk = false;
    addCheck(r, "check.orthogonal_basis_vectors_are_orthogonal", orthogonalOk,
             "", "", "u_i . u_j = 0 for i != j");

    bool unitOk = true;
    for (const auto& q : orthonormal)
        if (!zeroEx(Add(dotProduct(q, q), Num(-1)))) unitOk = false;
    addCheck(r, "check.orthonormal_vectors_have_unit_length", unitOk, "", "",
             "q_i . q_i = 1");

    bool spans = vectorSetRank(SMat(orthogonal.begin(), orthogonal.end())) ==
                 vectorSetRank(V);
    addCheck(r, "check.basis_spans_the_vectors", spans, "", "",
             "rank = " + std::to_string(vectorSetRank(V)));

    r.solution = Sym("orthogonal basis = " + vectorListTuple(orthogonal) +
                     ",   orthonormal basis = " + vectorListTuple(orthonormal));
    for (size_t i = 0; i < orthogonal.size(); ++i) {
        r.functions.push_back("u_" + std::to_string(i + 1) + " = " +
                              vectorText(orthogonal[i]));
        r.functions.push_back("q_" + std::to_string(i + 1) + " = " +
                              vectorText(orthonormal[i]));
    }
    return r;
}

Result linalgQr(const TopicRequest& req) {
    Result r;
    baseId(r, "linalg_qr", "Q");
    SMat A;
    std::string code;
    if (!parseMatrixText(req.matrixText("matrix", "1, 1; 1, 0; 0, 1"), A, code, 64,
                         64)) {
        failCode(r, code);
        return r;
    }
    const int m = (int)A.size();
    const int n = (int)A.front().size();
    if (m < n) {
        // A wide matrix has no full-column-rank QR with m rows: the reduced
        // factorisation would need Q with more columns than rows.  Say that
        // instead of pretending the columns are dependent.
        failCode(r, "linalg_requires_tall_matrix");
        return r;
    }
    bool complexInput = false;
    for (const auto& row : A)
        for (const auto& entry : row)
            if (entryHasImagUnit(entry)) complexInput = true;
    if (complexInput) {
        linalg_adv::CMat C, Qc, Rc;
        if (!linalg_adv::parseComplexMatrix(
                req.matrixText("matrix", "1, 1; 1, 0; 0, 1"), C, code, 64)) {
            failCode(r, code);
            return r;
        }
        if (!linalg_adv::complexQr(C, Qc, Rc, &code, false)) {
            failCode(r, code.empty() ? "linalg_unavailable" : code);
            return r;
        }
        addStep(r, "step.title.write_the_matrix",
                Sym("A = " + linalg_adv::complexMatrixText(C)));
        const double scale = std::max(1e-300, linalg_adv::maxAbs(C));
        addStep(r, "step.title.build_q_and_r",
                Sym("Q = " + linalg_adv::complexMatrixText(Qc, 8, scale) +
                    ",   R = " + linalg_adv::complexMatrixText(Rc, 8, scale)),
                "step.note.q_has_orthonormal_columns_and_r_is_upper_triangular");
        const linalg_adv::CMat recon = linalg_adv::multiplyC(Qc, Rc);
        double diff = 0.0;
        for (int i = 0; i < m; ++i)
            for (int j = 0; j < n; ++j)
                diff = std::max(diff, std::abs(recon[i][j] - C[i][j]));
        const bool reconstructs = diff <= 1e-7 * scale;
        const linalg_adv::CMat G =
            linalg_adv::multiplyC(linalg_adv::adjoint(Qc), Qc);
        double orthoDiff = 0.0;
        for (int i = 0; i < n; ++i)
            for (int j = 0; j < n; ++j)
                orthoDiff = std::max(
                    orthoDiff,
                    std::abs(G[i][j] - (i == j ? linalg_adv::C(1.0, 0.0)
                                               : linalg_adv::C(0.0, 0.0))));
        const bool orthonormal = orthoDiff <= 1e-7;
        addCheck(r, "check.qr_reconstructs_the_matrix", reconstructs, "", "",
                 "Q R = A");
        addCheck(r, "check.q_has_orthonormal_columns", orthonormal, "", "",
                 "Q^H Q = I");
        const std::string qText = linalg_adv::complexMatrixText(Qc, 8, scale);
        const std::string rText = linalg_adv::complexMatrixText(Rc, 8, scale);
        r.solution = Sym("Q = " + qText + ",   R = " + rText);
        r.functions.push_back("Q = " + qText);
        r.functions.push_back("R = " + rText);
        return r;
    }
    addStep(r, "step.title.write_the_matrix", Sym("A = " + matText(A)));

    std::vector<std::vector<Ex>> q;
    std::vector<std::vector<Ex>> orthogonal;
    std::vector<Ex> norms;
    for (int j = 0; j < n; ++j) {
        std::vector<Ex> u = columnVector(A, j);
        // Project on the unnormalised vectors: their coefficients stay
        // rational, so the strong simplifier never has to rationalise a
        // nested radical.  Normalising first overflows int64 on ordinary
        // 4x3 integer matrices.
        for (size_t i = 0; i < orthogonal.size(); ++i) {
            const Ex denom = dotProduct(orthogonal[i], orthogonal[i]);
            if (zeroEx(denom)) continue;
            const Ex coeff = simp(Mul(dotProduct(columnVector(A, j),
                                                 orthogonal[i]),
                                      Pow(denom, Num(-1))));
            u = subtractVectors(u, scaleVector(orthogonal[i], coeff));
        }
        u = tidyVector(u);
        if (zeroVector(u)) {
            failCode(r, "linalg_not_full_column_rank");
            return r;
        }
        const Ex norm = simp(Sqrt(dotProduct(u, u)));
        orthogonal.push_back(u);
        norms.push_back(norm);
        q.push_back(scaleVector(u, Pow(norm, Num(-1))));
    }

    SMat Q(m, std::vector<Ex>(n, Num(0)));
    for (int j = 0; j < n; ++j)
        for (int i = 0; i < m; ++i) Q[i][j] = q[j][i];
    SMat R(n, std::vector<Ex>(n, Num(0)));
    for (int i = 0; i < n; ++i)
        for (int j = i; j < n; ++j)
            R[i][j] = tidy(Mul(dotProduct(orthogonal[i], columnVector(A, j)),
                               Pow(norms[i], Num(-1))));

    addStep(r, "step.title.build_q_and_r",
            Sym("Q = " + matText(Q) + ",   R = " + matText(R)),
            "step.note.q_has_orthonormal_columns_and_r_is_upper_triangular");

    bool numericInput = true;
    for (const auto& row : A)
        for (const auto& entry : row)
            if (hasSymbols(entry)) numericInput = false;

    bool reconstructs = false;
    bool orthonormal = false;
    if (numericInput) {
        std::vector<std::vector<double>> Qn, Rn, An;
        if (numericMatrix(Q, Qn) && numericMatrix(R, Rn) &&
            numericMatrix(A, An)) {
            double aMax = 0.0;
            for (const auto& row : An)
                for (double v : row) aMax = std::max(aMax, std::fabs(v));
            const double aRef = std::max(1e-300, aMax);
            reconstructs =
                closeMatrix(multiplyNumeric(Qn, Rn), An, 1e-7 * aRef);
            std::vector<std::vector<double>> identity(
                n, std::vector<double>(n, 0.0));
            for (int i = 0; i < n; ++i) identity[i][i] = 1.0;
            orthonormal = closeMatrix(
                multiplyNumeric(transposeNumeric(Qn), Qn), identity, 1e-7);
        }
    } else {
        reconstructs = matricesEqual(multiplyMatrices(Q, R), A);
        orthonormal =
            isIdentity(multiplyMatrices(transposeMatrix(Q), Q));
    }
    addCheck(r, "check.qr_reconstructs_the_matrix", reconstructs, "", "",
             "Q R = A");
    addCheck(r, "check.q_has_orthonormal_columns", orthonormal, "", "",
             "Q^T Q = I");

    r.solution = Sym("Q = " + matText(Q) + ",   R = " + matText(R));
    r.functions.push_back("Q = " + matText(Q));
    r.functions.push_back("R = " + matText(R));
    return r;
}

// ---------------------------------------------------------------- least squares
Result linalgLeastSquares(const TopicRequest& req) {
    Result r;
    baseId(r, "linalg_least_squares", "x");
    SMat A;
    std::string code;
    if (!parseMatrixText(req.matrixText("matrix", "1, 0; 0, 1; 1, 1"), A, code, 64,
                         64)) {
        failCode(r, code);
        return r;
    }
    std::vector<Ex> b;
    if (!parseVectorText(req.text("rhs", "1; 2; 3"), b, code)) {
        failCode(r, "linalg_bad_rhs");
        return r;
    }
    const int m = (int)A.size();
    const int n = (int)A.front().size();
    if ((int)b.size() != m) {
        failCode(r, "linalg_dimension_mismatch");
        return r;
    }
    if (m < n) {
        // A wide matrix has no full-column-rank QR with m rows: the reduced
        // factorisation would need Q with more columns than rows.  Say that
        // instead of pretending the columns are dependent.
        failCode(r, "linalg_requires_tall_matrix");
        return r;
    }

    addStep(r, "step.title.write_the_matrix",
            Sym("A = " + matText(A) + ",   b = " + tupleText(b)),
            "step.note.the_normal_equations_make_the_residual_orthogonal");

    const SMat G = multiplyMatrices(transposeMatrix(A), A);
    const std::vector<Ex> rhs = matrixTransposeVector(A, b);
    addStep(r, "step.title.build_the_normal_equations",
            Sym("A^T A = " + matText(G) + ",   A^T b = " + tupleText(rhs)),
            "step.note.the_normal_equations_make_the_residual_orthogonal");

    std::vector<Ex> x;
    Rref g;
    if (!solveSquareSystem(G, rhs, x, g)) {
        failCode(r, "linalg_not_full_column_rank");
        return r;
    }
    if (g.symbolic) r.assumptions.push_back("assumption.generic_symbolic_pivots");
    for (const auto& op : g.ops) addStep(r, "step.title.eliminate", Sym(op));
    addStep(r, "step.title.solve_the_normal_equations",
            Sym("x = " + tupleText(x)),
            "step.note.the_normal_equations_make_the_residual_orthogonal");

    const std::vector<Ex> p = tidyVector(multiplyMatrixVector(A, x));
    const std::vector<Ex> residual = tidyVector(subtractVectors(b, p));
    addStep(r, "step.title.compute_the_residual",
            Sym("A x = " + tupleText(p) + ",   b - A x = " +
                tupleText(residual)),
            "step.note.the_residual_is_orthogonal_to_every_basis_vector");

    bool normalOk = true;
    const std::vector<Ex> normalResidual = matrixTransposeVector(A, residual);
    for (const auto& e : normalResidual)
        if (!zeroEx(e)) normalOk = false;
    addCheck(r, "check.normal_equations_hold", normalOk, "", "",
             "A^T (b - A x) = 0");
    addCheck(r, "check.residual_is_orthogonal_to_the_columns", normalOk, "", "",
             "A^T r = 0");

    const Ex norm = simp(Sqrt(dotProduct(residual, residual)));
    r.solution = Sym("x = " + tupleText(x) + ",   residual = " +
                     tupleText(residual) + ",   ||r|| = " + plain(norm));
    addNumericVectorStep(r, x, "x");
    return r;
}

} // namespace linalg_detail

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility pop
#endif

} // namespace ode
