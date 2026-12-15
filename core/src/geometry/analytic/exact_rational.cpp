// Infinit Lab — linear-algebra, conic, quadric and least-squares geometry: exact_rational implementation.
// SPDX-License-Identifier: Apache-2.0

#include "geometry/analytic/internal.hpp"

namespace ode {

using namespace geometry_lin_detail;

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility push(hidden)
#endif

namespace geometry_lin_detail {

Rational rdet3(const RM3& A) {
    return A.m[0][0] * (A.m[1][1] * A.m[2][2] - A.m[1][2] * A.m[2][1]) -
           A.m[0][1] * (A.m[1][0] * A.m[2][2] - A.m[1][2] * A.m[2][0]) +
           A.m[0][2] * (A.m[1][0] * A.m[2][1] - A.m[1][1] * A.m[2][0]);
}

bool rinverse3(const RM3& A, RM3* inv) {
    const Rational det = rdet3(A);
    if (det.isZero()) return false;
    const Rational id = Rational(1) / det;
    inv->m[0][0] = (A.m[1][1] * A.m[2][2] - A.m[1][2] * A.m[2][1]) * id;
    inv->m[0][1] = (A.m[0][2] * A.m[2][1] - A.m[0][1] * A.m[2][2]) * id;
    inv->m[0][2] = (A.m[0][1] * A.m[1][2] - A.m[0][2] * A.m[1][1]) * id;
    inv->m[1][0] = (A.m[1][2] * A.m[2][0] - A.m[1][0] * A.m[2][2]) * id;
    inv->m[1][1] = (A.m[0][0] * A.m[2][2] - A.m[0][2] * A.m[2][0]) * id;
    inv->m[1][2] = (A.m[0][2] * A.m[1][0] - A.m[0][0] * A.m[1][2]) * id;
    inv->m[2][0] = (A.m[1][0] * A.m[2][1] - A.m[1][1] * A.m[2][0]) * id;
    inv->m[2][1] = (A.m[0][1] * A.m[2][0] - A.m[0][0] * A.m[2][1]) * id;
    inv->m[2][2] = (A.m[0][0] * A.m[1][1] - A.m[0][1] * A.m[1][0]) * id;
    return true;
}

void rmatvec(const RM3& A, const Rational v[3], Rational out[3]) {
    for (int i = 0; i < 3; ++i)
        out[i] = A.m[i][0] * v[0] + A.m[i][1] * v[1] + A.m[i][2] * v[2];
}

Rational rdot(const Rational a[3], const Rational b[3]) {
    return a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
}

void rcross(const Rational a[3], const Rational b[3], Rational out[3]) {
    out[0] = a[1] * b[2] - a[2] * b[1];
    out[1] = a[2] * b[0] - a[0] * b[2];
    out[2] = a[0] * b[1] - a[1] * b[0];
}

int signChanges(const std::vector<Rational>& c) {
    int changes = 0;
    int previous = 0;
    for (auto it = c.rbegin(); it != c.rend(); ++it) {
        const int s = ratSign(*it);
        if (s == 0) continue;
        if (previous != 0 && s != previous) ++changes;
        previous = s;
    }
    return changes;
}

void eigenSigns3(const RM3& A, int* positive, int* negative, int* zero) {
    const Rational trace = A.m[0][0] + A.m[1][1] + A.m[2][2];
    const Rational p1 =
        (A.m[0][0] * A.m[1][1] - A.m[0][1] * A.m[1][0]) +
        (A.m[0][0] * A.m[2][2] - A.m[0][2] * A.m[2][0]) +
        (A.m[1][1] * A.m[2][2] - A.m[1][2] * A.m[2][1]);
    const Rational p0 = -rdet3(A);
    const Rational p2 = -trace;
    std::vector<Rational> c{p0, p1, p2, Rational(1)};
    *positive = signChanges(c);
    std::vector<Rational> d{p0, -p1, p2, Rational(-1)};
    *negative = signChanges(d);
    *zero = 3 - *positive - *negative;
}

Rational evalPoly(const std::vector<Rational>& c, const Rational& x) {
    Rational v(0);
    for (const Rational& k : c) v = v * x + k;
    return v;
}

// Exact eigenvalues of a symmetric 3x3 with rational entries.  Rational roots
// are removed with synthetic division (multiplicity included); the remaining
// quadratic is solved exactly.  False means an irrational cubic.
bool exactEigen3(const RM3& A, std::vector<Ex>* out) {
    const Rational trace = A.m[0][0] + A.m[1][1] + A.m[2][2];
    const Rational p1 =
        (A.m[0][0] * A.m[1][1] - A.m[0][1] * A.m[1][0]) +
        (A.m[0][0] * A.m[2][2] - A.m[0][2] * A.m[2][0]) +
        (A.m[1][1] * A.m[2][2] - A.m[1][2] * A.m[2][1]);
    const Rational det = rdet3(A);
    std::vector<Rational> c{Rational(1), -trace, p1, -det};
    const Ex lam = Sym("lambda");
    const Ex poly = Add({Pow(lam, Num(3)), Mul(Num(-trace), Pow(lam, Num(2))),
                         Mul(Num(p1), lam), Num(-det)});
    out->clear();
    for (const Ex& e : solvePoly(poly, "lambda", 3)) {
        Rational v;
        if (!rationalOf(e, &v)) continue;
        while (c.size() > 1 && evalPoly(c, v).isZero()) {
            std::vector<Rational> q(c.size() - 1);
            q[0] = c[0];
            for (size_t i = 1; i + 1 < c.size(); ++i)
                q[i] = c[i] + v * q[i - 1];
            c.swap(q);
            out->push_back(Num(v));
        }
    }
    if (c.size() == 3) {
        for (const Ex& e : solveQuadraticExact(c[0], c[1], c[2]))
            out->push_back(e);
    } else if (c.size() == 2 && !c[0].isZero()) {
        out->push_back(Num(-c[1] / c[0]));
    }
    return out->size() == 3;
}

// Numeric presentation fallback for a symmetric 3x3 (never decides a class).
std::vector<double> numericEigen3d(const double m[3][3]) {
    const double p1 = m[0][1] * m[0][1] + m[0][2] * m[0][2] +
                      m[1][2] * m[1][2];
    if (p1 == 0.0) return {m[0][0], m[1][1], m[2][2]};
    const double q = (m[0][0] + m[1][1] + m[2][2]) / 3.0;
    const double p2 = (m[0][0] - q) * (m[0][0] - q) +
                      (m[1][1] - q) * (m[1][1] - q) +
                      (m[2][2] - q) * (m[2][2] - q) + 2.0 * p1;
    const double p = std::sqrt(p2 / 6.0);
    if (p == 0.0) return {q, q, q};
    double b00 = (m[0][0] - q) / p;
    double b11 = (m[1][1] - q) / p;
    double b22 = (m[2][2] - q) / p;
    double b01 = m[0][1] / p;
    double b02 = m[0][2] / p;
    double b12 = m[1][2] / p;
    const double detB =
        b00 * (b11 * b22 - b12 * b12) - b01 * (b01 * b22 - b12 * b02) +
        b02 * (b01 * b12 - b11 * b02);
    const double r = std::max(-1.0, std::min(1.0, detB / 2.0));
    const double phi = std::acos(r) / 3.0;
    const double e1 = q + 2.0 * p * std::cos(phi);
    const double e3 = q + 2.0 * p * std::cos(phi + 2.0 * geom::kPi / 3.0);
    const double e2 = 3.0 * q - e1 - e3;
    std::vector<double> v{e1, e2, e3};
    std::sort(v.begin(), v.end());
    return v;
}

std::vector<double> numericEigen3(const RM3& A) {
    double m[3][3];
    for (int i = 0; i < 3; ++i)
        for (int j = 0; j < 3; ++j) m[i][j] = A.m[i][j].toDouble();
    return numericEigen3d(m);
}

std::string quadricClass(const RM3& A, const Rational b[3],
                         const Rational c, int positive, int negative,
                         int zero, Rational* rOut) {
    const int n = 3 - zero;
    if (n == 3) {
        RM3 inv;
        rinverse3(A, &inv);
        Rational x[3];
        rmatvec(inv, b, x);
        const Rational r = rdot(b, x) / Rational(4) - c;
        *rOut = r;
        const int s = ratSign(r);
        if (positive == 3)
            return s > 0 ? "ellipsoid" : (s < 0 ? "no solution" : "point");
        if (positive == 2)
            return s > 0 ? "hyperboloid of one sheet"
                         : (s < 0 ? "hyperboloid of two sheets"
                                  : "elliptic cone");
        if (positive == 1)
            return s > 0 ? "hyperboloid of two sheets"
                         : (s < 0 ? "hyperboloid of one sheet"
                                  : "elliptic cone");
        // All eigenvalues negative: multiply the equation by -1 and read the
        // positive-definite table, so r < 0 is an ellipsoid (Table 1).
        return s < 0 ? "ellipsoid" : (s > 0 ? "no solution" : "point");
    }
    if (n == 2) {
        Rational rows[3][3];
        for (int i = 0; i < 3; ++i)
            for (int j = 0; j < 3; ++j) rows[i][j] = A.m[i][j];
        Rational w1[3];
        Rational w2[3];
        bool row0 = rows[0][0].isZero() && rows[0][1].isZero() &&
                    rows[0][2].isZero();
        bool row1 = rows[1][0].isZero() && rows[1][1].isZero() &&
                    rows[1][2].isZero();
        if (!row0) {
            for (int j = 0; j < 3; ++j) w1[j] = rows[0][j];
            Rational cross[3];
            rcross(rows[0], rows[1], cross);
            const bool parallel = cross[0].isZero() && cross[1].isZero() &&
                                  cross[2].isZero();
            const Rational* second = parallel ? rows[2] : rows[1];
            for (int j = 0; j < 3; ++j) w2[j] = second[j];
        } else {
            (void)row1;
            for (int j = 0; j < 3; ++j) w1[j] = rows[1][j];
            for (int j = 0; j < 3; ++j) w2[j] = rows[2][j];
        }
        Rational w0[3];
        rcross(w1, w2, w0);
        const Rational d0 = rdot(w0, b);
        if (!d0.isZero()) {
            return positive == negative ? "hyperbolic paraboloid"
                                        : "elliptic paraboloid";
        }
        Rational w2b[3];
        rcross(w0, w1, w2b);
        Rational Aw1[3], Aw2[3];
        rmatvec(A, w1, Aw1);
        rmatvec(A, w2b, Aw2);
        const Rational E11 = rdot(w1, Aw1);
        const Rational E12 = rdot(w1, Aw2);
        const Rational E22 = rdot(w2b, Aw2);
        const Rational detE = E11 * E22 - E12 * E12;
        if (detE.isZero()) return "no solution";
        const Rational f1 = rdot(w1, b);
        const Rational f2 = rdot(w2b, b);
        const Rational k1 = (f1 * E22 - E12 * f2) / detE;
        const Rational k2 = (E11 * f2 - E12 * f1) / detE;
        const Rational r = (f1 * k1 + f2 * k2) / Rational(4) - c;
        *rOut = r;
        const int s = ratSign(r);
        // Table 2, d0 = 0.  Two positive or two negative eigenvalues give an
        // elliptic cylinder (or a line / nothing); one of each gives a
        // hyperbolic cylinder (or two planes).
        if (positive == 2)
            return s > 0 ? "elliptic cylinder"
                         : (s < 0 ? "no solution" : "line");
        if (negative == 2)
            return s < 0 ? "elliptic cylinder"
                         : (s > 0 ? "no solution" : "line");
        return s != 0 ? "hyperbolic cylinder" : "two planes";
    }
    if (n == 1) {
        Rational w2[3];
        bool found = false;
        for (int i = 0; i < 3 && !found; ++i) {
            if (!(A.m[i][0].isZero() && A.m[i][1].isZero() &&
                  A.m[i][2].isZero())) {
                for (int j = 0; j < 3; ++j) w2[j] = A.m[i][j];
                found = true;
            }
        }
        if (!found) return "plane";
        Rational w0[3];
        // Either branch is perpendicular to w2; the comparison only keeps the
        // chosen vector away from zero.
        if (std::fabs(w2[0].toDouble()) > std::fabs(w2[1].toDouble())) {
            w0[0] = -w2[2];
            w0[1] = Rational(0);
            w0[2] = w2[0];
        } else {
            w0[0] = Rational(0);
            w0[1] = w2[2];
            w0[2] = -w2[1];
        }
        Rational w1[3];
        rcross(w2, w0, w1);
        const Rational d0 = rdot(w0, b);
        const Rational d1 = rdot(w1, b);
        if (!d0.isZero() || !d1.isZero()) return "parabolic cylinder";
        Rational Aw2[3];
        rmatvec(A, w2, Aw2);
        const Rational e2 = rdot(w2, Aw2);
        const Rational d2 = rdot(w2, b);
        if (e2.isZero()) return "parabolic cylinder";
        const Rational r = d2 * d2 / (Rational(4) * e2) - c;
        *rOut = r;
        const int s = ratSign(r);
        if (positive == 1)
            return s > 0 ? "two planes" : (s < 0 ? "no solution" : "one plane");
        return s < 0 ? "two planes" : (s > 0 ? "no solution" : "one plane");
    }
    if (b[0].isZero() && b[1].isZero() && b[2].isZero())
        return c.isZero() ? "all points" : "no solution";
    return "plane";
}

} // namespace geometry_lin_detail

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility pop
#endif

} // namespace ode
