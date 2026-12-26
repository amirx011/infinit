// infinit — probability & statistics: numeric distributions and special functions.
// SPDX-License-Identifier: Apache-2.0
#include "probability/engine/internal.hpp"

namespace infinit {
namespace probability {

using ode::Rational;

namespace {

constexpr double kPi = 3.141592653589793238462643383279502884;
constexpr double kSqrt2 = 1.414213562373095048801688724209698079;
constexpr double kSqrt2Pi = 2.506628274631000502415765284811045253;
double gammaSeries(double a, double x);
double gammaContinuedFraction(double a, double x);

} // namespace

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility push(hidden)
#endif

namespace detail {

// Tail probabilities computed directly.  `1 - CDF` loses every digit once the
// tail is below the CDF's resolution (chi-square x=100, df=10 gives 0), while
// the continued fractions below stay accurate to the double limit.
double regularizedIncompleteGammaUpper(double a, double x) {
    if (!(a > 0.0) || x < 0.0)
        return std::numeric_limits<double>::quiet_NaN();
    if (x == 0.0) return 1.0;
    if (x < a + 1.0) return 1.0 - gammaSeries(a, x);
    return gammaContinuedFraction(a, x);
}

} // namespace detail

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility pop
#endif

namespace {

double gammaSeries(double a, double x) {
    double sum = 1.0 / a;
    double term = sum;
    for (int n = 1; n < 1000; ++n) {
        term *= x / (a + n);
        sum += term;
        if (std::fabs(term) < std::fabs(sum) * 1e-15) break;
    }
    return sum * std::exp(-x + a * std::log(x) - std::lgamma(a));
}

double gammaContinuedFraction(double a, double x) {
    constexpr double kTiny = 1e-300;
    double b = x + 1.0 - a;
    double c = 1.0 / kTiny;
    double d = 1.0 / b;
    double h = d;
    for (int i = 1; i <= 1000; ++i) {
        const double an = -i * (i - a);
        b += 2.0;
        d = an * d + b;
        if (std::fabs(d) < kTiny) d = kTiny;
        c = b + an / c;
        if (std::fabs(c) < kTiny) c = kTiny;
        d = 1.0 / d;
        const double delta = d * c;
        h *= delta;
        if (std::fabs(delta - 1.0) < 1e-15) break;
    }
    return std::exp(-x + a * std::log(x) - std::lgamma(a)) * h;
}

// ------------------------------------------------------- incomplete beta

double betaContinuedFraction(double x, double a, double b) {
    constexpr double kTiny = 1e-300;
    const double qab = a + b;
    const double qap = a + 1.0;
    const double qam = a - 1.0;
    double c = 1.0;
    double d = 1.0 - qab * x / qap;
    if (std::fabs(d) < kTiny) d = kTiny;
    d = 1.0 / d;
    double h = d;
    for (int m = 1; m <= 400; ++m) {
        const int m2 = 2 * m;
        double aa = m * (b - m) * x / ((qam + m2) * (a + m2));
        d = 1.0 + aa * d;
        if (std::fabs(d) < kTiny) d = kTiny;
        c = 1.0 + aa / c;
        if (std::fabs(c) < kTiny) c = kTiny;
        d = 1.0 / d;
        h *= d * c;
        aa = -(a + m) * (qab + m) * x / ((a + m2) * (qap + m2));
        d = 1.0 + aa * d;
        if (std::fabs(d) < kTiny) d = kTiny;
        c = 1.0 + aa / c;
        if (std::fabs(c) < kTiny) c = kTiny;
        d = 1.0 / d;
        const double delta = d * c;
        h *= delta;
        if (std::fabs(delta - 1.0) < 1e-15) break;
    }
    return h;
}

double solveMonotone(const std::function<double(double)>& cdf, double p,
                     double low, double high) {
    if (!(p > 0.0)) return low;
    if (!(p < 1.0)) return high;
    for (int i = 0; i < 200; ++i) {
        const double mid = 0.5 * (low + high);
        if (cdf(mid) < p)
            low = mid;
        else
            high = mid;
        if (high - low < 1e-12 * std::max(1.0, std::fabs(mid))) break;
    }
    return 0.5 * (low + high);
}

double normalCdfRaw(double x) { return 0.5 * std::erfc(-x / kSqrt2); }

} // namespace

double logBinomialPmf(int n, int k, double p) {
    if (n < 0 || k < 0 || k > n || p < 0.0 || p > 1.0)
        return -std::numeric_limits<double>::infinity();
    if (p == 0.0) return k == 0 ? 0.0 : -std::numeric_limits<double>::infinity();
    if (p == 1.0) return k == n ? 0.0 : -std::numeric_limits<double>::infinity();
    const double logChoose =
        std::lgamma(n + 1.0) - std::lgamma(k + 1.0) - std::lgamma(n - k + 1.0);
    return logChoose + k * std::log(p) + (n - k) * std::log1p(-p);
}

double logPoissonPmf(int k, double lambda) {
    if (k < 0 || lambda < 0.0) return -std::numeric_limits<double>::infinity();
    if (lambda == 0.0) return k == 0 ? 0.0 : -std::numeric_limits<double>::infinity();
    return -lambda + k * std::log(lambda) - std::lgamma(k + 1.0);
}

double poissonPmf(int k, double lambda) {
    const double value = logPoissonPmf(k, lambda);
    return std::isinf(value) ? 0.0 : std::exp(value);
}

double poissonCdf(int k, double lambda) {
    if (k < 0 || !std::isfinite(lambda) || lambda < 0.0) return 0.0;
    // P(X <= k) = Q(k + 1, lambda), the upper regularized incomplete gamma.
    // Summing exp(-lambda) lambda^i / i! directly underflows once lambda is
    // large, while the incomplete gamma stays accurate for every k.
    if (lambda == 0.0) return 1.0;
    const double value = detail::regularizedIncompleteGammaUpper(k + 1.0, lambda);
    if (!std::isfinite(value)) return std::numeric_limits<double>::quiet_NaN();
    return std::min(1.0, std::max(0.0, value));
}

double binomialCdfNumeric(int n, int k, double p) {
    if (n < 0 || k < 0 || !std::isfinite(p) || p < 0.0 || p > 1.0)
        return std::numeric_limits<double>::quiet_NaN();
    if (k >= n) return 1.0;
    if (p == 0.0) return 1.0;
    if (p == 1.0) return 0.0;
    // P(X <= k) = I_{1-p}(n - k, k + 1).  The incomplete beta is evaluated at
    // the smaller tail internally, so a large n does not lose the answer.
    return regularizedIncompleteBeta(1.0 - p, n - k, k + 1);
}

double negativeBinomialCdfNumeric(int failures, int successes, double p) {
    if (failures < 0 || successes < 1 || !std::isfinite(p) || p < 0.0 ||
        p > 1.0)
        return std::numeric_limits<double>::quiet_NaN();
    // A zero success probability never reaches the target, so every finite CDF
    // value is zero; p = 1 needs no trials at all.
    if (p == 0.0) return 0.0;
    if (p == 1.0) return 1.0;
    // P(X <= failures) = I_p(successes, failures + 1).
    return regularizedIncompleteBeta(p, successes, failures + 1.0);
}

double hypergeometricCdfNumeric(int population, int successes, int draws,
                                int observed) {
    if (population < 0 || successes < 0 || draws < 0 || observed < 0 ||
        successes > population || draws > population)
        return std::numeric_limits<double>::quiet_NaN();
    const int low = std::max(0, draws - (population - successes));
    if (observed < low) return 0.0;
    const int high = std::min(successes, draws);
    if (observed >= high) return 1.0;
    // No closed form: add the PMF over the support in log space.  Consecutive
    // terms follow a ratio, so one lgamma call seeds a million-term CDF.
    auto logPmfAtLow = [&](int i) {
        return std::lgamma(successes + 1.0) - std::lgamma(i + 1.0) -
               std::lgamma(successes - i + 1.0) +
               std::lgamma(population - successes + 1.0) -
               std::lgamma(draws - i + 1.0) -
               std::lgamma(population - successes - draws + i + 1.0) -
               std::lgamma(population + 1.0) + std::lgamma(draws + 1.0) +
               std::lgamma(population - draws + 1.0);
    };
    double logTerm = logPmfAtLow(low);
    double logSum = std::isfinite(logTerm)
                        ? logTerm
                        : -std::numeric_limits<double>::infinity();
    for (int i = low; i < observed; ++i) {
        logTerm += std::log(static_cast<double>(successes - i)) -
                   std::log(static_cast<double>(i + 1)) +
                   std::log(static_cast<double>(draws - i)) -
                   std::log(static_cast<double>(population - successes - draws + i + 1));
        if (!std::isfinite(logTerm)) continue;
        if (logSum == -std::numeric_limits<double>::infinity()) {
            logSum = logTerm;
        } else {
            const double highLog = std::max(logSum, logTerm);
            const double lowLog = std::min(logSum, logTerm);
            logSum = highLog + std::log1p(std::exp(lowLog - highLog));
        }
    }
    if (!std::isfinite(logSum)) return 0.0;
    return std::min(1.0, std::exp(logSum));
}

// ------------------------------------------------------------ continuous CDF

double normalPdf(double x, double mean, double sd) {
    if (!(sd > 0.0)) return std::numeric_limits<double>::quiet_NaN();
    const double z = (x - mean) / sd;
    return std::exp(-0.5 * z * z) / (sd * kSqrt2Pi);
}

double normalCdf(double x, double mean, double sd) {
    if (!(sd > 0.0)) return std::numeric_limits<double>::quiet_NaN();
    return normalCdfRaw((x - mean) / sd);
}

double normalQuantile(double p, double mean, double sd) {
    if (!(sd > 0.0) || std::isnan(p))
        return std::numeric_limits<double>::quiet_NaN();
    // Quantiles at the ends of the support are infinite limits, not failures.
    if (p <= 0.0) return -std::numeric_limits<double>::infinity();
    if (p >= 1.0) return std::numeric_limits<double>::infinity();
    // Acklam's approximation.
    static const double a[] = {-3.969683028665376e+01, 2.209460984245205e+02,
                               -2.759285104469687e+02, 1.383577518672690e+02,
                               -3.066479806614716e+01, 2.506628277459239e+00};
    static const double b[] = {-5.447609879822406e+01, 1.615858368580409e+02,
                               -1.556989798598866e+02, 6.680131188771972e+01,
                               -1.328068155288572e+01};
    static const double c[] = {-7.784894002430293e-03, -3.223964580411365e-01,
                               -2.400758277161838e+00, -2.549732539343734e+00,
                               4.374664141464968e+00, 2.938163982698783e+00};
    static const double d[] = {7.784695709041462e-03, 3.224671290700398e-01,
                               2.445134137142996e+00, 3.754408661907416e+00};
    const double plow = 0.02425, phigh = 1.0 - plow;
    double x = 0.0;
    if (p < plow) {
        const double q = std::sqrt(-2.0 * std::log(p));
        x = (((((c[0] * q + c[1]) * q + c[2]) * q + c[3]) * q + c[4]) * q + c[5]) /
            ((((d[0] * q + d[1]) * q + d[2]) * q + d[3]) * q + 1.0);
    } else if (p <= phigh) {
        const double q = p - 0.5;
        const double r = q * q;
        x = (((((a[0] * r + a[1]) * r + a[2]) * r + a[3]) * r + a[4]) * r + a[5]) * q /
            (((((b[0] * r + b[1]) * r + b[2]) * r + b[3]) * r + b[4]) * r + 1.0);
    } else {
        const double q = std::sqrt(-2.0 * std::log(1.0 - p));
        x = -(((((c[0] * q + c[1]) * q + c[2]) * q + c[3]) * q + c[4]) * q + c[5]) /
            ((((d[0] * q + d[1]) * q + d[2]) * q + d[3]) * q + 1.0);
    }
    // One Halley step removes the approximation error.
    const double e = normalCdfRaw(x) - p;
    const double u = e * kSqrt2Pi * std::exp(0.5 * x * x);
    x = x - u / (1.0 + 0.5 * x * u);
    return mean + sd * x;
}

double regularizedIncompleteGamma(double a, double x) {
    if (!(a > 0.0) || x < 0.0) return std::numeric_limits<double>::quiet_NaN();
    if (x == 0.0) return 0.0;
    if (x < a + 1.0) return gammaSeries(a, x);
    return 1.0 - gammaContinuedFraction(a, x);
}

double regularizedIncompleteBeta(double x, double a, double b) {
    if (!(a > 0.0) || !(b > 0.0) || std::isnan(x))
        return std::numeric_limits<double>::quiet_NaN();
    // Outside the support the CDF is saturated; those are limits, not errors.
    if (!(x > 0.0)) return 0.0;
    if (x >= 1.0) return 1.0;
    if (x > (a + 1.0) / (a + b + 2.0))
        return 1.0 - regularizedIncompleteBeta(1.0 - x, b, a);
    const double lnBeta = std::lgamma(a) + std::lgamma(b) - std::lgamma(a + b);
    const double front =
        std::exp(a * std::log(x) + b * std::log1p(-x) - lnBeta) / a;
    return front * betaContinuedFraction(x, a, b);
}

double exponentialPdf(double x, double rate) {
    if (!(rate > 0.0) || x < 0.0) return 0.0;
    return rate * std::exp(-rate * x);
}
double exponentialCdf(double x, double rate) {
    if (!(rate > 0.0) || x <= 0.0) return 0.0;
    return 1.0 - std::exp(-rate * x);
}

double gammaPdf(double x, double shape, double rate) {
    if (!(shape > 0.0) || !(rate > 0.0) || x < 0.0) return 0.0;
    if (x == 0.0) return shape < 1.0 ? std::numeric_limits<double>::infinity()
                                     : (shape == 1.0 ? rate : 0.0);
    return std::exp(shape * std::log(rate) + (shape - 1.0) * std::log(x) -
                    rate * x - std::lgamma(shape));
}
double gammaCdf(double x, double shape, double rate) {
    if (!(shape > 0.0) || !(rate > 0.0) || x <= 0.0) return 0.0;
    return regularizedIncompleteGamma(shape, rate * x);
}

double betaPdf(double x, double a, double b) {
    if (!(a > 0.0) || !(b > 0.0) || x < 0.0 || x > 1.0) return 0.0;
    const double lnBeta = std::lgamma(a) + std::lgamma(b) - std::lgamma(a + b);
    if (x == 0.0) return a < 1.0 ? std::numeric_limits<double>::infinity()
                                 : (a == 1.0 ? std::exp(-lnBeta) : 0.0);
    if (x == 1.0) return b < 1.0 ? std::numeric_limits<double>::infinity()
                                 : (b == 1.0 ? std::exp(-lnBeta) : 0.0);
    return std::exp((a - 1.0) * std::log(x) + (b - 1.0) * std::log1p(-x) - lnBeta);
}
double betaCdf(double x, double a, double b) {
    return regularizedIncompleteBeta(x, a, b);
}

double chiSquarePdf(double x, double df) {
    return gammaPdf(x, df / 2.0, 0.5);
}
double chiSquareCdf(double x, double df) {
    if (!(df > 0.0) || x <= 0.0) return 0.0;
    return regularizedIncompleteGamma(df / 2.0, x / 2.0);
}

double studentTPdf(double x, double df) {
    if (!(df > 0.0)) return std::numeric_limits<double>::quiet_NaN();
    const double lnBeta = std::lgamma(df / 2.0) + std::lgamma(0.5) -
                          std::lgamma(df / 2.0 + 0.5);
    return std::exp(-(df + 1.0) / 2.0 *
                        std::log1p(x * x / df) -
                    lnBeta) /
           std::sqrt(df);
}
double studentTCdf(double x, double df) {
    if (!(df > 0.0)) return std::numeric_limits<double>::quiet_NaN();
    const double ib = regularizedIncompleteBeta(df / (df + x * x), df / 2.0, 0.5);
    return x >= 0.0 ? 1.0 - 0.5 * ib : 0.5 * ib;
}

double fPdf(double x, double df1, double df2) {
    if (!(df1 > 0.0) || !(df2 > 0.0) || x < 0.0) return 0.0;
    if (x == 0.0) return df1 < 2.0 ? std::numeric_limits<double>::infinity()
                                   : (df1 == 2.0 ? 1.0 : 0.0);
    const double lnBeta = std::lgamma(df1 / 2.0) + std::lgamma(df2 / 2.0) -
                          std::lgamma((df1 + df2) / 2.0);
    return std::exp((df1 / 2.0) * std::log(df1 / df2) +
                    (df1 / 2.0 - 1.0) * std::log(x) -
                    ((df1 + df2) / 2.0) * std::log1p(df1 * x / df2) - lnBeta);
}
double fCdf(double x, double df1, double df2) {
    if (!(df1 > 0.0) || !(df2 > 0.0) || x <= 0.0) return 0.0;
    return regularizedIncompleteBeta(df1 * x / (df1 * x + df2), df1 / 2.0,
                                     df2 / 2.0);
}

namespace {

// Forty Gauss-Legendre nodes cover both integrals well enough for the HSD
// table; the inner z integral lives on [-6, 6], where the normal weight is
// already below 1e-8.
struct StudentizedGrid {
    std::vector<double> z, wz, u, wu;
    std::vector<double> phiZ;

