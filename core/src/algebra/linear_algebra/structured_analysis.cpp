// infinit — spectral analysis, perturbation bounds, structured matrices and
// matrix families: Gershgorin disks, eigenvalue transforms, backward/forward
// error, Vandermonde/circulant, Markov chains and orthogonal matrices.
// SPDX-License-Identifier: Apache-2.0

#include "algebra/linear_algebra/internal.hpp"
#include "algebra/linear_algebra/advanced_linear.hpp"
#include "algebra/linear_algebra/advanced_linear_detail.hpp"

#include <algorithm>
#include <cmath>
#include <complex>
#include <limits>
#include <string>
#include <utility>
#include <vector>

namespace ode {

using namespace linalg_detail;

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility push(hidden)
#endif

namespace linalg_detail {

namespace {

using linalg_adv::C;
using linalg_adv::CMat;
using linalg_adv::CVec;

std::string lowerText(std::string s) {
    for (char& c : s)
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

bool parseComplexField(const TopicRequest& req, const std::string& key,
                       const std::string& fallback, CMat& A, std::string& code) {
    if (!linalg_adv::parseComplexMatrix(req.matrixText(key, fallback), A, code))
        return false;
    if (A.empty() || A.front().empty()) {
        code = "linalg_bad_matrix";
        return false;
    }
    return true;
}

bool squareC(const CMat& A) {
    if (A.empty()) return false;
    for (const auto& row : A)
        if (row.size() != A.size()) return false;
    return true;
}

double frobC(const CMat& A) { return linalg_adv::frobeniusNorm(A); }

double relativeDifference(const CMat& A, const CMat& B) {
    const double diff = frobC(linalg_adv::subtractC(A, B));
    const double scale = std::max({frobC(A), frobC(B), 1e-300});
    return diff / scale;
}

double vectorNorm(const CVec& v) {
    double sum = 0.0;
    for (const C& z : v) sum += std::norm(z);
    return std::sqrt(sum);
}

std::string complexVectorText(const CVec& v, int digits, double scale) {
    std::string s = "[";
    for (size_t i = 0; i < v.size(); ++i) {
        if (i) s += "; ";
        s += linalg_adv::complexNumberText(v[i], digits, scale);
    }
    return s + "]";
}

void addComplexMatrixFunction(Result& r, const std::string& name, const CMat& A,
                              double scale) {
    r.functions.push_back(name + " = " +
                          linalg_adv::complexMatrixText(A, 8, scale));
}

void addComplexVectorFunction(Result& r, const std::string& name, const CVec& v,
                              double scale) {
    r.functions.push_back(name + " = " + complexVectorText(v, 8, scale));
}

bool eigenvaluesOf(const CMat& A, CVec& vals, std::string& code) {
    if (!squareC(A)) {
        code = "linalg_not_square";
        return false;
    }
    CMat Q, T;
    if (!linalg_adv::complexSchur(A, Q, T, &code)) return false;
    CMat vecs;
    if (!linalg_adv::detail::triangularEigenvectors(T, Q, vals, vecs)) {
        code = "linalg_eigenvalues_unavailable";
        return false;
    }
    return true;
}

double matchSpectrum(const CVec& lhs, const CVec& rhs) {
    if (lhs.size() != rhs.size()) return std::numeric_limits<double>::infinity();
    std::vector<bool> used(rhs.size(), false);
    double maxErr = 0.0;
    for (const C& z : lhs) {
        int best = -1;
        double bestErr = std::numeric_limits<double>::infinity();
        for (size_t j = 0; j < rhs.size(); ++j) {
            if (used[j]) continue;
            const double err = std::abs(z - rhs[j]) /
                               std::max(1.0, std::abs(z) + std::abs(rhs[j]));
            if (err < bestErr) {
                bestErr = err;
                best = (int)j;
            }
        }
        if (best < 0) return std::numeric_limits<double>::infinity();
        used[best] = true;
        maxErr = std::max(maxErr, bestErr);
    }
    return maxErr;
}

double spectralNormC(const CMat& A) {
    const linalg_adv::ComplexSvd svd = linalg_adv::complexSvd(A);
    if (!svd.ok || svd.sv.empty()) return 0.0;
    double mx = 0.0;
    for (const C& z : svd.sv) mx = std::max(mx, std::abs(z));
    return mx;
}

double conditionNumberC(const CMat& A, const CMat& Ainv) {
    return spectralNormC(A) * spectralNormC(Ainv);
}

} // namespace

// ================================================================ Gershgorin
Result linalgGershgorin(const TopicRequest& req) {
    Result r;
    baseId(r, "linalg_gershgorin", "lambda");
    r.closedForm = false;
    CMat A;
    std::string code;
    if (!parseComplexField(req, "matrix", "4, 1, 0; 1, 5, 1; 0, 1, 6", A,
                           code)) {
        failCode(r, code);
        return r;
    }
    if (!squareC(A)) {
        failCode(r, "linalg_not_square");
        return r;
    }
    const int n = (int)A.size();
    const double scale = std::max(1e-300, linalg_adv::maxAbs(A));
    addStep(r, "step.title.write_the_matrix",
            Sym("A = " + linalg_adv::complexMatrixText(A, 6, scale)));

    CVec centers(n), radii(n);
    for (int i = 0; i < n; ++i) {
        centers[i] = A[i][i];
        double radius = 0.0;
        for (int j = 0; j < n; ++j)
            if (j != i) radius += std::abs(A[i][j]);
        radii[i] = C(radius, 0.0);
    }
    std::string diskText;
    for (int i = 0; i < n; ++i) {
        if (i) diskText += ",   ";
        diskText += "|z - " +
                    linalg_adv::complexNumberText(centers[i], 6, scale) +
                    "| <= " +
                    linalg_adv::complexNumberText(radii[i], 6, scale);
    }
    addStep(r, "step.title.compute_gershgorin_disks", Sym(diskText));

    CVec values;
    if (!eigenvaluesOf(A, values, code)) {
        failCode(r, code.empty() ? "linalg_eigenvalues_unavailable" : code);
        return r;
    }
    double worst = 0.0;
    bool allInside = true;
    for (const C& lambda : values) {
        double best = std::numeric_limits<double>::infinity();
        for (int i = 0; i < n; ++i) {
            const double d = std::abs(lambda - centers[i]);
            best = std::min(best, std::max(0.0, d - radii[i].real()));
        }
        if (!std::isfinite(best)) {
            allInside = false;
            worst = std::numeric_limits<double>::infinity();
            continue;
        }
        worst = std::max(worst, best);
        if (best > 1e-7 * std::max(1.0, scale)) allInside = false;
    }
    addStep(r, "step.title.compare_transformed_spectra",
            Sym("spectrum(A) = " +
                complexVectorText(values, 6, std::max(scale, 1e-300))));
    addCheck(r, "check.all_eigenvalues_inside_gershgorin_disks", allInside,
             "", "", "max disk violation = " + numStr(worst, 6));
    addComplexVectorFunction(r, "centers", centers, scale);
    addComplexVectorFunction(r, "radii", radii, scale);
    addComplexVectorFunction(r, "eigenvalues", values, std::max(scale, 1.0));
    r.functions.push_back("max_disk_violation = " + numStr(worst, 6));
    r.solution = Sym("spectrum(A) = " +
                     complexVectorText(values, 6, std::max(scale, 1e-300)));
    return r;
}

// ================================================================ spectral transforms
Result linalgEigenTransforms(const TopicRequest& req) {
    Result r;
    baseId(r, "linalg_eigen_transforms", "lambda");
    r.closedForm = false;
    CMat A;
    std::string code;
    if (!parseComplexField(req, "matrix", "2, 1; 1, 2", A, code)) {
        failCode(r, code);
        return r;
    }
    if (!squareC(A)) {
        failCode(r, "linalg_not_square");
        return r;
    }
    const int n = (int)A.size();
    double c = req.number("c", 1.0);
    if (!std::isfinite(c)) c = 0.0;
    const double scale = std::max(1e-300, linalg_adv::maxAbs(A));
    addStep(r, "step.title.write_the_matrix",
            Sym("A = " + linalg_adv::complexMatrixText(A, 6, scale) +
                ",   c = " + numStr(c, 6)));

    CVec valsA;
    if (!eigenvaluesOf(A, valsA, code)) {
        failCode(r, code.empty() ? "linalg_eigenvalues_unavailable" : code);
        return r;
    }
    CMat Ainv;
    if (!linalg_adv::detail::complexInverseGj(A, Ainv)) {
        failCode(r, "linalg_singular_matrix");
        return r;
    }
    const CMat A2 = linalg_adv::multiplyC(A, A);
    CMat Ac = A;
    for (int i = 0; i < n; ++i) Ac[i][i] += C(c, 0.0);
    const CMat At = linalg_adv::transposeC(A);

    CVec vals2, valsInv, valsShift, valsT;
    if (!eigenvaluesOf(A2, vals2, code) ||
        !eigenvaluesOf(Ainv, valsInv, code) ||
        !eigenvaluesOf(Ac, valsShift, code) ||
        !eigenvaluesOf(At, valsT, code)) {
        failCode(r, code.empty() ? "linalg_eigenvalues_unavailable" : code);
        return r;
    }
    CVec expected2, expectedInv, expectedShift, expectedT;
    expected2.reserve(n);
    expectedInv.reserve(n);
    expectedShift.reserve(n);
    expectedT.reserve(n);
    for (const C& z : valsA) {
        expected2.push_back(z * z);
        expectedInv.push_back(C(1.0, 0.0) / z);
        expectedShift.push_back(z + C(c, 0.0));
        expectedT.push_back(z);
    }
    const double err2 = matchSpectrum(vals2, expected2);
    const double errInv = matchSpectrum(valsInv, expectedInv);
    const double errShift = matchSpectrum(valsShift, expectedShift);
    const double errT = matchSpectrum(valsT, expectedT);
    const double maxErr = std::max({err2, errInv, errShift, errT});
    const bool spectrumOk = std::isfinite(maxErr) && maxErr <= 1e-5;

    C detA(0.0, 0.0), detA2(0.0, 0.0), detInv(0.0, 0.0),
        detShift(0.0, 0.0), detT(0.0, 0.0);
    if (!linalg_adv::detail::complexDet(A, detA, &code) ||
        !linalg_adv::detail::complexDet(A2, detA2, &code) ||
        !linalg_adv::detail::complexDet(Ainv, detInv, &code) ||
        !linalg_adv::detail::complexDet(Ac, detShift, &code) ||
        !linalg_adv::detail::complexDet(At, detT, &code)) {
        failCode(r, code.empty() ? "linalg_unavailable" : code);
        return r;
    }
    C trA(0.0, 0.0), trA2(0.0, 0.0), trInv(0.0, 0.0), trShift(0.0, 0.0);
    for (int i = 0; i < n; ++i) {
        trA += A[i][i];
        trA2 += A2[i][i];
        trInv += Ainv[i][i];
        trShift += Ac[i][i];
    }
    C sumExpected2(0.0, 0.0), prodShift(1.0, 0.0), sumExpectedInv(0.0, 0.0);
    for (const C& z : valsA) {
        sumExpected2 += z * z;
        prodShift *= (z + C(c, 0.0));
        sumExpectedInv += C(1.0, 0.0) / z;
    }
    auto relC = [](const C& x, const C& y) {
        return std::abs(x - y) / std::max({1.0, std::abs(x), std::abs(y)});
    };
    const double invariantErr = std::max(
        {relC(trA2, sumExpected2), relC(detA2, detA * detA),
         relC(trInv, sumExpectedInv), relC(detInv, C(1.0, 0.0) / detA),
         relC(trShift, trA + C(c * n, 0.0)), relC(detShift, prodShift),
         relC(trShift - C(c * n, 0.0), trA), relC(detT, detA)});
    const bool invariantOk =
        std::isfinite(invariantErr) && invariantErr <= 1e-5;

    addStep(r, "step.title.compare_transformed_spectra",
            Sym("spectrum(A^2) = " + complexVectorText(vals2, 6, 1.0) +
                ",   spectrum(A^{-1}) = " +
                complexVectorText(valsInv, 6, 1.0)));
    addStep(r, "step.title.compare_transformed_spectra",
            Sym("spectrum(A + c I) = " +
                complexVectorText(valsShift, 6, 1.0) +
                ",   spectrum(A^T) = " + complexVectorText(valsT, 6, 1.0)));
    addCheck(r, "check.eigen_transforms_spectrum_matches", spectrumOk, "", "",
             "max matching residual = " + numStr(maxErr, 6));
    addCheck(r, "check.eigen_transforms_trace_determinant_invariants",
             invariantOk, "", "",
             "max trace/determinant residual = " +
                 numStr(invariantErr, 6));
    addComplexMatrixFunction(r, "A^2", A2, scale);
    addComplexMatrixFunction(r, "A^{-1}", Ainv, scale);
    addComplexVectorFunction(r, "eigenvalues", valsA, std::max(scale, 1.0));
    r.solution = Sym("spectrum(A) = " +
                     complexVectorText(valsA, 6, std::max(scale, 1e-300)) +
                     ",   spectrum(A^2) = " +
                     complexVectorText(vals2, 6, std::max(scale, 1e-300)));
    return r;
}

// ================================================================ perturbation bounds
Result linalgPerturbation(const TopicRequest& req) {
    Result r;
    baseId(r, "linalg_perturbation", "x");
    r.closedForm = false;
    CMat A;
    std::string code;
    if (!parseComplexField(req, "matrix", "2, 1; 1, 3", A, code)) {
        failCode(r, code);
        return r;
    }
    if (!squareC(A)) {
        failCode(r, "linalg_not_square");
        return r;
    }
    const int n = (int)A.size();
    CVec b;
    if (!linalg_adv::parseComplexVector(
            req.matrixText("rhs", req.matrixText("b", "5, 7")), b, code)) {
        failCode(r, code);
        return r;
    }
    if ((int)b.size() != n) {
        failCode(r, "linalg_dimension_mismatch");
        return r;
    }
    const double scale = std::max({1e-300, linalg_adv::maxAbs(A),
                                   vectorNorm(b)});
    addStep(r, "step.title.write_the_matrix",
            Sym("A = " + linalg_adv::complexMatrixText(A, 6, scale) +
                ",   b = " + complexVectorText(b, 6, scale)));

    CMat Ainv;
    if (!linalg_adv::detail::complexInverseGj(A, Ainv)) {
        failCode(r, "linalg_singular_matrix");
        return r;
    }
    const CMat bcol(n, std::vector<C>(1, C(0.0, 0.0)));
    CMat bmat = bcol;
    for (int i = 0; i < n; ++i) bmat[i][0] = b[i];
    CMat xmat;
    if (!linalg_adv::detail::gaussJordanSolve(A, bmat, xmat)) {
        failCode(r, "linalg_singular_matrix");
        return r;
    }
    CVec x(n);
    for (int i = 0; i < n; ++i) x[i] = xmat[i][0];

    const std::string dbRaw = req.matrixText("delta_b", req.matrixText("db", ""));
    const std::string daRaw = req.matrixText("delta_a", req.matrixText("da", ""));
    bool rhsPerturbed = !dbRaw.empty();
    bool matPerturbed = !rhsPerturbed && !daRaw.empty();
    CVec deltaB;
    CMat deltaA;
    CVec xtilde;
    if (rhsPerturbed) {
        if (!linalg_adv::parseComplexVector(dbRaw, deltaB, code)) {
            failCode(r, code);
            return r;
        }
        if ((int)deltaB.size() != n) {
            failCode(r, "linalg_dimension_mismatch");
            return r;
        }
        bmat.assign(n, std::vector<C>(1, C(0.0, 0.0)));
        for (int i = 0; i < n; ++i) bmat[i][0] = b[i] + deltaB[i];
        CMat xp;
        if (!linalg_adv::detail::gaussJordanSolve(A, bmat, xp)) {
            failCode(r, "linalg_singular_matrix");
            return r;
        }
        xtilde.resize(n);
        for (int i = 0; i < n; ++i) xtilde[i] = xp[i][0];
    } else if (matPerturbed) {
        if (!linalg_adv::parseComplexMatrix(daRaw, deltaA, code)) {
            failCode(r, code);
            return r;
        }
        if (deltaA.size() != A.size() ||
            (int)deltaA.front().size() != n) {
            failCode(r, "linalg_dimension_mismatch");
            return r;
        }
        const CMat Ap = linalg_adv::detail::addC(A, deltaA);
        CMat xp;
        if (!linalg_adv::detail::gaussJordanSolve(Ap, bmat, xp)) {
            failCode(r, "linalg_singular_matrix");
            return r;
        }
        xtilde.resize(n);
        for (int i = 0; i < n; ++i) xtilde[i] = xp[i][0];
    } else {
        deltaB.assign(n, C(0.0, 0.0));
        deltaB[0] = C(1e-8 * std::max(1.0, vectorNorm(b)), 0.0);
        rhsPerturbed = true;
        bmat.assign(n, std::vector<C>(1, C(0.0, 0.0)));
        for (int i = 0; i < n; ++i) bmat[i][0] = b[i] + deltaB[i];
        CMat xp;
        if (!linalg_adv::detail::gaussJordanSolve(A, bmat, xp)) {
            failCode(r, "linalg_singular_matrix");
            return r;
        }
        xtilde.resize(n);
        for (int i = 0; i < n; ++i) xtilde[i] = xp[i][0];
    }

    // Residual of the perturbed solution against the original system.
    CVec rvec(n);
    for (int i = 0; i < n; ++i) {
        C sum(0.0, 0.0);
        for (int j = 0; j < n; ++j) sum += A[i][j] * xtilde[j];
        rvec[i] = b[i] - sum;
    }
    CVec rOrig(n);
    for (int i = 0; i < n; ++i) {
        C sum(0.0, 0.0);
        for (int j = 0; j < n; ++j) sum += A[i][j] * x[j];
        rOrig[i] = b[i] - sum;
    }
    const double normA = spectralNormC(A);
    const double backward =
        vectorNorm(rOrig) /
        std::max({1e-300, normA * vectorNorm(x) + vectorNorm(b)});
    const double etaPerturbed =
        vectorNorm(rvec) /
        std::max({1e-300, normA * vectorNorm(xtilde) + vectorNorm(b)});
    const double kappa = conditionNumberC(A, Ainv);
    CVec dx(n);
    for (int i = 0; i < n; ++i) dx[i] = xtilde[i] - x[i];
    const double forwardRel =
        vectorNorm(dx) / std::max(1e-300, vectorNorm(x));
    double inputRel = 0.0;
    if (rhsPerturbed) {
        inputRel = vectorNorm(deltaB) / std::max(1e-300, vectorNorm(b));
    } else {
        inputRel = frobC(deltaA) / std::max(1e-300, frobC(A));
    }
    const double bound = kappa * inputRel;
    const bool boundOk =
        std::isfinite(forwardRel) && std::isfinite(bound) &&
        forwardRel <= bound * (1.0 + 1e-6) + 1e-12;
    addStep(r, "step.title.solve_perturbed_system",
            Sym("x = " + complexVectorText(x, 6, scale) +
                ",   x~ = " + complexVectorText(xtilde, 6, scale)));
    addCheck(r, "check.perturbation_backward_error_is_small",
             backward <= 1e-9, "", "",
             "backward error = " + numStr(backward, 6));
    addCheck(r, "check.perturbation_forward_error_bound_holds", boundOk, "",
             "", "||x~ - x||/||x|| = " + numStr(forwardRel, 6) +
                     ",   kappa ||delta||/||input|| = " + numStr(bound, 6));
    addComplexVectorFunction(r, "x", x, scale);
    addComplexVectorFunction(r, "x_tilde", xtilde, scale);
    r.functions.push_back("condition_number = " + numStr(kappa, 8));
    r.functions.push_back("backward_error = " + numStr(backward, 6));
    r.functions.push_back("perturbed_backward_error = " +
                          numStr(etaPerturbed, 6));
    r.solution = Sym("x = " + complexVectorText(x, 6, scale) +
                     ",   condition number = " + numStr(kappa, 8));
    return r;
}

// ================================================================ structured matrices
Result linalgStructured(const TopicRequest& req) {
    Result r;
    const std::string kind = lowerText(req.text("kind", "vandermonde"));
    if (kind == "vandermonde") {
        baseId(r, "linalg_structured", "det");
        std::vector<Ex> nodes;
        std::string code;
        if (!parseVectorText(req.text("nodes", "1, 2, 3"), nodes, code, 10)) {
            failCode(r, code);
            return r;
        }
        const int n = (int)nodes.size();
        if (n < 2 || n > 8) {
            failCode(r, "linalg_too_large");
            return r;
        }
        SMat V(n, std::vector<Ex>(n, Num(0)));
        for (int i = 0; i < n; ++i)
            for (int j = 0; j < n; ++j) {
                Ex p = Num(1);
                for (int k = 0; k < j; ++k) p = Mul(p, nodes[i]);
                V[i][j] = tidy(p);
            }
        addStep(r, "step.title.build_structured_matrix",
                Sym("V = " + matText(V)));
        const Determinant det = determinantByElimination(V);
        Ex product = Num(1);
        for (int i = 0; i < n; ++i)
            for (int j = i + 1; j < n; ++j)
                product = Mul(product, Add(nodes[j],
                                           Mul(Num(-1), nodes[i])));
        product = tidy(product);
        const bool identityOk =
            zeroEx(tidy(Add(det.value, Mul(Num(-1), product))));
        addCheck(r, "check.vandermonde_determinant_identity", identityOk, "",
                 "", "det(V) = " + plain(det.value) +
                         ",   product = " + plain(product));
        r.functions.push_back("det(V) = " + plain(det.value));
        r.functions.push_back("pairwise_product = " + plain(product));
        r.solution = Sym("det(V) = " + plain(det.value) +
                         ",   product_{i<j}(x_j - x_i) = " +
                         plain(product));
        return r;
    }
    if (kind == "circulant") {
        baseId(r, "linalg_structured", "C");
        r.closedForm = false;
        std::string raw = req.text("first_row", req.text("row", "1, 2, 3"));
        std::vector<Ex> coeffs;
        std::string code;
        if (!parseVectorText(raw, coeffs, code, 16)) {
            failCode(r, code);
            return r;
        }
        const int n = (int)coeffs.size();
        if (n < 2 || n > 32) {
            failCode(r, "linalg_too_large");
            return r;
        }
        CVec c(n);
        for (int i = 0; i < n; ++i) {
            if (hasSymbols(coeffs[i])) {
                failCode(r, "linalg_numeric_required");
                return r;
            }
            bool ok = false;
            const double v = evalReal(coeffs[i], {}, &ok);
            if (!ok || !std::isfinite(v)) {
                failCode(r, "linalg_numeric_required");
                return r;
            }
            c[i] = C(v, 0.0);
        }
        CMat Cmat(n, std::vector<C>(n, C(0.0, 0.0)));
        for (int row = 0; row < n; ++row)
            for (int col = 0; col < n; ++col)
                Cmat[row][col] = c[(col - row + n) % n];
        const double scale = std::max(1e-300, linalg_adv::maxAbs(Cmat));
        addStep(r, "step.title.build_structured_matrix",
                Sym("C = " + linalg_adv::complexMatrixText(Cmat, 6, scale)));
        const CMat normal = linalg_adv::multiplyC(
            Cmat, linalg_adv::adjoint(Cmat));
        const CMat normalH = linalg_adv::multiplyC(
            linalg_adv::adjoint(Cmat), Cmat);
        const double normalRes =
            frobC(linalg_adv::subtractC(normal, normalH)) /
            std::max({1e-300, frobC(normal), frobC(normalH)});

        std::vector<std::complex<double>> dft = c;
        fftRec(dft, false);
        double eigRes = 0.0;
        double eigScale = 0.0;
        for (int m = 0; m < n; ++m) {
            CVec v(n);
            const double angle = -2.0 * kPi * m / n;
            for (int j = 0; j < n; ++j)
                v[j] = C(std::cos(angle * j), std::sin(angle * j));
            const CVec Cv = linalg_adv::multiplyC(Cmat, v);
            for (int j = 0; j < n; ++j) {
                eigRes += std::norm(Cv[j] - dft[m] * v[j]);
                eigScale += std::norm(v[j]);
            }
        }
        eigRes = std::sqrt(eigRes) /
                 std::max(1e-300, std::sqrt(std::max(1.0e-300, eigScale)) *
                                       std::max(1.0, scale));
        const C sumC = [&]() {
            C s(0.0, 0.0);
            for (const C& z : c) s += z;
            return s;
        }();
        bool sumFound = false;
        const double sumScale = std::max({1.0, std::abs(sumC),
                                          linalg_adv::maxAbs(Cmat)});
        for (const auto& z : dft) {
            if (std::abs(z - sumC) <= 1e-8 * sumScale) {
                sumFound = true;
                break;
            }
        }
        CVec eigenVals;
        eigenVals.reserve(dft.size());
        for (const auto& z : dft) eigenVals.push_back(z);
        addStep(r, "step.title.compute_dft_spectrum",
                Sym("lambda = " +
                    complexVectorText(eigenVals, 6, std::max(scale, 1.0))));
        addCheck(r, "check.circulant_is_normal", normalRes <= 1e-9, "", "",
                 "||C C^H - C^H C|| / scale = " + numStr(normalRes, 6));
        addCheck(r, "check.circulant_dft_eigenpairs",
                 eigRes <= 1e-7 && sumFound, "", "",
                 "max ||C v - lambda v|| / scale = " + numStr(eigRes, 6));
        addComplexMatrixFunction(r, "C", Cmat, scale);
        addComplexVectorFunction(r, "eigenvalues", eigenVals,
                                 std::max(scale, 1.0));
        for (int i = 0; i < n; ++i)
            r.functions.push_back("lambda_" + std::to_string(i) + " = " +
                                  linalg_adv::complexNumberText(
                                      eigenVals[i], 8,
                                      std::max(scale, 1.0)));
        r.solution = Sym("eigenvalues = " +
                         complexVectorText(eigenVals, 6,
                                           std::max(scale, 1.0)));
        return r;
    }
    Result rfail;
    baseId(rfail, "linalg_structured", "det");
    failCode(rfail, "linalg_bad_method");
    return rfail;
}

// ================================================================ Markov chains
Result linalgMarkov(const TopicRequest& req) {
    Result r;
    baseId(r, "linalg_markov", "pi");
    r.closedForm = false;
    CMat P;
    std::string code;
    if (!parseComplexField(req, "matrix", "0.5, 0.5; 0.25, 0.75", P, code)) {
        failCode(r, code);
        return r;
    }
    if (!squareC(P)) {
        failCode(r, "linalg_not_square");
        return r;
    }
    const int n = (int)P.size();
    const double scale = std::max(1e-300, linalg_adv::maxAbs(P));
    addStep(r, "step.title.write_the_matrix",
            Sym("P = " + linalg_adv::complexMatrixText(P, 6, scale)));

    bool nonneg = true;
    double rowMaxErr = 0.0;
    for (int i = 0; i < n; ++i) {
        C sum(0.0, 0.0);
        for (int j = 0; j < n; ++j) {
            if (P[i][j].real() < -1e-12 ||
                std::fabs(P[i][j].imag()) > 1e-12)
                nonneg = false;
            sum += P[i][j];
        }
        rowMaxErr = std::max(rowMaxErr, std::abs(sum - C(1.0, 0.0)));
    }
    const bool entryOk = nonneg && rowMaxErr <= 1e-10;
    addStep(r, "step.title.check_markov_conditions",
            Sym("row sums = 1,   entries >= 0,   max deviation = " +
                numStr(rowMaxErr, 6)));

    // Stationary distribution: pi^T P = pi^T, sum pi_i = 1.
    CMat M = linalg_adv::transposeC(P);
    for (int i = 0; i < n; ++i) M[i][i] -= C(1.0, 0.0);
    for (int j = 0; j < n; ++j) M[n - 1][j] = C(1.0, 0.0);
    CMat rhs(n, std::vector<C>(1, C(0.0, 0.0)));
    rhs[n - 1][0] = C(1.0, 0.0);
    CMat pimat;
    CVec pi(n, C(0.0, 0.0));
    bool stationary = linalg_adv::detail::gaussJordanSolve(M, rhs, pimat);
    if (stationary) {
        for (int i = 0; i < n; ++i) pi[i] = pimat[i][0];
    } else {
        const CMat nullVec = linalg_adv::detail::nullspaceC(
            linalg_adv::subtractC(linalg_adv::transposeC(P),
                                  linalg_adv::detail::identityC(n)),
            1e-9);
        if (nullVec.size() == (size_t)n && !nullVec.front().empty()) {
            C sum(0.0, 0.0);
            for (int i = 0; i < n; ++i) sum += nullVec[i][0];
            if (std::abs(sum) > 1e-14) {
                for (int i = 0; i < n; ++i) pi[i] = nullVec[i][0] / sum;
                stationary = true;
            }
        }
    }
    if (!stationary) {
        failCode(r, "linalg_singular_matrix");
        return r;
    }
    C piSum(0.0, 0.0);
    bool piNonneg = true;
    for (const C& z : pi) {
        piSum += z;
        if (z.real() < -1e-10 || std::fabs(z.imag()) > 1e-10)
            piNonneg = false;
    }
    C piRes(0.0, 0.0);
    for (int j = 0; j < n; ++j) {
        C sum(0.0, 0.0);
        for (int i = 0; i < n; ++i) sum += pi[i] * P[i][j];
        piRes += (sum - pi[j]);
    }
    const double piResNorm =
        std::abs(piRes) / std::max(1.0, linalg_adv::maxAbs(P));
    const bool stationaryOk = piNonneg && std::abs(piSum - C(1.0, 0.0)) <= 1e-9 &&
                              std::abs(piResNorm) <= 1e-8;

    CVec values;
    if (!eigenvaluesOf(P, values, code)) {
        failCode(r, code.empty() ? "linalg_eigenvalues_unavailable" : code);
        return r;
    }
    double rho = 0.0, nearOne = std::numeric_limits<double>::infinity();
    for (const C& z : values) {
        rho = std::max(rho, std::abs(z));
        nearOne = std::min(nearOne, std::abs(z - C(1.0, 0.0)));
    }
    const bool spectralOk = rho <= 1.0 + 1e-7 && nearOne <= 1e-7;

    addStep(r, "step.title.find_stationary_distribution",
            Sym("pi = " + complexVectorText(pi, 6, 1.0)));
    addCheck(r, "check.markov_entries_and_row_sums", entryOk, "", "",
             "max |row sum - 1| = " + numStr(rowMaxErr, 6));
    addCheck(r, "check.markov_stationary_vector", stationaryOk, "", "",
             "||pi^T P - pi^T|| = " + numStr(piResNorm, 6));
    addCheck(r, "check.markov_spectral_radius_is_one", spectralOk, "", "",
             "spectral radius = " + numStr(rho, 8) +
                 ",   distance to 1 = " + numStr(nearOne, 6));
    addComplexVectorFunction(r, "pi", pi, 1.0);
    addComplexVectorFunction(r, "eigenvalues", values, std::max(scale, 1.0));
    r.functions.push_back("spectral_radius = " + numStr(rho, 8));
    r.solution = Sym("pi = " + complexVectorText(pi, 6, 1.0) +
                     ",   spectral radius = " + numStr(rho, 8));
    return r;
}

// ================================================================ orthogonal matrices
Result linalgOrthogonal(const TopicRequest& req) {
    Result r;
    baseId(r, "linalg_orthogonal", "Q");
    r.closedForm = false;
    CMat Q;
    std::string code;
    if (!parseComplexField(req, "matrix", "0, -1; 1, 0", Q, code)) {
        failCode(r, code);
        return r;
    }
    if (!squareC(Q)) {
        failCode(r, "linalg_not_square");
        return r;
    }
    const int n = (int)Q.size();
    const double scale = std::max(1e-300, linalg_adv::maxAbs(Q));
    addStep(r, "step.title.write_the_matrix",
            Sym("Q = " + linalg_adv::complexMatrixText(Q, 6, scale)));

    const CMat I = linalg_adv::detail::identityC(n);
    const CMat QtQ = linalg_adv::multiplyC(linalg_adv::transposeC(Q), Q);
    const CMat QhQ = linalg_adv::multiplyC(linalg_adv::adjoint(Q), Q);
    const double orthRes = std::max(
        frobC(linalg_adv::subtractC(QtQ, I)),
        frobC(linalg_adv::subtractC(QhQ, I)));
    const bool orthOk = orthRes <= 1e-8;

    C det(0.0, 0.0);
    if (!linalg_adv::detail::complexDet(Q, det, &code)) {
        failCode(r, code.empty() ? "linalg_unavailable" : code);
        return r;
    }
    const double detErr = std::fabs(std::abs(det) - 1.0);
    const bool detOk = detErr <= 1e-8;

    CVec v(n), Qv(n);
    for (int i = 0; i < n; ++i) v[i] = C(1.0 + 0.5 * i, 0.0);
    Qv = linalg_adv::multiplyC(Q, v);
    const double normV = vectorNorm(v), normQv = vectorNorm(Qv);
    const double normErr = std::fabs(normQv - normV) / std::max(1e-300, normV);
    const bool normOk = normErr <= 1e-8;

    addStep(r, "step.title.check_orthogonality",
            Sym("Q^T Q = I,   |det Q| = 1"));
    addCheck(r, "check.orthogonal_matrix_condition", orthOk, "", "",
             "||Q^T Q - I||_F = " + numStr(orthRes, 6));
    addCheck(r, "check.orthogonal_determinant_unit_modulus", detOk, "", "",
             "||det Q| - 1| = " + numStr(detErr, 6));
    addCheck(r, "check.orthogonal_norm_preservation", normOk, "", "",
             "|||Q v|| - ||v||| / ||v|| = " + numStr(normErr, 6));

    double theta = 0.0;
    if (n == 2) {
        theta = std::atan2(Q[1][0].real(), Q[0][0].real());
        const double cosTheta = std::cos(theta), sinTheta = std::sin(theta);
        const double angleErr = std::max(
            std::abs(Q[0][0].real() - cosTheta),
            std::abs(Q[1][0].real() - sinTheta));
        addStep(r, "step.title.extract_rotation_angle",
                Sym("theta = atan2(Q_21, Q_11) = " + numStr(theta, 8)));
        addCheck(r, "check.rotation_angle_matches_entries",
                 angleErr <= 1e-8, "", "",
                 "|Q_11 - cos(theta)|, |Q_21 - sin(theta)| <= 1e-8");
        r.functions.push_back("rotation_angle = " + numStr(theta, 8));
    }

    addComplexMatrixFunction(r, "Q", Q, scale);
    r.functions.push_back("||Q^T Q - I||_F = " + numStr(orthRes, 6));
    r.functions.push_back("det(Q) = " +
                          linalg_adv::complexNumberText(det, 8, scale));
    if (n == 2)
        r.solution = Sym("theta = " + numStr(theta, 8) +
                         ",   det(Q) = " +
                         linalg_adv::complexNumberText(det, 8, scale));
    else
        r.solution = Sym("det(Q) = " +
                         linalg_adv::complexNumberText(det, 8, scale));
    return r;
}

} // namespace linalg_detail

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility pop
#endif

} // namespace ode
