// Infinit Lab — function graph and trajectory workbenches: declarations shared inside the graph domain.
// SPDX-License-Identifier: Apache-2.0

#pragma once

#include "visualization/plotting/graph.hpp"

#include "foundation/expression/expr.hpp"
#include "foundation/numeric/numeric.hpp"
#include "foundation/expression/poly.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <limits>
#include <set>
#include <utility>
#include <vector>

namespace ode {

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility push(hidden)
#endif

namespace graph_detail {

constexpr double kNaN = std::numeric_limits<double>::quiet_NaN();

Ex withConstants(const Ex& e, const std::map<std::string, double>& constants);

double at(const Ex& f, const std::string& x, double xv, bool* okp = nullptr);

double at2(const Ex& f, const std::string& x, double xv, const std::string& y, double yv,
           bool* okp = nullptr);

bool finiteValue(double v);

// ------------------------------------------------------------- domain helpers
struct Traits {
    bool rational = false;
    bool root = false;
    bool logarithm = false;
    bool trigonometric = false;
};

bool containsTrigFunc(const Ex& e);

void collectTraits(const Ex& e, Traits& t);

std::string classify(const Traits& t);

double refineBoundary(const Ex& f, const std::string& x, double good, double bad);

bool definedAt(const Ex& f, const std::string& x, double xv);

double sideLimit(const Ex& f, const std::string& x, double point, double dir, bool* okp);

bool divergesAt(const Ex& f, const std::string& x, double point, double dir, int* sign);

bool divergesAtInfinity(const Ex& f, const std::string& x, double edge, double dir, int* sign);

double tailLimit(const Ex& f, const std::string& x, double edge, double dir, bool* finiteOut);

bool hasDerivative(const Ex& e);

// A slope extractor either succeeds, does not apply to this equation, or
// applies and fails with an explanation worth showing the user.
enum class SlopeResult { Ok, NotApplicable, Failed };

SlopeResult slopeFromDifferentialForm(const Ex& F, const std::string& x, const std::string& y,
                                      Ex& slope, std::string& error);

SlopeResult slopeFromQuadratic(const Ex& F, const std::string& x, const std::string& y, Ex& slope,
                               std::string& error);

SlopeResult extractSlope(const Ex& F, const std::string& x, const std::string& y, Ex& slope,
                         std::string& error);

double slopeAt(const Ex& f, const std::string& x, const std::string& y, double xv, double yv,
               bool* okp);

// When y' cannot be isolated in closed form, the equation may still be
// quadratic in y'. That is exactly the Clairaut/Lagrange shape, so the field
// picks the branch whose value is closest to the slope already carried by the
// trajectory. Choosing the nearest branch keeps a trajectory on one sheet
// instead of jumping between them.
class SlopeFunction {
public:
    SlopeFunction(Ex closed, Ex quadA, Ex quadB, Ex quadC, std::string x, std::string y)
        : closed_(std::move(closed)), a_(std::move(quadA)), b_(std::move(quadB)),
          c_(std::move(quadC)), x_(std::move(x)), y_(std::move(y)) {}

    bool isQuadratic() const { return a_ != nullptr; }

    double at(double xv, double yv, double hint, bool* okp) const {
        if (!a_) return at2(closed_, x_, xv, y_, yv, okp);
        bool oka = false, okb = false, okc = false;
        const double A = at2(a_, x_, xv, y_, yv, &oka);
        const double B = at2(b_, x_, xv, y_, yv, &okb);
        const double C = at2(c_, x_, xv, y_, yv, &okc);
        if (!oka || !okb || !okc || !std::isfinite(A) || !std::isfinite(B) || !std::isfinite(C)) {
            return std::numeric_limits<double>::quiet_NaN();
        }
        std::vector<double> roots;
        if (std::fabs(A) < 1e-12) {
            if (std::fabs(B) > 1e-12) roots.push_back(-C / B);
        } else {
            const double disc = B * B - 4 * A * C;
            if (disc >= 0) {
                const double s = std::sqrt(disc);
                roots.push_back((-B + s) / (2 * A));
                roots.push_back((-B - s) / (2 * A));
            }
        }
        if (roots.empty()) return std::numeric_limits<double>::quiet_NaN();
        double best = roots.front();
        double bestGap = std::numeric_limits<double>::infinity();
        for (double r : roots) {
            const double gap = std::fabs(r - hint);
            if (gap < bestGap) {
                bestGap = gap;
                best = r;
            }
        }
        if (okp) *okp = true;
        return best;
    }

    const Ex& closed() const { return closed_; }

private:
    Ex closed_;
    Ex a_;
    Ex b_;
    Ex c_;
    std::string x_;
    std::string y_;
};

void integrateTrajectory(const SlopeFunction& f, double x0, double y0, double xEnd,
                         FieldCurve& curve, double yLimit);

int maxDerivativeOrder(const Ex& e, const std::string& dep, const std::string& x);

double sceneValue(const std::map<std::string, std::string>& values,
                  const std::string& key, double fallback, bool* ok);

} // namespace graph_detail

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility pop
#endif

} // namespace ode