    StudentizedGrid() {
        constexpr int kNodes = 48;
        std::vector<double> nodes, weights;
        ode::gaussLegendre(kNodes, nodes, weights);
        z.resize(kNodes);
        wz.resize(kNodes);
        u.resize(kNodes);
        wu.resize(kNodes);
        phiZ.resize(kNodes);
        for (int i = 0; i < kNodes; ++i) {
            z[static_cast<std::size_t>(i)] = 6.0 * nodes[static_cast<std::size_t>(i)];
            wz[static_cast<std::size_t>(i)] =
                6.0 * weights[static_cast<std::size_t>(i)];
            u[static_cast<std::size_t>(i)] =
                0.5 * (nodes[static_cast<std::size_t>(i)] + 1.0);
            wu[static_cast<std::size_t>(i)] =
                0.5 * weights[static_cast<std::size_t>(i)];
            phiZ[static_cast<std::size_t>(i)] =
                normalCdfRaw(z[static_cast<std::size_t>(i)]);
        }
    }
};

const StudentizedGrid& studentizedGrid() {
    static const StudentizedGrid grid;
    return grid;
}

} // namespace

double studentizedRangeCdf(double q, int groups, double df) {
    if (!(groups >= 2) || !(df > 0.0)) {
        return std::numeric_limits<double>::quiet_NaN();
    }
    if (std::isnan(q)) return std::numeric_limits<double>::quiet_NaN();
    if (q <= 0.0) return 0.0;
    if (q >= 100.0) return 1.0;
    const StudentizedGrid& grid = studentizedGrid();
    const double exponent = groups - 1;
    // Density of S = sqrt(chi-square_df / df):
    //   f_S(s) = 2 (df/2)^(df/2) / Gamma(df/2) * s^(df-1) e^{-df s^2 / 2}.
    const double logCoefficient =
        (df / 2.0) * std::log(df / 2.0) - std::lgamma(df / 2.0);
    double total = 0.0;
    for (std::size_t j = 0; j < grid.u.size(); ++j) {
        const double s = -std::log1p(-grid.u[j]);
        if (!(s > 0.0)) continue;
        const double density = 2.0 * std::exp(
            logCoefficient + (df - 1.0) * std::log(s) - df * s * s / 2.0);
        // Range CDF of `groups` standard normals, scaled by q * s.
        const double radius = q * s;
        double rangeSum = 0.0;
        for (std::size_t i = 0; i < grid.z.size(); ++i) {
            const double inside =
                grid.phiZ[i] - normalCdfRaw(grid.z[i] - radius);
            if (inside <= 0.0) continue;
            const double weight =
                std::exp(-0.5 * grid.z[i] * grid.z[i]) / kSqrt2Pi;
            rangeSum += grid.wz[i] * weight * std::pow(inside, exponent);
        }
        const double rangeCdf = static_cast<double>(groups) * rangeSum;
        total += grid.wu[j] * rangeCdf * density / (1.0 - grid.u[j]);
    }
    if (!std::isfinite(total)) return 0.0;
    return std::min(1.0, std::max(0.0, total));
}

double studentizedRangeQuantile(double p, int groups, double df) {
    if (!(p > 0.0 && p < 1.0) || !(groups >= 2) || !(df > 0.0))
        return std::numeric_limits<double>::quiet_NaN();
    double low = 0.0, high = 1.0;
    while (high < 100.0 && studentizedRangeCdf(high, groups, df) < p)
        high *= 2.0;
    for (int iteration = 0; iteration < 48; ++iteration) {
        const double mid = 0.5 * (low + high);
        if (studentizedRangeCdf(mid, groups, df) < p) {
            low = mid;
        } else {
            high = mid;
        }
    }
    return 0.5 * (low + high);
}

double weibullPdf(double x, double shape, double scale) {
    if (!(shape > 0.0) || !(scale > 0.0) || x < 0.0) return 0.0;
    if (x == 0.0) return shape < 1.0 ? std::numeric_limits<double>::infinity()
                                     : (shape == 1.0 ? 1.0 / scale : 0.0);
    const double z = x / scale;
    return (shape / scale) * std::pow(z, shape - 1.0) * std::exp(-std::pow(z, shape));
}
double weibullCdf(double x, double shape, double scale) {
    if (!(shape > 0.0) || !(scale > 0.0) || x <= 0.0) return 0.0;
    return 1.0 - std::exp(-std::pow(x / scale, shape));
}
double lognormalPdf(double x, double mu, double sigma) {
    if (!(sigma > 0.0) || x <= 0.0) return 0.0;
    const double z = (std::log(x) - mu) / sigma;
    return std::exp(-0.5 * z * z) / (x * sigma * kSqrt2Pi);
}
double lognormalCdf(double x, double mu, double sigma) {
    if (!(sigma > 0.0) || x <= 0.0) return 0.0;
    return normalCdfRaw((std::log(x) - mu) / sigma);
}
double cauchyPdf(double x, double location, double scale) {
    if (!(scale > 0.0)) return std::numeric_limits<double>::quiet_NaN();
    const double z = (x - location) / scale;
    return 1.0 / (kPi * scale * (1.0 + z * z));
}
double cauchyCdf(double x, double location, double scale) {
    if (!(scale > 0.0)) return std::numeric_limits<double>::quiet_NaN();
    return 0.5 + std::atan((x - location) / scale) / kPi;
}
double uniformPdf(double x, double a, double b) {
    if (!(b > a)) return std::numeric_limits<double>::quiet_NaN();
    return x < a || x > b ? 0.0 : 1.0 / (b - a);
}
double uniformCdf(double x, double a, double b) {
    if (!(b > a)) return std::numeric_limits<double>::quiet_NaN();
    if (x <= a) return 0.0;
    if (x >= b) return 1.0;
    return (x - a) / (b - a);
}

double laplacePdf(double x, double location, double scale) {
    if (!(scale > 0.0)) return std::numeric_limits<double>::quiet_NaN();
    return std::exp(-std::fabs(x - location) / scale) / (2.0 * scale);
}
double laplaceCdf(double x, double location, double scale) {
    if (!(scale > 0.0)) return std::numeric_limits<double>::quiet_NaN();
    const double z = (x - location) / scale;
    // Splitting at zero keeps the small tail accurate: exp(z) on the left and
    // exp(-z) on the right are both below one before the 1/2 factor.
    return z < 0.0 ? 0.5 * std::exp(z) : 1.0 - 0.5 * std::exp(-z);
}
double paretoPdf(double x, double scale, double shape) {
    if (!(scale > 0.0) || !(shape > 0.0))
        return std::numeric_limits<double>::quiet_NaN();
    if (x < scale) return 0.0;
    // log form: shape*scale^shape / x^(shape+1) overflows for large shape.
    return std::exp(std::log(shape) + shape * std::log(scale) -
                    (shape + 1.0) * std::log(x));
}
double paretoCdf(double x, double scale, double shape) {
    if (!(scale > 0.0) || !(shape > 0.0))
        return std::numeric_limits<double>::quiet_NaN();
    if (x <= scale) return 0.0;
    return -std::expm1(shape * std::log(scale / x));
}

double exponentialQuantile(double p, double rate) {
    if (!(rate > 0.0) || !(p >= 0.0 && p < 1.0))
        return std::numeric_limits<double>::quiet_NaN();
    return -std::log1p(-p) / rate;
}
double weibullQuantile(double p, double shape, double scale) {
    if (!(shape > 0.0) || !(scale > 0.0) || !(p >= 0.0 && p < 1.0))
        return std::numeric_limits<double>::quiet_NaN();
    return scale * std::pow(-std::log1p(-p), 1.0 / shape);
}
double lognormalQuantile(double p, double mu, double sigma) {
    if (!(sigma > 0.0) || !(p > 0.0 && p < 1.0))
        return std::numeric_limits<double>::quiet_NaN();
    return std::exp(mu + sigma * normalQuantile(p));
}
double cauchyQuantile(double p, double location, double scale) {
    if (!(scale > 0.0) || !(p > 0.0 && p < 1.0))
        return std::numeric_limits<double>::quiet_NaN();
    return location + scale * std::tan(kPi * (p - 0.5));
}
double laplaceQuantile(double p, double location, double scale) {
    if (!(scale > 0.0) || !(p > 0.0 && p < 1.0))
        return std::numeric_limits<double>::quiet_NaN();
    const double d = p - 0.5;
    const double z = std::log1p(-2.0 * std::fabs(d));
    return d < 0.0 ? location + scale * z : location - scale * z;
}
double paretoQuantile(double p, double scale, double shape) {
    if (!(scale > 0.0) || !(shape > 0.0) || !(p >= 0.0 && p < 1.0))
        return std::numeric_limits<double>::quiet_NaN();
    return scale * std::pow(1.0 - p, -1.0 / shape);
}

double gammaQuantile(double p, double shape, double rate) {
    if (!std::isfinite(p) || p < 0.0 || p > 1.0)
        return std::numeric_limits<double>::quiet_NaN();
    if (!(shape > 0.0) || !(rate > 0.0)) return std::numeric_limits<double>::quiet_NaN();
    double high = std::max(1.0, shape / rate);
    while (gammaCdf(high, shape, rate) < p && high < 1e12) high *= 2.0;
    return solveMonotone([&](double x) { return gammaCdf(x, shape, rate); }, p, 0.0, high);
}
double betaQuantile(double p, double a, double b) {
    if (!std::isfinite(p) || p < 0.0 || p > 1.0)
        return std::numeric_limits<double>::quiet_NaN();
    if (!(a > 0.0) || !(b > 0.0)) return std::numeric_limits<double>::quiet_NaN();
    return solveMonotone([&](double x) { return betaCdf(x, a, b); }, p, 0.0, 1.0);
}
double chiSquareQuantile(double p, double df) {
    if (!std::isfinite(p) || p < 0.0 || p > 1.0)
        return std::numeric_limits<double>::quiet_NaN();
    if (!(df > 0.0)) return std::numeric_limits<double>::quiet_NaN();
    double high = std::max(1.0, df);
    while (chiSquareCdf(high, df) < p && high < 1e12) high *= 2.0;
    return solveMonotone([&](double x) { return chiSquareCdf(x, df); }, p, 0.0, high);
}
double studentTQuantile(double p, double df) {
    if (!std::isfinite(p) || p < 0.0 || p > 1.0)
        return std::numeric_limits<double>::quiet_NaN();
    if (!(df > 0.0)) return std::numeric_limits<double>::quiet_NaN();
    if (!(p > 0.0)) return -std::numeric_limits<double>::infinity();
    if (!(p < 1.0)) return std::numeric_limits<double>::infinity();
    // The t law has unbounded support on both sides, so the bracket must cover
    // the lower tail too: expanding only while CDF(high) < p leaves p < 1/2
    // bracketed by [-1, 1] and silently clamps the answer to -1.
    double high = 1.0;
    while (studentTCdf(high, df) < p && high < 1e12) high *= 2.0;
    while (studentTCdf(-high, df) > p && high < 1e12) high *= 2.0;
    return solveMonotone([&](double x) { return studentTCdf(x, df); }, p, -high, high);
}
double fQuantile(double p, double df1, double df2) {
    if (!std::isfinite(p) || p < 0.0 || p > 1.0)
        return std::numeric_limits<double>::quiet_NaN();
    if (!(df1 > 0.0) || !(df2 > 0.0)) return std::numeric_limits<double>::quiet_NaN();
    double high = 1.0;
    while (fCdf(high, df1, df2) < p && high < 1e12) high *= 2.0;
    return solveMonotone([&](double x) { return fCdf(x, df1, df2); }, p, 0.0, high);
}

} // namespace probability
} // namespace infinit
