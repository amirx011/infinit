// infinit — calculus workbench topics: linear_algebra implementation.
// SPDX-License-Identifier: Apache-2.0

#include "workbenches/internal.hpp"
#include "algebra/linear_algebra/advanced_linear.hpp"
#include "algebra/linear_algebra/advanced_linear_detail.hpp"
#include "foundation/numeric/numeric.hpp"

#include <complex>

namespace ode {

using namespace topics_detail;

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility push(hidden)
#endif

namespace topics_detail {

// ---------------------------------------------------------------- linear system
Result linearSystem(const TopicRequest& req, bool en) {
    Result r;
    baseId(r, "topic", "linear_system", "t");
    const std::string rawMatrix = req.matrixText("matrix", "");
    linalg_adv::CMat cMat;
    std::string cMcode;
    bool parsedMatrix = false;
    if (!rawMatrix.empty()) {
        if (!linalg_adv::parseComplexMatrix(rawMatrix, cMat, cMcode, 80)) {
            failCode(r, cMcode.empty() ? "linalg_bad_matrix" : cMcode);
            return r;
        }
        parsedMatrix = true;
        if (cMat.empty()) {
            failCode(r, "linalg_bad_matrix");
            return r;
        }
        const size_t n0 = cMat.front().size();
        for (const auto& row : cMat)
            if (row.size() != n0 || row.size() != cMat.size()) {
                failCode(r, "linalg_not_square");
                return r;
            }
    }
    bool complexMatrix = false;
    if (parsedMatrix) {
        for (const auto& row : cMat)
            for (const auto& z : row)
                if (std::fabs(z.imag()) > 1e-12 * std::max(1.0, std::abs(z)))
                    complexMatrix = true;
    }
    // Complex-valued linear systems: build the fundamental matrix Phi(t) =
    // exp(t A) numerically with the complex Schur/exp machinery and verify
    // the two defining identities.  This path is genuinely approximate, so
    // closedForm is false.
    if (parsedMatrix && complexMatrix) {
        const int n = (int)cMat.size();
        const double scale = std::max(1e-300, linalg_adv::maxAbs(cMat));
        r.closedForm = false;
        r.numericOnly = true;
        r.normalized = Sym("X' = A X");
        r.order = 1;
        addStep(r, "step.title.write_the_coefficient_matrix",
                Sym("A = " + linalg_adv::complexMatrixText(cMat, 6, scale)),
                "step.note.the_system_is_x_ax_by_y_cx_dy");
        linalg_adv::CMat E, I = linalg_adv::detail::identityC(n);
        std::string ecode;
        if (!linalg_adv::detail::matrixExp(cMat, E, &ecode)) {
            failCode(r, ecode.empty() ? "linalg_matrix_exp_overflow" : ecode);
            return r;
        }
        // Phi(0) = exp(0) = I.
        linalg_adv::CMat Z(n, std::vector<linalg_adv::C>(n, linalg_adv::C(0, 0)));
        linalg_adv::CMat Phi0;
        if (!linalg_adv::detail::matrixExp(Z, Phi0, &ecode)) {
            failCode(r, ecode.empty() ? "linalg_matrix_exp_overflow" : ecode);
            return r;
        }
        const double zeroRes =
            linalg_adv::frobeniusNorm(linalg_adv::subtractC(Phi0, I));
        addCheck(r, "check.phi_at_zero_is_the_identity", zeroRes <= 1e-9, "", "",
                 "||Phi(0) - I||_F = " + numStr(zeroRes, 4));
        // Phi'(t) = A Phi(t): central difference of exp((1 +/- h) A) against A exp(A).
        const double h = 1e-5;
        linalg_adv::CMat Ap = linalg_adv::detail::scaleC(cMat, linalg_adv::C(1.0 + h, 0));
        linalg_adv::CMat Am = linalg_adv::detail::scaleC(cMat, linalg_adv::C(1.0 - h, 0));
        linalg_adv::CMat Ep, Em;
        if (!linalg_adv::detail::matrixExp(Ap, Ep, &ecode) ||
            !linalg_adv::detail::matrixExp(Am, Em, &ecode)) {
            failCode(r, ecode.empty() ? "linalg_matrix_exp_overflow" : ecode);
            return r;
        }
        linalg_adv::CMat dPhi(n, std::vector<linalg_adv::C>(n, linalg_adv::C(0, 0)));
        for (int i = 0; i < n; ++i)
            for (int j = 0; j < n; ++j)
                dPhi[i][j] = (Ep[i][j] - Em[i][j]) / (2.0 * h);
        const linalg_adv::CMat APhi = linalg_adv::multiplyC(cMat, E);
        const double odeRes = linalg_adv::frobeniusNorm(
            linalg_adv::subtractC(dPhi, APhi));
        const double odeScale = std::max(
            {1e-300, linalg_adv::frobeniusNorm(dPhi),
             linalg_adv::frobeniusNorm(APhi)});
        const double relOde = odeRes / odeScale;
        addCheck(r, "check.phi_satisfies_the_system", relOde <= 1e-6, "", "",
                 "||Phi' - A Phi|| / scale = " + numStr(relOde, 6));
        addStep(r, "step.title.write_the_general_solution",
                Sym("Phi(t) = exp(t A),  Phi(1) = " +
                    linalg_adv::complexMatrixText(E, 6, scale)),
                "step.note.the_exponential_of_a_complex_matrix");
        r.solution = Sym("X(t) = exp(t A) C,  exp(A) = " +
                         linalg_adv::complexMatrixText(E, 6, scale));
        return r;
    }
    const double a = parsedMatrix ? cMat[0][0].real() : req.number("a", 0.0);
    const double b = parsedMatrix ? cMat[0][1].real() : req.number("b", 1.0);
    const double c = parsedMatrix ? cMat[1][0].real() : req.number("c", -1.0);
    const double d = parsedMatrix ? cMat[1][1].real() : req.number("d", 0.0);
    const double tr = a + d;
    const double det = a * d - b * c;
    const double disc = tr * tr - 4.0 * det;
    const double entryScale =
        std::max({std::fabs(a), std::fabs(b), std::fabs(c), std::fabs(d)});
    const double entryRef = std::max(entryScale, 1e-300);
    const double trTol = 1e-9 * entryRef;
    const double discTol = 1e-9 * entryRef * entryRef;
    r.normalized = Sym("X' = A X");
    r.order = 1;

    addStep(r, "step.title.write_the_coefficient_matrix", Sym("A = [[" + numStr(a) + ", " + numStr(b) + "], [" + numStr(c) + ", " + numStr(d) + "]]"), "step.note.the_system_is_x_ax_by_y_cx_dy");
    addStep(r, "step.title.compute_trace_and_determinant", Sym("tr = " + numStr(tr) + ",  det = " + numStr(det)), "step.note.the_eigenvalues_solve_lambda_2_tr_lambda_det_0");

    std::string kindEn, kindCode;
    Ex xSol, ySol;
    // Work with exact rationals so irrational eigenvalues stay as sqrt(Δ)/2
    // instead of turning into huge decimal fractions.
    const Ex A = numEx(a), B = numEx(b), C = numEx(c), D = numEx(d);
    const Ex trE = simplify(Add(A, D));
    const Ex detE = simplify(Add(Mul(A, D), Mul(Num(-1), Mul(B, C))));
    const Ex discE = simplify(Add(Mul(trE, trE), Mul(Num(-4), detE)));
    // A reliable eigenvector: (b, lambda-a) works when b != 0; otherwise the
    // matrix is triangular and (lambda-d, c) or a coordinate axis works.
    auto eigvec = [&](const Ex& lam, Ex& vx, Ex& vy) {
        if (!B->isZero()) { vx = B; vy = simplify(Add(lam, Mul(Num(-1), A))); }
        else if (!C->isZero()) { vx = simplify(Add(lam, Mul(Num(-1), D))); vy = C; }
        else if (equals(lam, A)) { vx = Num(1); vy = Num(0); }
        else { vx = Num(0); vy = Num(1); }
    };
    if (disc > discTol) {
        const Ex l1 = simplify(Mul(Add(trE, Sqrt(discE)), Num(Rational(1, 2))));
        const Ex l2 = simplify(Mul(Add(trE, Mul(Num(-1), Sqrt(discE))), Num(Rational(1, 2))));
        const double l1d = (tr + std::sqrt(disc)) / 2.0;
        kindEn = det < 0 ? "saddle" : (l1d < 0 ? "stable node" : "unstable node");
        kindCode = det < 0 ? "saddle" : (l1d < 0 ? "stable_node" : "unstable_node");
        
        Ex v1x, v1y, v2x, v2y;
        eigvec(l1, v1x, v1y);
        eigvec(l2, v2x, v2y);
        addStep(r, "step.title.eigenvalues_and_eigenvectors",
                Sym("lambda_1 = " + toPlain(l1) + ",  lambda_2 = " + toPlain(l2)),
                "", "",
                "v_1 = (" + toPlain(v1x) + ", " + toPlain(v1y) + "), v_2 = (" +
                    toPlain(v2x) + ", " + toPlain(v2y) + ")");
        const Ex e1 = expEx(Mul(l1, Sym("t")));
        const Ex e2 = expEx(Mul(l2, Sym("t")));
        xSol = Add(Mul(Sym("C_1"), v1x, e1), Mul(Sym("C_2"), v2x, e2));
        ySol = Add(Mul(Sym("C_1"), v1y, e1), Mul(Sym("C_2"), v2y, e2));
    } else if (std::fabs(disc) <= discTol) {
        const Ex l = simplify(Mul(trE, Num(Rational(1, 2))));
        const double ld = tr / 2.0;
        kindEn = ld < 0 ? "stable degenerate node" : "unstable degenerate node";
        kindCode = ld < 0 ? "stable_degenerate_node" : "unstable_degenerate_node";
        
        const bool scalar = B->isZero() && C->isZero();
        const Ex e = expEx(Mul(l, Sym("t")));
        if (scalar) {
            // A = lambda I has two independent eigenvectors.
            xSol = Mul(e, Sym("C_1"));
            ySol = Mul(e, Sym("C_2"));
            addStep(r, "step.title.repeated_eigenvalue", Sym("lambda = " + toPlain(l)), "step.note.the_matrix_is_a_multiple_of_the_identity_so_every_vector_is_an_eigenvector");
        } else {
            Ex vx, vy;
            eigvec(l, vx, vy);
            // Generalized eigenvector w with (A - lambda I) w = v.
            const Ex wx = B->isZero() ? Num(1) : Num(0);
            const Ex wy = B->isZero() ? Num(0) : Num(1);
            xSol = Mul(e, Add(Mul(Sym("C_1"), vx),
                              Mul(Sym("C_2"), Add(Mul(vx, Sym("t")), wx))));
            ySol = Mul(e, Add(Mul(Sym("C_1"), vy),
                              Mul(Sym("C_2"), Add(Mul(vy, Sym("t")), wy))));
            addStep(r, "step.title.repeated_eigenvalue", Sym("lambda = " + toPlain(l)), "step.note.one_eigenvector_is_not_enough_a_generalized_eigenvector_adds_the_t_term");
        }
    } else {
        const Ex alpha = simplify(Mul(trE, Num(Rational(1, 2))));
        const Ex beta = simplify(Mul(Sqrt(simplify(Mul(Num(-1), discE))), Num(Rational(1, 2))));
        const double alphaD = tr / 2.0;
        kindEn = std::fabs(alphaD) <= trTol ? "center" : (alphaD < 0 ? "stable spiral" : "unstable spiral");
        kindCode = std::fabs(alphaD) <= trTol ? "center" : (alphaD < 0 ? "stable_spiral" : "unstable_spiral");
        
        const Ex ux = B;
        const Ex uy = simplify(Add(alpha, Mul(Num(-1), A)));
        const Ex vy = beta;
        const Ex env = expEx(Mul(alpha, Sym("t")));
        const Ex co = cosEx(Mul(beta, Sym("t")));
        const Ex si = sinEx(Mul(beta, Sym("t")));
        xSol = Mul(env, Add(Mul(Sym("C_1"), ux, co), Mul(Sym("C_2"), ux, si)));
        ySol = Mul(env, Add(Mul(Sym("C_1"), Add(Mul(uy, co), Mul(Num(-1), vy, si))),
                            Mul(Sym("C_2"), Add(Mul(uy, si), Mul(vy, co)))));
        addStep(r, "step.title.complex_eigenvalues", Sym("alpha = " + toPlain(alpha) + ",  beta = " + toPlain(beta)), "step.note.the_real_part_controls_growth_the_imaginary_part_controls_rotation");
    }
    r.solution = xSol;
    r.functionF = xSol;
    r.functionG = ySol;
    r.typeId = kindCode;
    addStep(r, "step.title.write_the_general_solution", xSol,
            "step.note.second_component_is", "", "y(t) = " + toPretty(ySol));
    addStep(r, "step.title.classify_the_equilibrium", Sym(kindEn),
            "step.note.origin_" + kindCode);
    // Independent check: substitute the general solution into X' = A X at a
    // generic time with arbitrary constants.  A wrong eigenvector or a typo in
    // an eigenvalue leaves a non-zero residual here.
    const std::map<std::string, double> sample{
        {"t", 0.7137}, {"C_1", 0.37}, {"C_2", -1.21}};
    bool evalOk = true;
    const double xs = evalReal(xSol, sample, &evalOk);
    const double ys = evalReal(ySol, sample, &evalOk);
    const double dxs = evalReal(diff(xSol, "t"), sample, &evalOk);
    const double dys = evalReal(diff(ySol, "t"), sample, &evalOk);
    const double res1 = dxs - (a * xs + b * ys);
    const double res2 = dys - (c * xs + d * ys);
    const double scale = 1.0 + std::fabs(dxs) + std::fabs(a * xs) + std::fabs(b * ys) +
                         std::fabs(dys) + std::fabs(c * xs) + std::fabs(d * ys);
    const bool systemOk = evalOk && std::fabs(res1) <= 1e-6 * scale &&
                          std::fabs(res2) <= 1e-6 * scale;
    addCheck(r, "check.eigenvalue", systemOk, "", "",
             "X' - AX = (" + numStr(res1) + ", " + numStr(res2) + ")");
    return r;
}

} // namespace topics_detail

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility pop
#endif

} // namespace ode
