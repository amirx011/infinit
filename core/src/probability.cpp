// Infinit Lab — exact and certified probability & statistics.
// SPDX-License-Identifier: Apache-2.0
#include "infinit/probability.hpp"

#include "infinit/discrete.hpp"
#include "special_functions.hpp"

#include <algorithm>
#include <cmath>
#include <functional>
#include <limits>
#include <map>
#include <numeric>
#include <queue>
#include <stdexcept>
#include <utility>

namespace infinit {
namespace probability {
namespace {

using ode::Rational;
using Matrix = std::vector<std::vector<Rational>>;

constexpr double kPi = 3.141592653589793238462643383279502884;
constexpr double kSqrt2 = 1.414213562373095048801688724209698079;
constexpr double kSqrt2Pi = 2.506628274631000502415765284811045253;

bool validProbability(const Rational& p) {
    return !p.isNeg() && p.n <= p.d;
}

// A statistics routine cannot say anything about a non-finite sample; letting
// a NaN through produces a "successful" NaN result instead of a refusal.
bool allFinite(const std::vector<double>& values) {
    for (double value : values)
        if (!std::isfinite(value)) return false;
    return true;
}

bool allFiniteRows(const std::vector<std::vector<double>>& rows) {
    for (const auto& row : rows)
        if (!allFinite(row)) return false;
    return true;
}

// Overflowing accumulation (1e308 values, for instance) can turn a test that
// the caller believes succeeded into an infinite one.  A refusal is honest.
bool finiteTestResult(const TestResult& result) {
    return std::isfinite(result.statistic) && std::isfinite(result.pValue) &&
           std::isfinite(result.estimate) && std::isfinite(result.standardError);
}

double gammaSeries(double a, double x);
double gammaContinuedFraction(double a, double x);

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

double studentTUpperTail(double x, double df) {
    if (!(df > 0.0) || std::isnan(x))
        return std::numeric_limits<double>::quiet_NaN();
    if (x == 0.0) return 0.5;
    const double ib =
        regularizedIncompleteBeta(df / (df + x * x), df / 2.0, 0.5);
    return x > 0.0 ? 0.5 * ib : 1.0 - 0.5 * ib;
}

double fUpperTail(double x, double df1, double df2) {
    if (!(df1 > 0.0) || !(df2 > 0.0) || std::isnan(x))
        return std::numeric_limits<double>::quiet_NaN();
    if (!(x > 0.0)) return 1.0;
    return regularizedIncompleteBeta(df2 / (df2 + df1 * x), df2 / 2.0,
                                     df1 / 2.0);
}

double chiSquareUpperTail(double x, double df) {
    if (!(df > 0.0) || x < 0.0)
        return std::numeric_limits<double>::quiet_NaN();
    if (x == 0.0) return 1.0;
    return regularizedIncompleteGammaUpper(df / 2.0, x / 2.0);
}

Rational rationalPow(Rational base, long long exponent) {
    if (exponent < 0) return rationalPow(base.inv(), -exponent);
    Rational result(1);
    while (exponent > 0) {
        if (exponent & 1) result = result * base;
        exponent >>= 1;
        if (exponent) base = base * base;
    }
    return result;
}

Rational ipow(const Rational& base, long long exponent) {
    return rationalPow(base, exponent);
}

bool binomialCoefficient(long long n, long long k, long long* out) {
    return discrete::safeBinomial(n, k, out);
}

// --------------------------------------------------------- incomplete gamma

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

// --------------------------------------------------------------- rational

Matrix identityMatrix(std::size_t n) {
    Matrix out(n, std::vector<Rational>(n, Rational(0)));
    for (std::size_t i = 0; i < n; ++i) out[i][i] = Rational(1);
    return out;
}

Matrix multiply(const Matrix& a, const Matrix& b) {
    const std::size_t n = a.size();
    Matrix out(n, std::vector<Rational>(n, Rational(0)));
    for (std::size_t i = 0; i < n; ++i)
        for (std::size_t k = 0; k < n; ++k) {
            if (a[i][k].isZero()) continue;
            for (std::size_t j = 0; j < n; ++j)
                if (!b[k][j].isZero())
                    out[i][j] = out[i][j] + a[i][k] * b[k][j];
        }
    return out;
}

// Reduced row echelon form and a nullspace basis.
bool rref(Matrix& a, std::vector<int>* pivots) {
    const std::size_t rows = a.size();
    const std::size_t cols = rows == 0 ? 0 : a[0].size();
    pivots->clear();
    std::size_t pivotRow = 0;
    for (std::size_t col = 0; col < cols && pivotRow < rows; ++col) {
        std::size_t found = pivotRow;
        while (found < rows && a[found][col].isZero()) ++found;
        if (found == rows) continue;
        if (found != pivotRow) std::swap(a[found], a[pivotRow]);
        const Rational inv = a[pivotRow][col].inv();
        for (std::size_t j = col; j < cols; ++j) a[pivotRow][j] = a[pivotRow][j] * inv;
        for (std::size_t r = 0; r < rows; ++r) {
            if (r == pivotRow || a[r][col].isZero()) continue;
            const Rational factor = a[r][col];
            for (std::size_t j = col; j < cols; ++j)
                a[r][j] = a[r][j] - factor * a[pivotRow][j];
        }
        pivots->push_back(static_cast<int>(col));
        ++pivotRow;
    }
    return true;
}

bool invertMatrix(const Matrix& matrix, Matrix* out) {
    if (!out) return false;
    out->clear();
    const std::size_t n = matrix.size();
    if (n == 0) return false;
    for (const auto& row : matrix)
        if (row.size() != n) return false;
    Matrix augmented(n, std::vector<Rational>(2 * n, Rational(0)));
    for (std::size_t i = 0; i < n; ++i) {
        for (std::size_t j = 0; j < n; ++j) augmented[i][j] = matrix[i][j];
        augmented[i][n + i] = Rational(1);
    }
    for (std::size_t col = 0; col < n; ++col) {
        std::size_t pivot = col;
        while (pivot < n && augmented[pivot][col].isZero()) ++pivot;
        if (pivot == n) return false;
        if (pivot != col) std::swap(augmented[pivot], augmented[col]);
        const Rational inverse = augmented[col][col].inv();
        for (std::size_t j = 0; j < 2 * n; ++j)
            augmented[col][j] = augmented[col][j] * inverse;
        for (std::size_t row = 0; row < n; ++row) {
            if (row == col || augmented[row][col].isZero()) continue;
            const Rational factor = augmented[row][col];
            for (std::size_t j = 0; j < 2 * n; ++j)
                augmented[row][j] =
                    augmented[row][j] - factor * augmented[col][j];
        }
    }
    out->assign(n, std::vector<Rational>(n, Rational(0)));
    for (std::size_t i = 0; i < n; ++i)
        for (std::size_t j = 0; j < n; ++j)
            (*out)[i][j] = augmented[i][n + j];
    return true;
}

Matrix multiplyRect(const Matrix& a, const Matrix& b) {
    Matrix out(a.size(), std::vector<Rational>(b.empty() ? 0 : b[0].size(),
                                              Rational(0)));
    for (std::size_t i = 0; i < a.size(); ++i)
        for (std::size_t k = 0; k < a[i].size(); ++k) {
            if (a[i][k].isZero()) continue;
            for (std::size_t j = 0; j < out[i].size(); ++j)
                if (!b[k][j].isZero())
                    out[i][j] = out[i][j] + a[i][k] * b[k][j];
        }
    return out;
}

bool nullspaceBasis(const Matrix& matrix, std::vector<std::vector<Rational>>* basis) {
    if (basis == nullptr || matrix.empty()) return false;
    const std::size_t n = matrix.size();
    Matrix reduced = matrix;
    std::vector<int> pivots;
    rref(reduced, &pivots);
    std::vector<bool> isPivot(n, false);
    for (int p : pivots) isPivot[static_cast<std::size_t>(p)] = true;
    basis->clear();
    for (std::size_t freeCol = 0; freeCol < n; ++freeCol) {
        if (isPivot[freeCol]) continue;
        std::vector<Rational> vector(n, Rational(0));
        vector[freeCol] = Rational(1);
        for (std::size_t row = 0; row < pivots.size(); ++row)
            vector[static_cast<std::size_t>(pivots[row])] = -reduced[row][freeCol];
        basis->push_back(std::move(vector));
    }
    return true;
}

// --------------------------------------------------------------- QR / OLS

bool householderLeastSquares(const std::vector<std::vector<double>>& x,
                             const std::vector<double>& y,
                             std::vector<double>* coefficients,
                             std::vector<double>* standardErrors,
                             double* rSquared, double* residualStandardError,
                             std::string* failure) {
    if (failure) failure->clear();
    if (!coefficients || !standardErrors || !rSquared || !residualStandardError)
        return false;
    const std::size_t rows = x.size();
    if (rows == 0 || y.size() != rows) return false;
    const std::size_t cols = x[0].size();
    if (cols == 0 || rows <= cols) return false;
    for (const auto& row : x)
        if (row.size() != cols) return false;

    std::vector<std::vector<double>> a = x;
    std::vector<double> b = y;
    for (std::size_t k = 0; k < cols; ++k) {
        double norm = 0.0;
        for (std::size_t i = k; i < rows; ++i) norm += a[i][k] * a[i][k];
        norm = std::sqrt(norm);
        if (norm < 1e-14) {
            // A zero pivot means the columns are linearly dependent: the
            // design is fully collinear, not merely badly scaled.
            if (failure) *failure = "prob.collinear_design_matrix";
            return false;
        }
        const double alpha = a[k][k] >= 0.0 ? -norm : norm;
        std::vector<double> v(rows - k, 0.0);
        for (std::size_t i = k; i < rows; ++i) v[i - k] = a[i][k];
        v[0] -= alpha;
        double vnorm = 0.0;
        for (double value : v) vnorm += value * value;
        if (vnorm < 1e-30) {
            if (failure) *failure = "prob.collinear_design_matrix";
            return false;
        }
        for (std::size_t j = k; j < cols; ++j) {
            double dot = 0.0;
            for (std::size_t i = k; i < rows; ++i) dot += a[i][j] * v[i - k];
            const double factor = 2.0 * dot / vnorm;
            for (std::size_t i = k; i < rows; ++i)
                a[i][j] -= factor * v[i - k];
        }
        double dot = 0.0;
        for (std::size_t i = k; i < rows; ++i) dot += b[i] * v[i - k];
        const double factor = 2.0 * dot / vnorm;
        for (std::size_t i = k; i < rows; ++i) b[i] -= factor * v[i - k];
        a[k][k] = alpha;
        for (std::size_t i = k + 1; i < rows; ++i) a[i][k] = 0.0;
    }

    std::vector<double> beta(cols, 0.0);
    for (std::size_t i = cols; i-- > 0;) {
        double sum = b[i];
        for (std::size_t j = i + 1; j < cols; ++j) sum -= a[i][j] * beta[j];
        if (std::fabs(a[i][i]) < 1e-14) {
            if (failure) *failure = "prob.collinear_design_matrix";
            return false;
        }
        beta[i] = sum / a[i][i];
    }

    double rss = 0.0;
    double meanY = 0.0;
    for (double value : y) meanY += value;
    meanY /= static_cast<double>(rows);
    double tss = 0.0;
    for (std::size_t row = 0; row < rows; ++row) {
        double fitted = 0.0;
        for (std::size_t j = 0; j < cols; ++j) fitted += x[row][j] * beta[j];
        const double residual = y[row] - fitted;
        rss += residual * residual;
        tss += (y[row] - meanY) * (y[row] - meanY);
    }
    *coefficients = beta;
    *rSquared = tss > 1e-300 ? 1.0 - rss / tss : 0.0;
    *residualStandardError =
        std::sqrt(rss / static_cast<double>(rows - cols));

    // R^-1 then cov = sigma^2 R^-1 (R^-1)^T.
    const double sigma2 = rss / static_cast<double>(rows - cols);
    std::vector<std::vector<double>> rinv(cols, std::vector<double>(cols, 0.0));
    for (std::size_t col = 0; col < cols; ++col) {
        std::vector<double> unit(cols, 0.0);
        unit[col] = 1.0;
        std::vector<double> solution(cols, 0.0);
        for (std::size_t i = cols; i-- > 0;) {
            double sum = unit[i];
            for (std::size_t j = i + 1; j < cols; ++j)
                sum -= a[i][j] * solution[j];
            solution[i] = sum / a[i][i];
        }
        for (std::size_t row = 0; row < cols; ++row) rinv[row][col] = solution[row];
    }
    standardErrors->assign(cols, 0.0);
    for (std::size_t i = 0; i < cols; ++i) {
        double variance = 0.0;
        for (std::size_t j = 0; j < cols; ++j) variance += rinv[i][j] * rinv[i][j];
        (*standardErrors)[i] = std::sqrt(std::max(0.0, variance * sigma2));
    }
    return true;
}

std::vector<double> ranks(const std::vector<double>& values) {
    const std::size_t n = values.size();
    std::vector<std::size_t> order(n);
    std::iota(order.begin(), order.end(), 0);
    std::sort(order.begin(), order.end(), [&](std::size_t a, std::size_t b) {
        if (values[a] != values[b]) return values[a] < values[b];
        return a < b;
    });
    std::vector<double> result(n, 0.0);
    for (std::size_t i = 0; i < n;) {
        std::size_t j = i + 1;
        while (j < n && values[order[j]] == values[order[i]]) ++j;
        const double rank = (static_cast<double>(i) + static_cast<double>(j - 1)) / 2.0 +
                            1.0;
        for (std::size_t k = i; k < j; ++k) result[order[k]] = rank;
        i = j;
    }
    return result;
}

double varianceOf(const std::vector<double>& values, double mean) {
    if (values.size() < 2) return 0.0;
    double sum = 0.0;
    for (double value : values) {
        const double d = value - mean;
        sum += d * d;
    }
    return sum / static_cast<double>(values.size() - 1);
}

} // namespace

// ---------------------------------------------------------------- conditioning

bool totalProbability(const std::vector<Rational>& priors,
                      const std::vector<Rational>& conditionals,
                      Rational* out) {
    try {
        if (!out || priors.empty() || priors.size() != conditionals.size()) return false;
        Rational sum(0), priorSum(0);
        for (std::size_t i = 0; i < priors.size(); ++i) {
            if (!validProbability(priors[i]) || !validProbability(conditionals[i]))
                return false;
            sum = sum + priors[i] * conditionals[i];
            priorSum = priorSum + priors[i];
        }
        if (!priorSum.isOne()) return false;
        *out = sum;
        return true;

    } catch (const std::exception&) {
        // Exact arithmetic is int64: a value that cannot be represented is
        // reported as unavailable instead of throwing across the C ABI.
        return false;
    }
}

bool bayesPosterior(const std::vector<Rational>& priors,
                    const std::vector<Rational>& likelihoods,
                    std::vector<Rational>* posterior) {
    try {
        if (!posterior) return false;
        // A refused computation must not leave an earlier posterior behind.
        posterior->clear();
        if (priors.empty() || priors.size() != likelihoods.size()) return false;
        Rational evidence(0), priorSum(0);
        for (std::size_t i = 0; i < priors.size(); ++i) {
            if (!validProbability(priors[i]) || !validProbability(likelihoods[i]))
                return false;
            evidence = evidence + priors[i] * likelihoods[i];
            priorSum = priorSum + priors[i];
        }
        if (!priorSum.isOne() || evidence.isZero()) return false;
        posterior->assign(priors.size(), Rational(0));
        for (std::size_t i = 0; i < priors.size(); ++i)
            (*posterior)[i] = priors[i] * likelihoods[i] / evidence;
        return true;

    } catch (const std::exception&) {
        // Exact arithmetic is int64: a value that cannot be represented is
        // reported as unavailable instead of throwing across the C ABI.
        return false;
    }
}

bool independent(const Rational& p_a, const Rational& p_b,
                 const Rational& p_ab, bool* out) {
    try {
        if (!out || !validProbability(p_a) || !validProbability(p_b) ||
            !validProbability(p_ab))
            return false;
        *out = (p_a * p_b == p_ab);
        return true;

    } catch (const std::exception&) {
        // Exact arithmetic is int64: a value that cannot be represented is
        // reported as unavailable instead of throwing across the C ABI.
        return false;
    }
}

// ---------------------------------------------------------------- discrete PMF

bool binomialPmf(int n, int k, const Rational& p, Rational* out) {
    try {
        if (!out || n < 0 || k < 0 || k > n || !validProbability(p)) return false;
        long long choose = 0;
        if (!binomialCoefficient(n, k, &choose)) return false;
        const Rational term = Rational(choose) * ipow(p, k) *
                              ipow(Rational(1) - p, n - k);
        *out = term;
        return true;

    } catch (const std::exception&) {
        // Exact arithmetic is int64: a value that cannot be represented is
        // reported as unavailable instead of throwing across the C ABI.
        return false;
    }
}

bool binomialCdf(int n, int k, const Rational& p, Rational* out) {
    try {
        if (!out || n < 0 || !validProbability(p)) return false;
        if (k < 0) {
            *out = Rational(0);
            return true;
        }
        if (k > n) k = n;
        Rational sum(0);
        for (int i = 0; i <= k; ++i) {
            Rational term;
            if (!binomialPmf(n, i, p, &term)) return false;
            sum = sum + term;
        }
        *out = sum;
        return true;

    } catch (const std::exception&) {
        // Exact arithmetic is int64: a value that cannot be represented is
        // reported as unavailable instead of throwing across the C ABI.
        return false;
    }
}

bool geometricPmf(int k, const Rational& p, Rational* out) {
    try {
        if (!out || k < 1 || !validProbability(p) || p.isZero()) return false;
        *out = p * ipow(Rational(1) - p, k - 1);
        return true;

    } catch (const std::exception&) {
        // Exact arithmetic is int64: a value that cannot be represented is
        // reported as unavailable instead of throwing across the C ABI.
        return false;
    }
}

bool geometricCdf(int k, const Rational& p, Rational* out) {
    try {
        if (!out || k < 1 || !validProbability(p) || p.isZero()) return false;
        *out = Rational(1) - ipow(Rational(1) - p, k);
        return true;

    } catch (const std::exception&) {
        // Exact arithmetic is int64: a value that cannot be represented is
        // reported as unavailable instead of throwing across the C ABI.
        return false;
    }
}

bool negativeBinomialPmf(int failures, int successes, const Rational& p,
                         Rational* out) {
    try {
        if (!out || failures < 0 || successes < 1 || !validProbability(p))
            return false;
        long long choose = 0;
        if (!binomialCoefficient(failures + successes - 1, failures, &choose))
            return false;
        *out = Rational(choose) * ipow(p, successes) *
               ipow(Rational(1) - p, failures);
        return true;

    } catch (const std::exception&) {
        // Exact arithmetic is int64: a value that cannot be represented is
        // reported as unavailable instead of throwing across the C ABI.
        return false;
    }
}

bool hypergeometricPmf(int population, int successes, int draws,
                       int observed, Rational* out) {
    try {
        if (!out || population < 0 || successes < 0 || draws < 0 || observed < 0 ||
            successes > population || draws > population || observed > successes ||
            draws - observed > population - successes)
            return false;
        long long a = 0, b = 0, total = 0;
        if (!binomialCoefficient(successes, observed, &a) ||
            !binomialCoefficient(population - successes, draws - observed, &b) ||
            !binomialCoefficient(population, draws, &total) || total == 0)
            return false;
        *out = Rational(a) * Rational(b) / Rational(total);
        return true;

    } catch (const std::exception&) {
        // Exact arithmetic is int64: a value that cannot be represented is
        // reported as unavailable instead of throwing across the C ABI.
        return false;
    }
}

// ---------------------------------------------------------------- moments

namespace {

MomentSummary rationalMoments(const Rational& mean, const Rational& variance,
                              double skewness, double excessKurtosis) {
    MomentSummary out;
    out.ok = true;
    out.exact = true;
    out.meanExact = mean;
    out.varianceExact = variance;
    out.mean = mean.toDouble();
    out.variance = variance.toDouble();
    out.skewness = skewness;
    out.excessKurtosis = excessKurtosis;
    return out;
}

} // namespace

MomentSummary binomialMoments(int n, const Rational& p) {
    if (n < 0 || !validProbability(p)) return {};
    const Rational mean = Rational(n) * p;
    const Rational variance = Rational(n) * p * (Rational(1) - p);
    const double meanD = mean.toDouble();
    const double varianceD = variance.toDouble();
    double skewness = 0.0, kurtosis = 0.0;
    if (varianceD > 0.0) {
        const double q = 1.0 - p.toDouble();
        skewness = (q - p.toDouble()) / std::sqrt(varianceD);
        kurtosis = (1.0 - 6.0 * p.toDouble() * q) / varianceD;
    }
    (void)meanD;
    return rationalMoments(mean, variance, skewness, kurtosis);
}

MomentSummary geometricMoments(const Rational& p) {
    if (!validProbability(p) || p.isZero()) return {};
    const Rational q = Rational(1) - p;
    const Rational mean = Rational(1) / p;
    const Rational variance = q / (p * p);
    const double pD = p.toDouble();
    const double qD = q.toDouble();
    double skewness = 0.0, kurtosis = 0.0;
    if (qD > 0.0) {
        skewness = (2.0 - pD) / std::sqrt(qD);
        kurtosis = 6.0 + pD * pD / qD;
    }
    return rationalMoments(mean, variance, skewness, kurtosis);
}

MomentSummary negativeBinomialMoments(int successes, const Rational& p) {
    if (successes < 1 || !validProbability(p) || p.isZero()) return {};
    const Rational q = Rational(1) - p;
    const Rational mean = Rational(successes) * q / p;
    const Rational variance = Rational(successes) * q / (p * p);
    const double pD = p.toDouble();
    const double qD = q.toDouble();
    const double r = static_cast<double>(successes);
    double skewness = 0.0, kurtosis = 0.0;
    if (qD > 0.0) {
        skewness = (2.0 - pD) / std::sqrt(r * qD);
        kurtosis = 6.0 / r + pD * pD / (r * qD);
    }
    return rationalMoments(mean, variance, skewness, kurtosis);
}

MomentSummary poissonMoments(double lambda) {
    if (!(lambda > 0.0) || !std::isfinite(lambda)) return {};
    MomentSummary out;
    out.ok = true;
    out.mean = lambda;
    out.variance = lambda;
    out.skewness = 1.0 / std::sqrt(lambda);
    out.excessKurtosis = 1.0 / lambda;
    return out;
}

MomentSummary normalMoments(double mean, double sd) {
    if (!(sd > 0.0) || !std::isfinite(mean) || !std::isfinite(sd)) return {};
    MomentSummary out;
    out.ok = true;
    out.mean = mean;
    out.variance = sd * sd;
    return out;
}

MomentSummary exponentialMoments(double rate) {
    if (!(rate > 0.0) || !std::isfinite(rate)) return {};
    MomentSummary out;
    out.ok = true;
    out.mean = 1.0 / rate;
    out.variance = 1.0 / (rate * rate);
    out.skewness = 2.0;
    out.excessKurtosis = 6.0;
    return out;
}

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
    const double value = regularizedIncompleteGammaUpper(k + 1.0, lambda);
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

// ---------------------------------------------------------------- statistics

void WelfordStats::push(double x) {
    ++n;
    if (!has_values) {
        minimum = maximum = x;
        has_values = true;
    } else {
        minimum = std::min(minimum, x);
        maximum = std::max(maximum, x);
    }
    const double delta = x - mean;
    mean += delta / static_cast<double>(n);
    m2 += delta * (x - mean);
}

double WelfordStats::sampleVariance() const {
    return n > 1 ? m2 / static_cast<double>(n - 1) : 0.0;
}
double WelfordStats::populationVariance() const {
    return n > 0 ? m2 / static_cast<double>(n) : 0.0;
}
double WelfordStats::sampleSd() const { return std::sqrt(sampleVariance()); }

void WelfordBivariate::push(double x, double y) {
    ++n;
    const double dx = x - meanX;
    meanX += dx / static_cast<double>(n);
    const double dy = y - meanY;
    meanY += dy / static_cast<double>(n);
    m2X += dx * (x - meanX);
    m2Y += dy * (y - meanY);
    cXY += dx * (y - meanY);
}
double WelfordBivariate::sampleVarianceX() const {
    return n > 1 ? m2X / static_cast<double>(n - 1) : 0.0;
}
double WelfordBivariate::sampleVarianceY() const {
    return n > 1 ? m2Y / static_cast<double>(n - 1) : 0.0;
}
double WelfordBivariate::sampleCovariance() const {
    return n > 1 ? cXY / static_cast<double>(n - 1) : 0.0;
}
double WelfordBivariate::correlation() const {
    // A correlation needs a spread on both axes.  Returning zero for a
    // constant sample would claim "no relation" where the coefficient is
    // simply undefined; NaN lets the caller report that honestly.
    if (n < 2) return std::numeric_limits<double>::quiet_NaN();
    const double denominator = std::sqrt(m2X * m2Y);
    if (!(denominator > 0.0) || !std::isfinite(denominator))
        return std::numeric_limits<double>::quiet_NaN();
    return cXY / denominator;
}

double pearsonCorrelation(const std::vector<double>& x,
                          const std::vector<double>& y) {
    if (x.size() != y.size() || x.size() < 2) return std::numeric_limits<double>::quiet_NaN();
    for (std::size_t i = 0; i < x.size(); ++i) {
        if (!std::isfinite(x[i]) || !std::isfinite(y[i]))
            return std::numeric_limits<double>::quiet_NaN();
    }
    WelfordBivariate stats;
    for (std::size_t i = 0; i < x.size(); ++i) stats.push(x[i], y[i]);
    return stats.correlation();
}

double spearmanCorrelation(const std::vector<double>& x,
                           const std::vector<double>& y) {
    if (x.size() != y.size() || x.size() < 2) return std::numeric_limits<double>::quiet_NaN();
    for (std::size_t i = 0; i < x.size(); ++i) {
        // ranks() sorts, and NaN has no defined order there.
        if (!std::isfinite(x[i]) || !std::isfinite(y[i]))
            return std::numeric_limits<double>::quiet_NaN();
    }
    return pearsonCorrelation(ranks(x), ranks(y));
}

bool simpleLinearRegression(const std::vector<double>& x,
                            const std::vector<double>& y,
                            RegressionResult* out) {
    if (!out || x.size() != y.size()) return false;
    std::vector<std::vector<double>> matrix;
    matrix.reserve(x.size());
    for (double value : x) matrix.push_back({value});
    return multipleLinearRegression(matrix, y, out);
}

bool exactLinearRegression(const std::vector<Rational>& x,
                           const std::vector<Rational>& y, Rational* slope,
                           Rational* intercept, Rational* rSquared) {
    if (!slope || !intercept || !rSquared || x.size() != y.size() ||
        x.size() < 2)
        return false;
    const Rational n(static_cast<long long>(x.size()));
    Rational sumX(0), sumY(0), sumXX(0), sumXY(0), sumYY(0);
    for (std::size_t i = 0; i < x.size(); ++i) {
        sumX = sumX + x[i];
        sumY = sumY + y[i];
        sumXX = sumXX + x[i] * x[i];
        sumXY = sumXY + x[i] * y[i];
        sumYY = sumYY + y[i] * y[i];
    }
    const Rational sxx = sumXX - sumX * sumX / n;
    if (sxx.isZero()) return false;
    const Rational sxy = sumXY - sumX * sumY / n;
    const Rational syy = sumYY - sumY * sumY / n;
    if (syy.isZero()) return false;
    *slope = sxy / sxx;
    *intercept = (sumY - (*slope) * sumX) / n;
    *rSquared = sxy * sxy / (sxx * syy);
    return true;
}

bool multipleLinearRegression(const std::vector<std::vector<double>>& x,
                              const std::vector<double>& y,
                              RegressionResult* out) {
    if (!out) return false;
    *out = RegressionResult{};
    if (x.empty() || x.size() != y.size() || !allFiniteRows(x) || !allFinite(y))
        return false;
    const std::size_t p = x[0].size() + 1;
    std::vector<std::vector<double>> design;
    design.reserve(x.size());
    for (const auto& row : x) {
        if (row.size() + 1 != p) return false;
        std::vector<double> withIntercept;
        withIntercept.reserve(p);
        withIntercept.push_back(1.0);
        withIntercept.insert(withIntercept.end(), row.begin(), row.end());
        design.push_back(std::move(withIntercept));
    }
    RegressionResult result;
    if (!householderLeastSquares(design, y, &result.coefficients,
                                 &result.standardErrors, &result.rSquared,
                                 &result.residualStandardError,
                                 &result.failure)) {
        // Keep the structured reason so the caller can say why it failed.
        *out = std::move(result);
        return false;
    }
    for (double coefficient : result.coefficients)
        if (!std::isfinite(coefficient)) return false;
    if (!std::isfinite(result.rSquared) ||
        !std::isfinite(result.residualStandardError))
        return false;
    result.ok = true;
    result.observations = y.size();
    *out = std::move(result);
    return true;
}

bool zTest(const std::vector<double>& sample, double nullMean, double sigma,
           TestResult* out) {
    if (!out) return false;
    *out = TestResult{};
    if (sample.empty() || !allFinite(sample) || !std::isfinite(nullMean) ||
        !(sigma > 0.0) || !std::isfinite(sigma))
        return false;
    WelfordStats stats;
    for (double value : sample) stats.push(value);
    const double se = sigma / std::sqrt(static_cast<double>(sample.size()));
    if (!(se > 0.0)) return false;
    const double z = (stats.mean - nullMean) / se;
    if (!std::isfinite(z)) return false;
    TestResult result;
    result.ok = true;
    result.statistic = z;
    result.pValue = std::erfc(std::fabs(z) / kSqrt2);
    result.degreesOfFreedom = std::numeric_limits<double>::infinity();
    result.estimate = stats.mean;
    result.standardError = se;
    *out = result;
    return true;
}

bool oneSampleTTest(const std::vector<double>& sample, double nullMean,
                    TestResult* out) {
    if (!out) return false;
    *out = TestResult{};
    if (sample.size() < 2 || !allFinite(sample) || !std::isfinite(nullMean))
        return false;
    WelfordStats stats;
    for (double value : sample) stats.push(value);
    const double se = stats.sampleSd() / std::sqrt(static_cast<double>(sample.size()));
    if (!(se > 0.0)) return false;
    const double t = (stats.mean - nullMean) / se;
    const double df = static_cast<double>(sample.size() - 1);
    TestResult result;
    result.ok = true;
    result.statistic = t;
    result.pValue = std::min(1.0, 2.0 * studentTUpperTail(std::fabs(t), df));
    result.degreesOfFreedom = df;
    result.estimate = stats.mean;
    result.standardError = se;
    if (!finiteTestResult(result)) return false;
    *out = result;
    return true;
}

bool twoSampleTTest(const std::vector<double>& a, const std::vector<double>& b,
                    bool paired, TestResult* out) {
    if (!out) return false;
    *out = TestResult{};
    if (!allFinite(a) || !allFinite(b)) return false;
    if (paired) {
        if (a.size() != b.size() || a.size() < 2) return false;
        std::vector<double> difference(a.size());
        for (std::size_t i = 0; i < a.size(); ++i) difference[i] = a[i] - b[i];
        return oneSampleTTest(difference, 0.0, out);
    }
    if (a.size() < 2 || b.size() < 2) return false;
    WelfordStats sa, sb;
    for (double value : a) sa.push(value);
    for (double value : b) sb.push(value);
    const double va = sa.sampleVariance() / static_cast<double>(a.size());
    const double vb = sb.sampleVariance() / static_cast<double>(b.size());
    const double se = std::sqrt(va + vb);
    if (!(se > 0.0)) return false;
    const double t = (sa.mean - sb.mean) / se;
    const double numerator = (va + vb) * (va + vb);
    const double denominator =
        va * va / static_cast<double>(a.size() - 1) +
        vb * vb / static_cast<double>(b.size() - 1);
    const double df = denominator > 0.0 ? numerator / denominator : 0.0;
    if (!(df > 0.0)) return false;
    TestResult result;
    result.ok = true;
    result.statistic = t;
    result.pValue = std::min(1.0, 2.0 * studentTUpperTail(std::fabs(t), df));
    result.degreesOfFreedom = df;
    result.estimate = sa.mean - sb.mean;
    result.standardError = se;
    if (!finiteTestResult(result)) return false;
    *out = result;
    return true;
}

bool pooledTTest(const std::vector<double>& a, const std::vector<double>& b,
                 TestResult* out) {
    if (!out) return false;
    *out = TestResult{};
    if (a.size() < 2 || b.size() < 2 || !allFinite(a) || !allFinite(b))
        return false;
    WelfordStats sa, sb;
    for (double value : a) sa.push(value);
    for (double value : b) sb.push(value);
    const double df =
        static_cast<double>(a.size() + b.size() - 2);
    const double pooledVariance =
        (static_cast<double>(a.size() - 1) * sa.sampleVariance() +
         static_cast<double>(b.size() - 1) * sb.sampleVariance()) /
        df;
    if (!(pooledVariance > 0.0)) return false;
    const double se =
        std::sqrt(pooledVariance * (1.0 / static_cast<double>(a.size()) +
                                    1.0 / static_cast<double>(b.size())));
    if (!(se > 0.0)) return false;
    const double t = (sa.mean - sb.mean) / se;
    TestResult result;
    result.ok = true;
    result.statistic = t;
    result.pValue = std::min(1.0, 2.0 * studentTUpperTail(std::fabs(t), df));
    result.degreesOfFreedom = df;
    result.estimate = sa.mean - sb.mean;
    result.standardError = se;
    if (!finiteTestResult(result)) return false;
    *out = result;
    return true;
}

bool chiSquareGoodnessOfFit(const std::vector<double>& observed,
                            const std::vector<double>& expected,
                            TestResult* out) {
    if (!out) return false;
    *out = TestResult{};
    if (observed.empty() || observed.size() != expected.size() ||
        observed.size() < 2 || !allFinite(observed) || !allFinite(expected))
        return false;
    double statistic = 0.0;
    for (std::size_t i = 0; i < observed.size(); ++i) {
        if (!(expected[i] > 0.0) || observed[i] < 0.0) return false;
        const double diff = observed[i] - expected[i];
        statistic += diff * diff / expected[i];
    }
    const double df = static_cast<double>(observed.size() - 1);
    TestResult result;
    result.ok = true;
    result.statistic = statistic;
    result.pValue = chiSquareUpperTail(statistic, df);
    result.degreesOfFreedom = df;
    if (!finiteTestResult(result)) return false;
    *out = result;
    return true;
}

bool chiSquareIndependence(const std::vector<std::vector<double>>& table,
                           TestResult* out) {
    if (!out) return false;
    *out = TestResult{};
    if (table.size() < 2 || !allFiniteRows(table)) return false;
    const std::size_t rows = table.size();
    const std::size_t cols = table[0].size();
    if (cols < 2) return false;
    std::vector<double> rowTotals(rows, 0.0), colTotals(cols, 0.0);
    double total = 0.0;
    for (std::size_t i = 0; i < rows; ++i) {
        if (table[i].size() != cols) return false;
        for (std::size_t j = 0; j < cols; ++j) {
            if (table[i][j] < 0.0) return false;
            rowTotals[i] += table[i][j];
            colTotals[j] += table[i][j];
            total += table[i][j];
        }
    }
    if (!(total > 0.0)) return false;
    double statistic = 0.0;
    for (std::size_t i = 0; i < rows; ++i)
        for (std::size_t j = 0; j < cols; ++j) {
            const double expected = rowTotals[i] * colTotals[j] / total;
            if (!(expected > 0.0)) continue;
            const double diff = table[i][j] - expected;
            statistic += diff * diff / expected;
        }
    const double df = static_cast<double>((rows - 1) * (cols - 1));
    TestResult result;
    result.ok = true;
    result.statistic = statistic;
    result.pValue = chiSquareUpperTail(statistic, df);
    result.degreesOfFreedom = df;
    if (!finiteTestResult(result)) return false;
    *out = result;
    return true;
}

bool oneWayAnova(const std::vector<std::vector<double>>& groups,
                 TestResult* out) {
    if (!out) return false;
    *out = TestResult{};
    if (groups.size() < 2 || !allFiniteRows(groups)) return false;
    std::size_t totalCount = 0;
    double grandSum = 0.0;
    for (const auto& group : groups) {
        if (group.empty()) return false;
        totalCount += group.size();
        for (double value : group) grandSum += value;
    }
    if (totalCount <= groups.size()) return false;
    const double grandMean = grandSum / static_cast<double>(totalCount);
    double between = 0.0, within = 0.0;
    for (const auto& group : groups) {
        double sum = 0.0;
        for (double value : group) sum += value;
        const double mean = sum / static_cast<double>(group.size());
        between += static_cast<double>(group.size()) * (mean - grandMean) *
                   (mean - grandMean);
        for (double value : group) within += (value - mean) * (value - mean);
    }
    const double df1 = static_cast<double>(groups.size() - 1);
    const double df2 = static_cast<double>(totalCount - groups.size());
    if (!(within > 0.0) || !(df2 > 0.0) || !std::isfinite(within) ||
        !std::isfinite(between))
        return false;
    const double f = (between / df1) / (within / df2);
    TestResult result;
    result.ok = true;
    result.statistic = f;
    result.pValue = fUpperTail(f, df1, df2);
    result.degreesOfFreedom = df1;
    if (!finiteTestResult(result)) return false;
    *out = result;
    return true;
}

bool confidenceIntervalMean(const std::vector<double>& sample,
                            double confidence, double* lower, double* upper) {
    if (!lower || !upper) return false;
    *lower = 0.0;
    *upper = 0.0;
    if (sample.size() < 2 || !allFinite(sample) || !(confidence > 0.0) ||
        !(confidence < 1.0))
        return false;
    WelfordStats stats;
    for (double value : sample) stats.push(value);
    const double df = static_cast<double>(sample.size() - 1);
    const double critical = studentTQuantile(0.5 + confidence / 2.0, df);
    const double margin = critical * stats.sampleSd() /
                          std::sqrt(static_cast<double>(sample.size()));
    *lower = stats.mean - margin;
    *upper = stats.mean + margin;
    if (!std::isfinite(*lower) || !std::isfinite(*upper)) {
        *lower = 0.0;
        *upper = 0.0;
        return false;
    }
    return true;
}

bool confidenceIntervalMeanKnownSigma(const std::vector<double>& sample,
                                      double sigma, double confidence,
                                      double* lower, double* upper) {
    if (!lower || !upper) return false;
    *lower = 0.0;
    *upper = 0.0;
    if (sample.empty() || !allFinite(sample) || !(sigma > 0.0) ||
        !std::isfinite(sigma) || !(confidence > 0.0) ||
        !(confidence < 1.0))
        return false;
    WelfordStats stats;
    for (double value : sample) stats.push(value);
    const double critical = normalQuantile(0.5 + confidence / 2.0);
    const double margin =
        critical * sigma / std::sqrt(static_cast<double>(sample.size()));
    *lower = stats.mean - margin;
    *upper = stats.mean + margin;
    if (!std::isfinite(*lower) || !std::isfinite(*upper)) {
        *lower = 0.0;
        *upper = 0.0;
        return false;
    }
    return true;
}

bool confidenceIntervalProportion(int successes, int trials,
                                  double confidence,
                                  ProportionIntervalMethod method,
                                  double* lower, double* upper) {
    if (!lower || !upper) return false;
    *lower = 0.0;
    *upper = 0.0;
    if (trials <= 0 || successes < 0 || successes > trials ||
        !(confidence > 0.0) || !(confidence < 1.0))
        return false;
    const double n = static_cast<double>(trials);
    const double p = static_cast<double>(successes) / n;
    const double alpha = 1.0 - confidence;
    const double z = normalQuantile(1.0 - alpha / 2.0);
    switch (method) {
    case ProportionIntervalMethod::Wald: {
        const double margin = z * std::sqrt(p * (1.0 - p) / n);
        *lower = p - margin;
        *upper = p + margin;
        break;
    }
    case ProportionIntervalMethod::Wilson: {
        const double z2 = z * z;
        const double denominator = 1.0 + z2 / n;
        const double centre = (p + z2 / (2.0 * n)) / denominator;
        const double half =
            z * std::sqrt(p * (1.0 - p) / n + z2 / (4.0 * n * n)) /
            denominator;
        *lower = centre - half;
        *upper = centre + half;
        break;
    }
    case ProportionIntervalMethod::ClopperPearson: {
        *lower = successes == 0
                     ? 0.0
                     : betaQuantile(alpha / 2.0, static_cast<double>(successes),
                                    static_cast<double>(trials - successes + 1));
        *upper = successes == trials
                     ? 1.0
                     : betaQuantile(1.0 - alpha / 2.0,
                                    static_cast<double>(successes + 1),
                                    static_cast<double>(trials - successes));
        break;
    }
    }
    if (!std::isfinite(*lower) || !std::isfinite(*upper) || *lower > *upper) {
        *lower = 0.0;
        *upper = 0.0;
        return false;
    }
    return true;
}

bool confidenceIntervalVariance(const std::vector<double>& sample,
                                double confidence, double* lower,
                                double* upper) {
    if (!lower || !upper) return false;
    *lower = 0.0;
    *upper = 0.0;
    if (sample.size() < 2 || !allFinite(sample) || !(confidence > 0.0) ||
        !(confidence < 1.0))
        return false;
    WelfordStats stats;
    for (double value : sample) stats.push(value);
    const double df = static_cast<double>(sample.size() - 1);
    const double variance = stats.sampleVariance();
    const double alpha = 1.0 - confidence;
    const double lowerCritical = chiSquareQuantile(1.0 - alpha / 2.0, df);
    const double upperCritical = chiSquareQuantile(alpha / 2.0, df);
    if (!(lowerCritical > 0.0) || !(upperCritical > 0.0)) return false;
    *lower = df * variance / lowerCritical;
    *upper = df * variance / upperCritical;
    if (!std::isfinite(*lower) || !std::isfinite(*upper) || *lower > *upper) {
        *lower = 0.0;
        *upper = 0.0;
        return false;
    }
    return true;
}

bool confidenceIntervalMeanDifference(const std::vector<double>& a,
                                      const std::vector<double>& b,
                                      double confidence, double* lower,
                                      double* upper,
                                      double* degreesOfFreedom) {
    if (!lower || !upper) return false;
    *lower = 0.0;
    *upper = 0.0;
    if (degreesOfFreedom) *degreesOfFreedom = 0.0;
    if (a.size() < 2 || b.size() < 2 || !allFinite(a) || !allFinite(b) ||
        !(confidence > 0.0) || !(confidence < 1.0))
        return false;
    WelfordStats first;
    WelfordStats second;
    for (double value : a) first.push(value);
    for (double value : b) second.push(value);
    const double na = static_cast<double>(a.size());
    const double nb = static_cast<double>(b.size());
    const double va = first.sampleVariance() / na;
    const double vb = second.sampleVariance() / nb;
    const double difference = first.mean - second.mean;
    const double standardError = std::sqrt(va + vb);
    if (!std::isfinite(difference) || !std::isfinite(standardError))
        return false;
    if (standardError == 0.0) {
        *lower = difference;
        *upper = difference;
        return true;
    }
    const double denominator = va * va / (na - 1.0) + vb * vb / (nb - 1.0);
    if (!(denominator > 0.0)) return false;
    const double df = (va + vb) * (va + vb) / denominator;
    if (!(df > 0.0) || !std::isfinite(df)) return false;
    const double critical = studentTQuantile(0.5 + confidence / 2.0, df);
    const double margin = critical * standardError;
    *lower = difference - margin;
    *upper = difference + margin;
    if (!std::isfinite(*lower) || !std::isfinite(*upper) || *lower > *upper) {
        *lower = 0.0;
        *upper = 0.0;
        return false;
    }
    if (degreesOfFreedom) *degreesOfFreedom = df;
    return true;
}

// ---------------------------------------------------------------- Markov chains

bool analyzeMarkovChain(const std::vector<std::vector<Rational>>& transition,
                        MarkovChainResult* out) {
    try {
        if (!out) return false;
        // A failed analysis must not leave the previous chain's answer in the
        // caller's struct.
        *out = MarkovChainResult{};
        const std::size_t n = transition.size();
        if (n == 0) return false;
        for (const auto& row : transition) {
            if (row.size() != n) return false;
            Rational sum(0);
            for (const auto& value : row) {
                if (value.isNeg()) return false;
                sum = sum + value;
            }
            if (!sum.isOne()) return false;
        }
        out->ok = true;
        out->stochastic = true;
        out->stationary.clear();
        out->closedClasses.clear();

        std::vector<std::pair<int, int>> edges;
        for (std::size_t i = 0; i < n; ++i)
            for (std::size_t j = 0; j < n; ++j)
                if (!transition[i][j].isZero())
                    edges.push_back({static_cast<int>(i), static_cast<int>(j)});
        const auto components = discrete::stronglyConnectedComponents(
            static_cast<int>(n), edges);

        for (const auto& component : components) {
            std::vector<bool> inside(n, false);
            for (int v : component) inside[static_cast<std::size_t>(v)] = true;
            bool closed = true;
            for (int v : component)
                for (std::size_t to = 0; to < n; ++to)
                    if (!transition[static_cast<std::size_t>(v)][to].isZero() &&
                        !inside[to])
                        closed = false;
            if (!closed) continue;

            const std::size_t size = component.size();
            Matrix sub(size, std::vector<Rational>(size, Rational(0)));
            for (std::size_t i = 0; i < size; ++i)
                for (std::size_t j = 0; j < size; ++j)
                    sub[i][j] = transition[static_cast<std::size_t>(component[i])]
                                          [static_cast<std::size_t>(component[j])];
            Matrix system(size, std::vector<Rational>(size, Rational(0)));
            for (std::size_t i = 0; i < size; ++i)
                for (std::size_t j = 0; j < size; ++j) {
                    system[i][j] = sub[j][i];
                    if (i == j) system[i][j] = system[i][j] - Rational(1);
                }
            std::vector<std::vector<Rational>> basis;
            if (!nullspaceBasis(system, &basis) || basis.size() != 1) continue;
            std::vector<Rational> distribution = basis[0];
            Rational sum(0);
            for (const auto& value : distribution) sum = sum + value;
            if (sum.isZero()) continue;
            for (auto& value : distribution) value = value / sum;
            std::vector<Rational> full(n, Rational(0));
            bool nonnegative = true;
            for (std::size_t i = 0; i < size; ++i) {
                full[static_cast<std::size_t>(component[i])] = distribution[i];
                if (distribution[i].isNeg()) nonnegative = false;
            }
            if (!nonnegative) continue;

            // The period of a strongly connected class is the gcd of the
            // differences between edge lengths and shortest-path levels.
            std::vector<int> local(n, -1);
            for (std::size_t i = 0; i < size; ++i)
                local[static_cast<std::size_t>(component[i])] =
                    static_cast<int>(i);
            std::vector<int> distance(size, -1);
            std::queue<int> bfs;
            distance[0] = 0;
            bfs.push(0);
            while (!bfs.empty()) {
                const int u = bfs.front();
                bfs.pop();
                const int from = component[static_cast<std::size_t>(u)];
                for (std::size_t to = 0; to < n; ++to) {
                    if (transition[static_cast<std::size_t>(from)][to].isZero())
                        continue;
                    const int v = local[to];
                    if (v < 0 || distance[static_cast<std::size_t>(v)] >= 0)
                        continue;
                    distance[static_cast<std::size_t>(v)] =
                        distance[static_cast<std::size_t>(u)] + 1;
                    bfs.push(v);
                }
            }
            int period = 0;
            for (std::size_t u = 0; u < size; ++u) {
                const int from = component[u];
                for (std::size_t to = 0; to < n; ++to) {
                    if (transition[static_cast<std::size_t>(from)][to].isZero())
                        continue;
                    const int v = local[to];
                    if (v < 0 || distance[u] < 0 ||
                        distance[static_cast<std::size_t>(v)] < 0)
                        continue;
                    period = std::gcd(
                        period,
                        distance[u] + 1 - distance[static_cast<std::size_t>(v)]);
                }
            }
            if (period == 0) period = 1;
            out->stationary.push_back(std::move(full));
            out->closedClasses.push_back(component);
            out->periods.push_back(period);
        }
        out->unique = out->stationary.size() == 1;
        return out->ok;

    } catch (const std::exception&) {
        // Exact arithmetic is int64: a value that cannot be represented is
        // reported as unavailable instead of throwing across the C ABI.
        return false;
    }
}

bool markovPower(const std::vector<std::vector<Rational>>& transition,
                 int steps, std::vector<std::vector<Rational>>* out) {
    try {
        if (!out || steps < 0) return false;
        out->clear();
        const std::size_t n = transition.size();
        if (n == 0) return false;
        for (const auto& row : transition)
            if (row.size() != n) return false;
        Matrix result = identityMatrix(n);
        Matrix base = transition;
        int exponent = steps;
        while (exponent > 0) {
            if (exponent & 1) result = multiply(result, base);
            exponent >>= 1;
            if (exponent) base = multiply(base, base);
        }
        *out = std::move(result);
        return true;

    } catch (const std::exception&) {
        // Exact arithmetic is int64: a value that cannot be represented is
        // reported as unavailable instead of throwing across the C ABI.
        return false;
    }
}

bool markovAbsorption(const std::vector<std::vector<Rational>>& transition,
                      MarkovAbsorptionResult* out) {
    try {
        if (!out) return false;
        *out = MarkovAbsorptionResult{};
        MarkovChainResult chain;
        if (!analyzeMarkovChain(transition, &chain)) return false;
        const std::size_t n = transition.size();
        out->ok = true;
        out->absorbing = false;

        std::vector<bool> absorbingState(n, false);
        for (std::size_t i = 0; i < n; ++i) {
            bool selfOnly = transition[i][i].isOne();
            for (std::size_t j = 0; j < n && selfOnly; ++j)
                if (j != i && !transition[i][j].isZero()) selfOnly = false;
            absorbingState[i] = selfOnly;
            if (selfOnly) out->absorbingStates.push_back(static_cast<int>(i));
        }
        for (std::size_t i = 0; i < n; ++i)
            if (!absorbingState[i]) out->transientStates.push_back(static_cast<int>(i));

        // A chain is absorbing only when every closed class is a single
        // absorbing state; otherwise (I-Q) is singular.
        for (const auto& closed : chain.closedClasses) {
            if (closed.size() != 1 ||
                !absorbingState[static_cast<std::size_t>(closed[0])]) {
                return true;
            }
        }
        if (out->absorbingStates.empty() || out->transientStates.empty())
            return true;

        const std::size_t t = out->transientStates.size();
        const std::size_t a = out->absorbingStates.size();
        Matrix q(t, std::vector<Rational>(t, Rational(0)));
        Matrix r(t, std::vector<Rational>(a, Rational(0)));
        for (std::size_t i = 0; i < t; ++i)
            for (std::size_t j = 0; j < t; ++j)
                q[i][j] =
                    transition[static_cast<std::size_t>(out->transientStates[i])]
                              [static_cast<std::size_t>(out->transientStates[j])];
        for (std::size_t i = 0; i < t; ++i)
            for (std::size_t j = 0; j < a; ++j)
                r[i][j] =
                    transition[static_cast<std::size_t>(out->transientStates[i])]
                              [static_cast<std::size_t>(out->absorbingStates[j])];
        Matrix identity = identityMatrix(t);
        for (std::size_t i = 0; i < t; ++i)
            for (std::size_t j = 0; j < t; ++j)
                identity[i][j] = identity[i][j] - q[i][j];
        Matrix expected;
        if (!invertMatrix(identity, &expected)) return true;
        out->expectedVisits = expected;
        out->absorptionProbabilities = multiplyRect(expected, r);
        out->expectedSteps.assign(t, Rational(0));
        for (std::size_t i = 0; i < t; ++i)
            for (std::size_t j = 0; j < t; ++j)
                out->expectedSteps[i] =
                    out->expectedSteps[i] + expected[i][j];
        out->absorbing = true;
        return true;

    } catch (const std::exception&) {
        return false;
    }
}

// ---------------------------------------------------------------- symbolic

ode::Ex jacobianDeterminant(const std::vector<ode::Ex>& functions,
                            const std::vector<std::string>& variables) {
    const std::size_t n = functions.size();
    if (n == 0 || variables.size() != n || n > 6) return nullptr;
    std::vector<std::vector<ode::Ex>> jacobian(
        n, std::vector<ode::Ex>(n, nullptr));
    for (std::size_t i = 0; i < n; ++i)
        for (std::size_t j = 0; j < n; ++j)
            jacobian[i][j] = ode::diff(functions[i], variables[j]);

    std::function<ode::Ex(std::vector<std::vector<ode::Ex>>)> determinant =
        [&](std::vector<std::vector<ode::Ex>> matrix) -> ode::Ex {
        const std::size_t size = matrix.size();
        if (size == 1) return matrix[0][0];
        if (size == 2)
            return ode::Add(ode::Mul(matrix[0][0], matrix[1][1]),
                            ode::Mul(ode::Num(-1), ode::Mul(matrix[0][1], matrix[1][0])));
        ode::Ex sum = ode::Num(0);
        for (std::size_t col = 0; col < size; ++col) {
            if (!matrix[0][col]) continue;
            std::vector<std::vector<ode::Ex>> minor(
                size - 1, std::vector<ode::Ex>(size - 1, nullptr));
            for (std::size_t i = 1; i < size; ++i) {
                std::size_t target = 0;
                for (std::size_t j = 0; j < size; ++j) {
                    if (j == col) continue;
                    minor[i - 1][target++] = matrix[i][j];
                }
            }
            ode::Ex term = ode::Mul(matrix[0][col], determinant(minor));
            if (col % 2 == 1) term = ode::Mul(ode::Num(-1), term);
            sum = ode::Add(sum, term);
        }
        return sum;
    };
    return ode::simplify(determinant(std::move(jacobian)));
}

ode::Ex mgfFromPmf(const std::vector<Rational>& values,
                   const std::vector<Rational>& probabilities) {
    if (values.empty() || values.size() != probabilities.size()) return nullptr;
    Rational total(0);
    for (const Rational& p : probabilities) {
        if (!validProbability(p)) return nullptr;
        total = total + p;
    }
    // A moment generating function only exists for a probability mass
    // function; unnormalised weights would silently return the MGF of a
    // different law.
    if (!total.isOne()) return nullptr;
    const ode::Ex t = ode::Sym("t");
    std::vector<ode::Ex> terms;
    for (std::size_t i = 0; i < values.size(); ++i) {
        if (probabilities[i].isZero()) continue;
        terms.push_back(ode::Mul(ode::Num(probabilities[i]),
                                 ode::Fn("exp", {ode::Mul(t, ode::Num(values[i]))})));
    }
    return terms.empty() ? ode::Num(0) : ode::simplify(ode::Add(terms));
}

ode::Ex binomialMgf(int n, const Rational& p) {
    if (n < 0 || !validProbability(p)) return nullptr;
    // A large exponent makes the symbolic power unrepresentable; the exact
    // MGF is then unavailable rather than thrown at the caller.
    try {
        const ode::Ex t = ode::Sym("t");
        const ode::Ex base = ode::Add(ode::Num(Rational(1) - p),
                                      ode::Mul(ode::Num(p), ode::Fn("exp", {t})));
        return ode::simplify(ode::Pow(base, ode::Num(n)));
    } catch (const std::exception&) {
        return nullptr;
    }
}

#include "probability/joint.inc"
#include "probability/expectation.inc"

} // namespace probability
} // namespace infinit
