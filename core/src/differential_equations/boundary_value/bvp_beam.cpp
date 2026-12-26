// infinit — advanced boundary value problems: Euler–Bernoulli beam workbench.
// SPDX-License-Identifier: Apache-2.0
#include "differential_equations/boundary_value/bvp.hpp"

#include "differential_equations/boundary_value/internal.hpp"
#include "foundation/expression/expr.hpp"
#include "foundation/numeric/numeric.hpp"
#include "foundation/presentation/topic_common.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <limits>
#include <sstream>
#include <string>
#include <vector>

namespace ode {

using namespace bvp_detail;

namespace {

double eval1(const Ex& e, double x, bool* okOut = nullptr) {
    bool ok = false;
    const double v = evalReal(e, {{"x", x}}, &ok);
    if (okOut) *okOut = ok && std::isfinite(v);
    return ok && std::isfinite(v) ? v : std::numeric_limits<double>::quiet_NaN();
}

bool parseCoefficient(const std::string& text, const std::string& name, Ex& out,
                      Result& r) {
    try {
        out = parseExpr(text);
        return true;
    } catch (const std::exception& e) {
        r.errorDetail = name + ": " + e.what();
        failCode(r, "bad_expression");
        return false;
    }
}

// ---------------------------------------------------------------- Euler–Bernoulli beam
enum class BeamBc { Clamped, SimplySupported, Free };

bool parseBeamBc(std::string s, BeamBc& out) {
    std::string norm;
    for (char c : s) {
        if (std::isalnum((unsigned char)c)) norm += (char)std::tolower((unsigned char)c);
    }
    if (norm == "clamped" || norm == "fixed" || norm == "builtin") {
        out = BeamBc::Clamped;
        return true;
    }
    if (norm == "simplysupported" || norm == "simple" || norm == "pinned" ||
        norm == "supported") {
        out = BeamBc::SimplySupported;
        return true;
    }
    if (norm == "free") {
        out = BeamBc::Free;
        return true;
    }
    return false;
}

bool splitBeamPair(const std::string& text, BeamBc& left, BeamBc& right) {
    std::string norm;
    for (char c : text) {
        if (std::isalnum((unsigned char)c)) norm += (char)std::tolower((unsigned char)c);
    }
    if (norm == "clampedclamped" || norm == "fixedfixed") {
        left = right = BeamBc::Clamped;
        return true;
    }
    if (norm == "simplysupportedsimplysupported" || norm == "simplesimple" ||
        norm == "pinnedpinned" || norm == "supportedsupported") {
        left = right = BeamBc::SimplySupported;
        return true;
    }
    if (norm == "clampedfree" || norm == "fixedfree" || norm == "cantilever") {
        left = BeamBc::Clamped;
        right = BeamBc::Free;
        return true;
    }
    if (norm == "freefree") {
        left = right = BeamBc::Free;
        return true;
    }
    if (norm == "clampedsimplysupported" || norm == "fixedpinned" ||
        norm == "clampedsupported") {
        left = BeamBc::Clamped;
        right = BeamBc::SimplySupported;
        return true;
    }
    if (norm == "simplysupportedclamped" || norm == "pinnedfixed" ||
        norm == "supportedclamped") {
        left = BeamBc::SimplySupported;
        right = BeamBc::Clamped;
        return true;
    }
    if (norm == "simplysupportedfree" || norm == "pinnedfree" ||
        norm == "supportedfree") {
        left = BeamBc::SimplySupported;
        right = BeamBc::Free;
        return true;
    }
    if (norm == "freesimplysupported" || norm == "freepinned" ||
        norm == "freesupported") {
        left = BeamBc::Free;
        right = BeamBc::SimplySupported;
        return true;
    }
    BeamBc both;
    if (parseBeamBc(text, both)) {
        left = right = both;
        return true;
    }
    return false;
}

std::string beamBcName(BeamBc bc) {
    if (bc == BeamBc::Clamped) return "clamped";
    if (bc == BeamBc::SimplySupported) return "simply supported";
    return "free";
}

struct BeamBandMatrix {
    static constexpr int kl = 4;
    static constexpr int ku = 3;
    int n = 0;
    int width = 2 * kl + ku + 1;
    std::vector<double> data;
    explicit BeamBandMatrix(int n_) : n(n_), data((size_t)n_ * width, 0.0) {}
    double get(int i, int j) const {
        if (i < 0 || i >= n || j < 0 || j >= n) return 0.0;
        const int local = j - i + kl;
        if (local < 0 || local >= width) return 0.0;
        return data[(size_t)i * width + local];
    }
    void set(int i, int j, double v) {
        if (i < 0 || i >= n || j < 0 || j >= n) return;
        const int local = j - i + kl;
        if (local < 0 || local >= width) return;
        data[(size_t)i * width + local] = v;
    }
};

bool solveBeamBanded(BeamBandMatrix A, std::vector<double> b,
                     std::vector<double>& x) {
    const int n = A.n;
    if ((int)b.size() != n) return false;
    const int top = BeamBandMatrix::kl + BeamBandMatrix::ku;
    for (int col = 0; col < n; ++col) {
        const int lastRow = std::min(n - 1, col + BeamBandMatrix::kl);
        int piv = col;
        double best = std::fabs(A.get(col, col));
        for (int r = col + 1; r <= lastRow; ++r) {
            const double v = std::fabs(A.get(r, col));
            if (v > best) {
                best = v;
                piv = r;
            }
        }
        if (!(best > 1e-300) || !std::isfinite(best)) return false;
        const int lastCol = std::min(n - 1, col + top);
        if (piv != col) {
            for (int j = col; j <= lastCol; ++j) {
                const double a = A.get(col, j);
                const double c = A.get(piv, j);
                A.set(col, j, c);
                A.set(piv, j, a);
            }
            std::swap(b[col], b[piv]);
        }
        const double diag = A.get(col, col);
        for (int r = col + 1; r <= lastRow; ++r) {
            const double entry = A.get(r, col);
            if (entry == 0.0) continue;
            const double factor = entry / diag;
            A.set(r, col, 0.0);
            for (int j = col + 1; j <= lastCol; ++j)
                A.set(r, j, A.get(r, j) - factor * A.get(col, j));
            b[r] -= factor * b[col];
        }
    }
    x.assign(n, 0.0);
    for (int i = n - 1; i >= 0; --i) {
        double s = b[i];
        const int lastCol = std::min(n - 1, i + top);
        for (int j = i + 1; j <= lastCol; ++j) s -= A.get(i, j) * x[j];
        const double diag = A.get(i, i);
        if (std::fabs(diag) < 1e-300 || !std::isfinite(diag)) return false;
        x[i] = s / diag;
        if (!std::isfinite(x[i])) return false;
    }
    return true;
}

void addBeamLeftBc(BeamBc bc, double h, BeamBandMatrix& A,
                   std::vector<double>& rhs, int N) {
    (void)N;
    if (bc == BeamBc::Clamped) {
        A.set(0, 0, 1.0);
        rhs[0] = 0.0;
        // (-3y0 + 4y1 - y2)/(2h) = 0.
        A.set(1, 0, -3.0 / (2.0 * h));
        A.set(1, 1, 4.0 / (2.0 * h));
        A.set(1, 2, -1.0 / (2.0 * h));
        rhs[1] = 0.0;
    } else if (bc == BeamBc::SimplySupported) {
        A.set(0, 0, 1.0);
        rhs[0] = 0.0;
        // 4-point y''(a) = 0: 2y0 - 5y1 + 4y2 - y3 = 0.
        A.set(1, 0, 2.0);
        A.set(1, 1, -5.0);
        A.set(1, 2, 4.0);
        A.set(1, 3, -1.0);
        rhs[1] = 0.0;
    } else {
        // Free: y''(a)=0 and y'''(a)=0.
        A.set(0, 0, 2.0);
        A.set(0, 1, -5.0);
        A.set(0, 2, 4.0);
        A.set(0, 3, -1.0);
        rhs[0] = 0.0;
        A.set(1, 0, -5.0);
        A.set(1, 1, 18.0);
        A.set(1, 2, -24.0);
        A.set(1, 3, 14.0);
        A.set(1, 4, -3.0);
        rhs[1] = 0.0;
    }
}

void addBeamRightBc(BeamBc bc, double h, BeamBandMatrix& A,
                    std::vector<double>& rhs, int N) {
    if (bc == BeamBc::Clamped) {
        A.set(N, N, 1.0);
        rhs[N] = 0.0;
        // (3yN - 4y_{N-1} + y_{N-2})/(2h) = 0.
        A.set(N - 1, N, 3.0 / (2.0 * h));
        A.set(N - 1, N - 1, -4.0 / (2.0 * h));
        A.set(N - 1, N - 2, 1.0 / (2.0 * h));
        rhs[N - 1] = 0.0;
    } else if (bc == BeamBc::SimplySupported) {
        A.set(N, N, 1.0);
        rhs[N] = 0.0;
        A.set(N - 1, N, 2.0);
        A.set(N - 1, N - 1, -5.0);
        A.set(N - 1, N - 2, 4.0);
        A.set(N - 1, N - 3, -1.0);
        rhs[N - 1] = 0.0;
    } else {
        // Free: y''(b)=0 and y'''(b)=0.
        A.set(N - 1, N, 2.0);
        A.set(N - 1, N - 1, -5.0);
        A.set(N - 1, N - 2, 4.0);
        A.set(N - 1, N - 3, -1.0);
        rhs[N - 1] = 0.0;
        A.set(N, N, -5.0);
        A.set(N, N - 1, 18.0);
        A.set(N, N - 2, -24.0);
        A.set(N, N - 3, 14.0);
        A.set(N, N - 4, -3.0);
        rhs[N] = 0.0;
    }
}

struct BeamSolution {
    bool ok = false;
    std::vector<double> x, y;
    double residual = 0.0;
    double bcResidual = 0.0;
};

BeamSolution solveBeam(const Ex& EI, const Ex& load, double a, double b, int N,
                       BeamBc left, BeamBc right) {
    BeamSolution out;
    if (N < 8 || !(b > a)) return out;
    const int n = N + 1;
    const double h = (b - a) / N;
    std::vector<double> ei(n, 0.0), qv(n, 0.0);
    for (int i = 0; i < n; ++i) {
        const double x = a + i * h;
        bool okE = false, okQ = false;
        ei[i] = eval1(EI, x, &okE);
        qv[i] = eval1(load, x, &okQ);
        if (!okE || !okQ || !(ei[i] > 0.0) || !std::isfinite(ei[i])) return out;
    }
    BeamBandMatrix A(n);
    std::vector<double> rhs(n, 0.0);
    const double invH4 = 1.0 / (h * h * h * h);
    for (int i = 2; i <= N - 2; ++i) {
        const double em = ei[i - 1], e0 = ei[i], ep = ei[i + 1];
        A.set(i, i - 2, em * invH4);
        A.set(i, i - 1, -2.0 * (e0 + em) * invH4);
        A.set(i, i, (ep + 4.0 * e0 + em) * invH4);
        A.set(i, i + 1, -2.0 * (ep + e0) * invH4);
        A.set(i, i + 2, ep * invH4);
        rhs[i] = qv[i];
    }
    addBeamLeftBc(left, h, A, rhs, N);
    addBeamRightBc(right, h, A, rhs, N);
    std::vector<double> y;
    if (!solveBeamBanded(A, rhs, y) || (int)y.size() != n) return out;
    bool finite = true;
    for (double v : y)
        if (!std::isfinite(v)) finite = false;
    if (!finite) return out;
    out.x.resize(n);
    out.y = y;
    for (int i = 0; i < n; ++i) out.x[i] = a + i * h;
    double residual = 0.0;
    for (int i = 2; i <= N - 2; ++i) {
        const double lhs =
            ei[i - 1] * (y[i] - 2.0 * y[i - 1] + y[i - 2]) / (h * h * h * h) -
            2.0 * ei[i] * (y[i + 1] - 2.0 * y[i] + y[i - 1]) / (h * h * h * h) +
            ei[i + 1] * (y[i + 2] - 2.0 * y[i + 1] + y[i]) / (h * h * h * h);
        residual = std::max(residual, std::fabs(lhs - qv[i]));
    }
    double bcRes = 0.0;
    if (left == BeamBc::Clamped) {
        bcRes = std::max(bcRes, std::fabs(y[0]));
        bcRes = std::max(bcRes, std::fabs((-3*y[0] + 4*y[1] - y[2]) / (2*h)));
    } else if (left == BeamBc::SimplySupported) {
        bcRes = std::max(bcRes, std::fabs(y[0]));
        bcRes = std::max(bcRes, std::fabs((2*y[0] - 5*y[1] + 4*y[2] - y[3]) / (h*h)));
    } else {
        bcRes = std::max(bcRes, std::fabs((2*y[0] - 5*y[1] + 4*y[2] - y[3]) / (h*h)));
        bcRes = std::max(bcRes, std::fabs((-5*y[0] + 18*y[1] - 24*y[2] + 14*y[3] - 3*y[4]) / (2*h*h*h)));
    }
    if (right == BeamBc::Clamped) {
        bcRes = std::max(bcRes, std::fabs(y[N]));
        bcRes = std::max(bcRes, std::fabs((3*y[N] - 4*y[N-1] + y[N-2]) / (2*h)));
    } else if (right == BeamBc::SimplySupported) {
        bcRes = std::max(bcRes, std::fabs(y[N]));
        bcRes = std::max(bcRes, std::fabs((2*y[N] - 5*y[N-1] + 4*y[N-2] - y[N-3]) / (h*h)));
    } else {
        bcRes = std::max(bcRes, std::fabs((2*y[N] - 5*y[N-1] + 4*y[N-2] - y[N-3]) / (h*h)));
        bcRes = std::max(bcRes, std::fabs((-5*y[N] + 18*y[N-1] - 24*y[N-2] + 14*y[N-3] - 3*y[N-4]) / (2*h*h*h)));
    }
    out.ok = true;
    out.residual = residual;
    out.bcResidual = bcRes;
    return out;
}

Result eulerBernoulliBeam(const TopicRequest& req) {
    Result r;
    baseId(r, "euler_bernoulli_beam", "x");
    const double a = req.number("a", 0.0);
    const double b = req.number("b", 1.0);
    const int N = clampedInt(req.number("N", 30.0), 8, 120);
    if (!std::isfinite(a) || !std::isfinite(b) || b <= a) {
        failCode(r, "bad_interval");
        return r;
    }
    BeamBc left = BeamBc::Clamped, right = BeamBc::Clamped;
    std::string bcText = req.text("bc", "");
    if (!bcText.empty()) {
        if (!splitBeamPair(bcText, left, right)) {
            failCode(r, "bad_boundary_conditions");
            r.errorDetail = "unknown beam boundary condition pair";
            return r;
        }
    }
    std::string leftText = req.text("left", "");
    if (leftText.empty()) leftText = req.text("bc_left", "");
    if (!leftText.empty()) {
        if (!parseBeamBc(leftText, left)) {
            failCode(r, "bad_boundary_conditions");
            r.errorDetail = "unknown left beam boundary condition";
            return r;
        }
    }
    std::string rightText = req.text("right", "");
    if (rightText.empty()) rightText = req.text("bc_right", "");
    if (!rightText.empty()) {
        if (!parseBeamBc(rightText, right)) {
            failCode(r, "bad_boundary_conditions");
            r.errorDetail = "unknown right beam boundary condition";
            return r;
        }
    }
    Ex EI, load;
    std::string eiText = req.text("EI", "");
    if (eiText.empty()) eiText = req.text("ei", "1");
    if (!parseCoefficient(eiText, "EI", EI, r) ||
        !parseCoefficient(req.text("q", "1"), "q", load, r))
        return r;

    // Variable EI is checked before the linear solve so every failure code is
    // specific; solveBeam repeats the pointwise query for the matrix build.
    const int n = N + 1;
    const double h = (b - a) / N;
    for (int i = 0; i < n; ++i) {
        bool okE = false;
        const double e = eval1(EI, a + i * h, &okE);
        if (!okE || !(e > 0.0)) {
            failCode(r, "coefficient_not_admissible");
            r.errorDetail = "EI(x) must be finite and positive on the interval";
            return r;
        }
        bool okQ = false;
        eval1(load, a + i * h, &okQ);
        if (!okQ) {
            failCode(r, "evaluation_failed");
            r.errorDetail = "the load q(x) could not be evaluated";
            return r;
        }
    }
    BeamSolution coarse = solveBeam(EI, load, a, b, N, left, right);
    BeamSolution medium = solveBeam(EI, load, a, b, 2 * N, left, right);
    BeamSolution fine = solveBeam(EI, load, a, b, 4 * N, left, right);
    if (!coarse.ok || !medium.ok || !fine.ok) {
        failCode(r, "singular_matrix");
        r.errorDetail = "the beam boundary conditions do not define a unique solution";
        return r;
    }
    auto errorAtCommon = [](const BeamSolution& c, const BeamSolution& f) {
        double worst = 0.0;
        for (size_t i = 0; i < c.y.size(); ++i) {
            const size_t j = i * 2;
            if (j >= f.y.size()) break;
            worst = std::max(worst, std::fabs(c.y[i] - f.y[j]));
        }
        return worst;
    };
    const double e1 = errorAtCommon(coarse, medium);
    const double e2 = errorAtCommon(medium, fine);
    const bool gridConverged = e1 < 1e-10;
    const double order =
        (e1 > 1e-13 && e2 > 1e-13) ? std::log2(e1 / e2) : 0.0;
    const std::string orderText =
        gridConverged
            ? "the refined grids agree (|y_N - y_2N| = " + numStr(e1, 3) +
                  "), so the order is below round-off"
            : "observed convergence order = " + numStr(order, 3);
    const double residual = medium.residual;
    const double bcRes = medium.bcResidual;
    const bool residualOk = residual < 1e-8 * (1.0 + std::fabs(eval1(load, 0.5 * (a + b))));
    const bool bcOk = bcRes < 1e-6;

    std::ostringstream table;
    table << "i\tx\ty\n";
    const int nMed = (int)medium.y.size();
    const int stride = std::max(1, (nMed - 1) / 20);
    for (int i = 0; i < nMed; i += stride)
        table << i << "\t" << numStr(medium.x[i]) << "\t"
              << numStr(medium.y[i]) << "\n";
    if ((nMed - 1) % stride != 0)
        table << nMed - 1 << "\t" << numStr(medium.x.back()) << "\t"
              << numStr(medium.y.back()) << "\n";

    const std::string bcSummary =
        "left: " + beamBcName(left) + ", right: " + beamBcName(right);
    r.functions.push_back("equation: (EI(x) y'')'' = q(x)");
    r.functions.push_back("EI(x) = " + toPlain(EI) + ",  q(x) = " + toPlain(load));
    r.functions.push_back("boundary conditions: " + bcSummary);
    r.functions.push_back("grid: N = " + std::to_string(N) +
                          " (refined to " + std::to_string(2 * N) + " and " +
                          std::to_string(4 * N) + ")");
    r.functions.push_back(orderText);
    r.functions.push_back("discrete residual = " + numStr(residual, 3));
    r.functions.push_back("boundary-condition residual = " + numStr(bcRes, 3));
    r.value = numEx(medium.y[nMed / 2]);
    r.solution = Sym("y(x) on the beam grid (numerical)");
    r.closedForm = false;
    r.numericOnly = true;
    r.numericNote = "The Euler–Bernoulli beam is discretised with a second-order "
                    "pentadiagonal finite-difference stencil and homogeneous "
                    "clamped, simply supported or free end conditions.";

    addStep(r, "step.title.write_the_beam_equation",
            Sym("(EI(x) y'')'' = q(x),  " + bcSummary));
    addStep(r, "step.title.discretize_the_interval",
            Sym("x_i = a + i h,  h = (b-a)/N,  N = " + std::to_string(N)));
    addStep(r, "step.title.discretize_the_fourth_derivative",
            Sym("(M_{i+1} - 2 M_i + M_{i-1})/h^2 = q_i,  M_i = EI_i (y_{i+1}-2y_i+y_{i-1})/h^2"));
    addStep(r, "step.title.apply_the_beam_boundary_conditions",
            Sym(bcSummary));
    addStep(r, "step.title.solve_the_pentadiagonal_system",
            Sym("banded linear system on the " + std::to_string(N + 1) +
                " grid values"));
    addStepRaw(r, "step.title.step_through_the_grid", nullptr, table.str());
    addStep(r, "step.title.estimate_the_convergence_order",
            Sym(gridConverged ? orderText
                              : "p ~ log2(|y_N - y_2N| / |y_2N - y_4N|) = " +
                                    numStr(order, 3)));

    addCheck(r, "check.the_boundary_conditions_hold", bcOk, "", "",
             "max boundary residual = " + numStr(bcRes, 3));
    addCheck(r, "check.the_discrete_residual_is_small", residualOk, "", "",
             "residual = " + numStr(residual, 3));
    addCheck(r, "check.the_observed_order_is_close_to_two",
             gridConverged || std::fabs(order - 2.0) < 0.6, "", "",
             gridConverged ? orderText : "order = " + numStr(order, 3));
    return r;
}

}  // namespace

Result eulerBernoulliBeamTopic(const TopicRequest& req) { return eulerBernoulliBeam(req); }

}  // namespace ode
