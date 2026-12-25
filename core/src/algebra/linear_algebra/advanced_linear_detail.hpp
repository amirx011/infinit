// infinit — private helpers shared by the advanced linear algebra units.
// SPDX-License-Identifier: Apache-2.0
#pragma once

#include "algebra/linear_algebra/advanced_linear.hpp"

#include <cmath>
#include <limits>

namespace ode {
namespace linalg_adv {
namespace detail {

inline constexpr double kEps = std::numeric_limits<double>::epsilon();
inline constexpr double kTiny = 1e-300;

inline double scaledTol(double scale, int n, double factor = 256.0) {
    return factor * kEps * std::max(scale, kTiny) * std::max(1, n);
}

inline bool finiteC(const C& z) {
    return std::isfinite(z.real()) && std::isfinite(z.imag());
}

inline bool finiteV(const CVec& v) {
    for (const C& z : v)
        if (!finiteC(z)) return false;
    return true;
}

inline CMat identityC(int n) {
    CMat I(n, std::vector<C>(n, C(0.0, 0.0)));
    for (int i = 0; i < n; ++i) I[i][i] = C(1.0, 0.0);
    return I;
}

inline DMat identityD(int n) {
    DMat I(n, std::vector<double>(n, 0.0));
    for (int i = 0; i < n; ++i) I[i][i] = 1.0;
    return I;
}

bool complexInverseGj(const CMat& A, CMat& inv, double* residual = nullptr);
bool complexDet(const CMat& A, C& det, std::string* code = nullptr);
CMat conjugateTranspose(const CMat& A);
CMat scaleC(const CMat& A, C c);
void sortEigenpairs(CVec& values, CMat& vectors, bool descending = false);
bool realTridiagEigen(const DVec& diag, const DVec& off, DVec& values,
                      DMat& vectors);
bool upperTriangularLog(const CMat& T, CMat& L, std::string* code);
bool upperTriangularSqrt(const CMat& T, CMat& S, std::string& code);
bool matrixExp(const CMat& A, CMat& E, std::string* code = nullptr);
bool triangularEigenvectors(const CMat& T, const CMat& Qbase, CVec& values,
                            CMat& vectors);
CMat addC(const CMat& A, const CMat& B);
bool gaussJordanSolve(const CMat& A, const CMat& B, CMat& X,
                      double* residual = nullptr);
CMat nullspaceC(const CMat& A, double tol);
int rankC(const CMat& A, double tol);
double spectralNorm(const CMat& A);

} // namespace detail
} // namespace linalg_adv
} // namespace ode
