// infinit — stronger algebraic simplification.
// SPDX-License-Identifier: Apache-2.0
//
// The canonical builder already folds like terms and cancels identical
// factors, but it cannot see through an expansion: (x²−1)/(x−1) stays as it is
// because the numerator never becomes (x+1)(x−1).  This pass adds the missing
// work: quotient laws, a polynomial normal form, a real polynomial GCD, and a
// final presentation pass that expands polynomials into descending degree, so
// rational expressions reach their shortest form instead of stopping one or two
// steps early.
#include "foundation/expression/expr.hpp"
#include "foundation/expression/poly.hpp"
#include "foundation/numeric/numeric.hpp"

#include <algorithm>
#include <cmath>
#include <functional>
#include <limits>
#include <map>
#include <numeric>
#include <vector>

namespace ode {
namespace {

static bool checkedLcm(long long a, long long b, long long& out) {
    if (a == 0 || b == 0) {
        out = 0;
        return true;
    }
    if (a == std::numeric_limits<long long>::min() ||
        b == std::numeric_limits<long long>::min())
        return false;
    if (a < 0) a = -a;
    if (b < 0) b = -b;
    const long long g = std::gcd(a, b);
    const long long q = a / g;
    if (q > std::numeric_limits<long long>::max() / b) return false;
    out = q * b;
    return true;
}

Rational ratGcd(Rational a, Rational b) {
    a = a.abs(); b = b.abs();
    if (a.isZero()) return b;
    if (b.isZero()) return a;
    const long long n = std::gcd(a.n, b.n);
    long long d = 0;
    if (!checkedLcm(a.d, b.d, d) || d <= 0) return Rational(1, 1);
    return Rational(n, d);
}

size_t nodeCount(const Ex& a) {
    if (!a) return 0;
    size_t s = 1;
    for (auto& x : a->args) s += nodeCount(x);
    return s;
}

int depthOf(const Ex& a) {
    if (!a || a->args.empty()) return 0;
    int d = 0;
    for (auto& x : a->args) d = std::max(d, depthOf(x));
    return d + 1;
}

// Two forms with the same number of nodes are not equally readable: a nested
// fraction such as 1/(1/x + 1) hides a fraction inside a fraction, while
// x/(x+1) shows it once.  Penalising fractions that sit inside another
// fraction picks the flat form.
size_t fractionDepth(const Ex& a, int level) {
    if (!a) return 0;
    bool frac = a->isPow() && a->args[1]->isNum() && a->args[1]->num.isNeg();
    size_t s = (frac && level >= 1) ? 1 : 0;
    int next = level + (frac ? 1 : 0);
    for (auto& c : a->args) s += fractionDepth(c, next);
    return s;
}

// A division inside a division costs more than its node count suggests:
// the reader has to invert twice.  Four nodes of budget is enough to
// clear a nested denominator, never enough to expand a polynomial.
size_t readability(const Ex& a) { return nodeCount(a) + 4 * fractionDepth(a, 0); }

// True when the expression contains a reciprocal power, i.e. it is a fraction
// somewhere in the tree.
bool hasDivision(const Ex& a) {
    if (!a) return false;
    if (a->isPow() && a->args[1]->isNum() && a->args[1]->num.isNeg()) return true;
    for (auto& c : a->args)
        if (hasDivision(c)) return true;
    return false;
}

// ---------------------------------------------------------------- fractions

// (p/q)^n  ->  p^n · q^(−n)  for integer n.  Growing the tree here is fine:
// the denominator/numerator cancel that follows usually shrinks it a lot more.
Ex flattenQuotientPowers(const Ex& a) {
    if (!a) return a;
    if (a->isPow()) {
        Ex base = flattenQuotientPowers(a->args[0]);
        Ex e = a->args[1];
        if (e->isNum() && e->num.isInt()) {
            Ex num = base, den = Num(1);
            if (base->isMul()) {
                std::vector<Ex> pos, neg;
                for (auto& f : base->args) {
                    if (f->isPow() && f->args[1]->isNum() && f->args[1]->num.isNeg())
                        neg.push_back(Pow(f->args[0], Num(-f->args[1]->num)));
                    else
                        pos.push_back(f);
                }
                if (!neg.empty()) {
                    num = pos.empty() ? Num(1) : Mul(pos);
                    den = neg.size() == 1 ? neg[0] : Mul(neg);
                }
            }
            if (!den->isOne() || (base->isPow() && base->args[1]->isNum() &&
                                  base->args[1]->num.isNeg())) {
                if (den->isOne()) {
                    num = Num(1);
                    den = Pow(base->args[0], Num(-base->args[1]->num));
                }
                long long n = e->num.n;
                Ex pn = Pow(num, Num(n < 0 ? -n : n));
                Ex pd = Pow(den, Num(n < 0 ? -n : n));
                return n < 0 ? Mul(pd, Pow(pn, Num(-1))) : Mul(pn, Pow(pd, Num(-1)));
            }
        }
        return Pow(base, e);
    }
    if (a->isMul()) {
        std::vector<Ex> v;
        for (auto& f : a->args) v.push_back(flattenQuotientPowers(f));
        return Mul(v);
    }
    if (a->isAdd()) {
        std::vector<Ex> v;
        for (auto& t : a->args) v.push_back(flattenQuotientPowers(t));
        return Add(v);
    }
    if (a->isFunc()) {
        std::vector<Ex> v;
        for (auto& f : a->args) v.push_back(flattenQuotientPowers(f));
        return Fn(a->name, v);
    }
    return a;
}

// Split a product-like expression into numerator and denominator (positive
// exponents only).  Negative powers that are not integers stay in the
// numerator, so they never take part in a polynomial cancellation.
bool splitFraction(const Ex& a, Ex& num, Ex& den) {
    num = Num(1);
    den = Num(1);
    std::vector<Ex> pos, neg;
    auto push = [&](const Ex& f) {
        if (f->isPow() && f->args[1]->isNum() && f->args[1]->num.isInt() &&
            f->args[1]->num.isNeg()) {
            neg.push_back(Pow(f->args[0], Num(-f->args[1]->num)));
            return;
        }
        if (f->isNum() && f->num.d != 1) {
            pos.push_back(Num(Rational(f->num.n, 1)));
            neg.push_back(Num(Rational(f->num.d, 1)));
            return;
        }
        pos.push_back(f);
    };
    if (a->isMul()) {
        for (auto& f : a->args) push(f);
    } else {
        push(a);
    }
    if (pos.empty()) num = Num(1);
    else num = pos.size() == 1 ? pos[0] : Mul(pos);
    if (neg.empty()) den = Num(1);
    else den = neg.size() == 1 ? neg[0] : Mul(neg);
    return !den->isOne();
}

// ---------------------------------------------------------------- polynomials

// Numeric content of an expanded polynomial: gcd of the numeric factors of
// every term.
Rational numericContent(const Ex& e) {
    Rational g(0);
    std::function<void(const Ex&)> scan = [&](const Ex& t) {
        Rational c(1);
        if (t->isNum()) c = t->num;
        else if (t->isMul()) {
            for (auto& f : t->args) {
                if (f->isNum()) { c = c * f->num; break; }
            }
        }
        g = g.isZero() ? c.abs() : ratGcd(g, c);
    };
    if (e->isAdd()) {
        for (auto& t : e->args) scan(t);
    } else {
        scan(e);
    }
    return g.isZero() ? Rational(1) : g;
}

// a / b where both are expressions in a field of rational functions; accepted
// only when b·(a/b) collapses back to a.
bool divideExact(const Ex& a, const Ex& b, Ex& out) {
    if (!b || b->isZero()) return false;
    try {
        Ex q = simplify(Mul(a, Pow(b, Num(-1))));
        Ex back = expand(Mul(q, b));
        Ex diff = simplify(Add(expand(a), Mul(Num(-1), back)));
        if (!diff->isZero()) return false;
        out = q;
        return true;
    } catch (...) {
        return false;
    }
}

// True when an expression collapses to zero after expansion.  Long division
// leaves remainders such as -(-2y-1)(-2y+1) + 4y^2 - 1 that are zero but not
// in normal form, so a bare structural test is not enough.
bool isZeroPoly(const Ex& e) {
    try {
        return simplify(expand(e))->isZero();
    } catch (...) {
        return false;
    }
}

// Long division in one variable, with expressions in the other variables as
// coefficients.  Returns false when the division is not exact.
bool dividePolyVar(const Ex& A, const Ex& B, const std::string& v, Ex& out) {
    std::vector<Ex> a, b;
    if (!polyCoeffs(expand(A), v, a)) return false;
    if (!polyCoeffs(expand(B), v, b)) return false;
    if (b.empty() || b.back()->isZero()) return false;
    long long db = (long long)b.size() - 1;
    if ((long long)a.size() - 1 < db) return false;
    std::vector<Ex> r = a;
    std::vector<Ex> q(r.size(), Num(0));
    for (int guard = 0; guard < 400; ++guard) {
        while (r.size() > 1 && r.back()->isZero()) r.pop_back();
        // A zero remainder means the division is over. Without this, dividing
        // by a constant would keep producing a zero quotient term that
        // overwrites the real constant coefficient.
        if (r.size() == 1 && isZeroPoly(r[0])) break;
        long long dr = (long long)r.size() - 1;
        if (dr < db) break;
        long long shift = dr - db;
        Ex c;
        if (!divideExact(r.back(), b.back(), c)) return false;
        // A leading coefficient can cancel only after expansion, so the exact
        // quotient comes out zero even though the coefficient is not
        // structurally zero.  Drop that degree and retry instead of looping:
        // another pass at the same power would overwrite the coefficient the
        // quotient already holds with zero and silently lose a term.
        if (c->isZero()) {
            if (r.size() <= 1) break;
            r.pop_back();
            continue;
        }
        q[(size_t)shift] = Add(q[(size_t)shift], c);
        std::vector<Ex> next(r.size(), Num(0));
        for (size_t i = 0; i < r.size(); ++i) {
            Ex sub = Num(0);
            if ((long long)i >= shift && (size_t)(i - shift) < b.size())
                sub = Mul(c, b[i - shift]);
            next[i] = simplify(Add(r[i], Mul(Num(-1), sub)));
        }
        r.swap(next);
    }
    while (r.size() > 1 && r.back()->isZero()) r.pop_back();
    if (!(r.size() == 1 && isZeroPoly(r[0]))) return false;
    Ex Q = Num(0);
    for (size_t i = 0; i < q.size(); ++i) {
        if (q[i]->isZero()) continue;
        Q = Add(Q, Mul(q[i], Pow(Sym(v), Num((long long)i))));
    }
    out = simplify(Q);
    return true;
}

bool isPolynomialIn(const Ex& e, const std::string& v) {
    std::vector<Ex> c;
    return polyCoeffs(expand(e), v, c);
}

// A denominator whose leading coefficient is negative reads better with the
// sign moved in front: (x+1)/(-x+1) becomes (x+1)/(1-x).
bool negativeLead(const Ex& poly, const std::string& v) {
    std::vector<Ex> c;
    if (!polyCoeffs(poly, v, c) || c.empty()) return false;
    Rational q(1);
    auto lead = [&](const Ex& e, Rational& out) {
        if (e->isNum()) { out = e->num; return true; }
        if (e->isMul()) {
            for (auto& f : e->args)
                if (f->isNum()) { out = f->num; return true; }
        }
        return false;
    };
    if (!lead(c.back(), q)) return false;
    return q.isNeg();
}

// Cancel the common polynomial factor of num and den.  Univariate inputs use
// the exact Euclidean algorithm; for several variables the denominator (or the
// numerator) is tried as a divisor, which is the shape almost every textbook
// rational expression takes.
bool cancelPolynomialFactor(const Ex& numIn, const Ex& denIn, Ex& numOut, Ex& denOut) {
    Ex N = expand(numIn), D = expand(denIn);
    if (nodeCount(N) > 3000 || nodeCount(D) > 3000) return false;
    // Everything cancels: a numerator that expands to zero owns the answer.
    if (N->isZero()) {
        numOut = Num(0);
        denOut = Num(1);
        return !denIn->isOne();
    }
    bool changed = false;

    // Numeric content first: (2x+2)/(2x−2) → (x+1)/(x−1).
    Rational cn = numericContent(N), cd = numericContent(D);
    if (!cn.isOne() || !cd.isOne()) {
        Rational g = ratGcd(cn, cd);
        if (!g.isOne() && !g.isZero()) {
            N = simplify(Mul(N, Pow(Num(g), Num(-1))));
            D = simplify(Mul(D, Pow(Num(g), Num(-1))));
            changed = true;
        }
    }

    std::vector<std::string> sn, sd;
    collectSymbols(N, sn);
    collectSymbols(D, sd);
    for (auto& s : sn)
        if (std::find(sd.begin(), sd.end(), s) == sd.end()) sd.push_back(s);

    // One variable only: exact GCD over Q.
    if (sd.size() == 1 && sd[0] != "dx" && sd[0] != "dy") {
        Poly pn, pd;
        if (toPoly(N, sd[0], pn) && toPoly(D, sd[0], pd) && !pn.isZero() && !pd.isZero()) {
            Poly g = polyGcd(pn, pd);
            if (g.deg() >= 1 || (!g.isZero() && g.c.size() == 1 && !g.c[0].isOne())) {
                Poly qn, rn, qd, rd;
                polyDivMod(pn, g, qn, rn);
                polyDivMod(pd, g, qd, rd);
                if (rn.isZero() && rd.isZero()) {
                    N = polyToExpr(qn, sd[0]);
                    D = polyToExpr(qd, sd[0]);
                    changed = true;
                }
            }
        }
    } else if (sd.size() > 1) {
        for (auto& v : sd) {
            if (v == "dx" || v == "dy") continue;
            if (!isPolynomialIn(N, v) || !isPolynomialIn(D, v)) continue;
            Ex q;
            if (dividePolyVar(N, D, v, q) && !q->isZero()) {
                N = q;
                D = Num(1);
                changed = true;
                break;
            }
            if (dividePolyVar(D, N, v, q) && !q->isZero()) {
                D = q;
                N = Num(1);
                changed = true;
                break;
            }
        }
    }

    if (!changed && D->isOne()) return false;
    // Move a negative leading sign out of the denominator.
    if (!D->isOne()) {
        std::vector<std::string> dv;
        collectSymbols(D, dv);
        if (dv.size() != 1) dv.clear();
        for (auto& v : dv) {
            if (v == "dx" || v == "dy") continue;
            if (!negativeLead(D, v)) continue;
            N = simplify(Mul(Num(-1), N));
            D = simplify(Mul(Num(-1), D));
            break;
        }
    }
    numOut = N;
    denOut = D;
    return true;
}

// ---------------------------------------------------------------- exp / log

bool isLogOf(const Ex& t, Ex& arg) {
    if (t->isFunc("ln") && t->args.size() == 1) { arg = t->args[0]; return true; }
    if (t->isMul()) {
        for (auto& f : t->args) {
            if (f->isFunc("ln") && f->args.size() == 1) { arg = f->args[0]; return true; }
        }
    }
    return false;
}

// A quotient may carry a numeric factor on either side:
// `ln(64)/(3*ln(2))` is `ln(64)/ln(2) / 3`.  Keep the factor so the rule divides
// by it instead of silently dropping it.
bool splitLogTerm(const Ex& t, Rational& coeff, Ex& arg) {
    coeff = Rational(1);
    if (t->isFunc("ln") && t->args.size() == 1) {
        arg = t->args[0];
        return true;
    }
    if (!t->isMul()) return false;
    bool found = false;
    for (auto& f : t->args) {
        if (!found && f->isFunc("ln") && f->args.size() == 1) {
            arg = f->args[0];
            found = true;
            continue;
        }
        if (!f->isNum()) return false;
        coeff = coeff * f->num;
    }
    return found;
}

// ln(a)/ln(b) is an integer when a is b raised to that power: log(8, 2) = 3.
// The symbolic case only fires when the numerator is an explicit power of the
// denominator, so no domain assumption is invented.
Ex logQuotient(const Ex& a) {
    Ex num, den;
    if (!splitFraction(a, num, den)) return a;
    Rational cn(1), cd(1);
    Ex na, nb;
    if (!splitLogTerm(num, cn, na) || !splitLogTerm(den, cd, nb)) return a;
    if (!na || !nb || cd.isZero()) return a;
    auto scale = [&](long long power) {
        return Num(cn * Rational(power) / cd);
    };
    if (na->isNum() && nb->isNum() && !na->num.isNeg() && !nb->num.isNeg() &&
        !nb->num.isZero() && nb->num.toDouble() != 1.0) {
        const double q = std::log((double)na->num.toDouble()) /
                         std::log((double)nb->num.toDouble());
        const double rounded = std::round(q);
        if (std::abs(q - rounded) < 1e-12 && std::abs(rounded) < 1e6)
            return scale((long long)rounded);
    }
    if (na->isPow() && na->args.size() == 2 && na->args[1]->isNum() &&
        na->args[1]->num.isInt() && equals(na->args[0], nb)) {
        return scale(na->args[1]->num.n);
    }
    return a;
}

// The quotient may sit inside a sum (`ln(8)/ln(2) - 1`), so the rule is
// applied to every node, not just the root.
Ex applyLogQuotients(const Ex& a) {
    if (!a) return a;
    Ex mapped = a;
    if (a->isAdd()) {
        std::vector<Ex> v;
        for (auto& t : a->args) v.push_back(applyLogQuotients(t));
        mapped = Add(v);
    } else if (a->isMul()) {
        std::vector<Ex> v;
        for (auto& t : a->args) v.push_back(applyLogQuotients(t));
        mapped = Mul(v);
    } else if (a->isPow() && a->args.size() == 2) {
        mapped = Pow(applyLogQuotients(a->args[0]), applyLogQuotients(a->args[1]));
    } else if (a->isFunc()) {
        std::vector<Ex> v;
        for (auto& t : a->args) v.push_back(applyLogQuotients(t));
        mapped = Fn(a->name, v);
    }
    return logQuotient(mapped);
}

// exp(c·ln u) = u^c and exp(ln u) = u.  A sum inside exp is split over a
// product so the log terms can meet their exponential.
Ex expLogRules(const Ex& a) {
    if (a->isFunc()) {
        std::vector<Ex> v;
        for (auto& f : a->args) v.push_back(expLogRules(f));
        if (a->name == "exp" && v.size() == 1) {
            Ex arg = v[0];
            if (arg->isZero()) return Num(1);
            if (arg->isFunc("ln") && arg->args.size() == 1) return arg->args[0];
            if (arg->isAdd()) {
                std::vector<Ex> out;
                Ex rest = Num(0);
                bool anyLog = false;
                for (auto& t : arg->args) {
                    Ex logArg;
                    if (!isLogOf(t, logArg)) { rest = Add(rest, t); continue; }
                    Ex coeff = Num(1);
                    if (t->isMul()) {
                        coeff = Num(1);
                        for (auto& f : t->args) {
                            if (!f->isFunc("ln") && f->isNum()) coeff = Mul(coeff, f);
                        }
                    }
                    anyLog = true;
                    Ex pow = coeff->isOne() ? logArg
                                            : simplify(Pow(logArg, coeff));
                    out.push_back(expLogRules(pow));
                }
                if (anyLog) {
                    if (!rest->isZero()) out.push_back(Fn("exp", {rest}));
                    if (out.empty()) return Num(1);
                    return out.size() == 1 ? out[0] : Mul(out);
                }
            }
            return Fn("exp", {arg});
        }
        if (a->name == "ln" && v.size() == 1) {
            Ex arg = v[0];
            if (arg->isOne()) return Num(0);
            if (arg->isSym("e")) return Num(1);
            if (arg->isFunc("exp") && arg->args.size() == 1) return arg->args[0];
            return Fn("ln", {arg});
        }
        return Fn(a->name, v);
    }
    if (a->isAdd()) {
        std::vector<Ex> v;
        for (auto& t : a->args) v.push_back(expLogRules(t));
        return Add(v);
    }
    if (a->isMul()) {
        std::vector<Ex> v;
        for (auto& f : a->args) v.push_back(expLogRules(f));
        return Mul(v);
    }
    if (a->isPow()) return Pow(expLogRules(a->args[0]), expLogRules(a->args[1]));
    return a;
}

// ---------------------------------------------------------------- complex algebra

bool containsImagUnit(const Ex& a) {
    if (!a) return false;
    if (a->isSym("i")) return true;
    for (const auto& c : a->args)
        if (containsImagUnit(c)) return true;
    return false;
}

Ex piRational(long long n, long long d) {
    if (n == 0) return Num(0);
    return Mul(Num(Rational(n, d)), Sym("pi"));
}

static bool piRationalCoeff(const Ex& arg, Rational& q) {
    if (!arg) return false;
    if (arg->isSym("pi")) { q = Rational(1); return true; }
    if (!arg->isMul()) return false;
    Rational coefficient(1);
    int piCount = 0;
    for (const auto& factor : arg->args) {
        if (factor->isNum()) coefficient = coefficient * factor->num;
        else if (factor->isSym("pi")) ++piCount;
        else return false;
    }
    if (piCount != 1) return false;
    q = coefficient;
    return true;
}

// Exact sin/cos at the special rational multiples of pi that produce
// radicals.  Keeps complex rewrites such as polar(r, theta) and Euler's
// formula fully evaluated even when the trig-Fu pipeline is not invoked.
static Ex specialSinCosValue(const std::string& name, const Ex& arg) {
    Rational q;
    if (!piRationalCoeff(arg, q)) return nullptr;
    // Reduce modulo 2.
    if (q.d <= 0) return nullptr;
    q = Rational(q.n % (2 * q.d), q.d);
    if (q.n < 0) q = Rational(q.n + 2 * q.d, q.d);
    const Rational zero(0), half(1, 2), one(1), threeHalves(3, 2), two(2);
    const Rational sixth(1, 6), quarter(1, 4), third(1, 3);
    const Rational eighth(1, 8), eighth3(3, 8), twelfth(1, 12), twelfth5(5, 12);
    Rational ref;
    int sinSign = 1, cosSign = 1;
    if (q < half) ref = q;
    else if (q < one) { ref = one - q; cosSign = -1; }
    else if (q < threeHalves) { ref = q - one; sinSign = -1; cosSign = -1; }
    else { ref = two - q; sinSign = -1; }
    Ex sinV, cosV;
    auto sqrtRatio = [](long long n, long long d) {
        return Mul(Num(Rational(1, d)), Pow(Num(n), Num(Rational(1, 2))));
    };
    auto root = [](long long n) {
        return Pow(Num(n), Num(Rational(1, 2)));
    };
    if (ref.isZero()) {
        sinV = Num(0);
        cosV = Num(1);
    } else if (ref == sixth) {
        sinV = Num(Rational(1, 2));
        cosV = sqrtRatio(3, 2);
    } else if (ref == quarter) {
        sinV = sqrtRatio(2, 2);
        cosV = sqrtRatio(2, 2);
    } else if (ref == third) {
        sinV = sqrtRatio(3, 2);
        cosV = Num(Rational(1, 2));
    } else if (ref == half) {
        sinV = Num(1);
        cosV = Num(0);
    } else if (ref == twelfth) {
        sinV = Mul(Num(Rational(1, 4)), Add(root(6), Mul(Num(-1), root(2))));
        cosV = Mul(Num(Rational(1, 4)), Add(root(6), root(2)));
    } else if (ref == twelfth5) {
        sinV = Mul(Num(Rational(1, 4)), Add(root(6), root(2)));
        cosV = Mul(Num(Rational(1, 4)), Add(root(6), Mul(Num(-1), root(2))));
    } else if (ref == eighth) {
        sinV = Mul(Num(Rational(1, 2)), Pow(Add(Num(2), Mul(Num(-1), root(2))), Num(Rational(1, 2))));
        cosV = Mul(Num(Rational(1, 2)), Pow(Add(Num(2), root(2)), Num(Rational(1, 2))));
    } else if (ref == eighth3) {
        sinV = Mul(Num(Rational(1, 2)), Pow(Add(Num(2), root(2)), Num(Rational(1, 2))));
        cosV = Mul(Num(Rational(1, 2)), Pow(Add(Num(2), Mul(Num(-1), root(2))), Num(Rational(1, 2))));
    } else {
        return nullptr;
    }
    if (sinSign < 0) sinV = Mul(Num(-1), sinV);
    if (cosSign < 0) cosV = Mul(Num(-1), cosV);
    if (name == "sin") return simplify(sinV);
    if (name == "cos") return simplify(cosV);
    return nullptr;
}

// Principal argument atan2(im, re) for the exact special angles.  Returns
// nullptr when no simple rational multiple of pi describes the angle.
Ex exactArg(const Ex& re, const Ex& im) {
    Ex rr = simplify(re), ii = simplify(im);
    if (!rr || !ii) return nullptr;
    if (rr->isZero() && ii->isZero()) return nullptr;
    if (ii->isZero()) {
        bool ok = false;
        double r = 0.0;
        try { r = ode::evalReal(rr, {}, &ok); } catch (...) { ok = false; }
        if (ok) return r >= 0 ? Num(0) : Sym("pi");
        return nullptr;
    }
    if (rr->isZero()) {
        bool ok = false;
        double b = 0.0;
        try { b = ode::evalReal(ii, {}, &ok); } catch (...) { ok = false; }
        if (ok) return b > 0 ? piRational(1, 2) : piRational(-1, 2);
        return nullptr;
    }
    bool okR = false, okI = false;
    double a = 0.0, b = 0.0;
    try {
        a = ode::evalReal(rr, {}, &okR);
        b = ode::evalReal(ii, {}, &okI);
    } catch (...) { okR = okI = false; }
    if (!okR || !okI || !std::isfinite(a) || !std::isfinite(b)) return nullptr;
    const double theta = std::atan2(b, a);
    struct Entry { long long n, d; double value; };
    static const Entry table[] = {
        {0, 1, 0.0},
        {1, 6, 3.14159265358979323846 / 6.0},
        {1, 4, 3.14159265358979323846 / 4.0},
        {1, 3, 3.14159265358979323846 / 3.0},
        {1, 2, 3.14159265358979323846 / 2.0},
        {2, 3, 2.0 * 3.14159265358979323846 / 3.0},
        {3, 4, 3.0 * 3.14159265358979323846 / 4.0},
        {5, 6, 5.0 * 3.14159265358979323846 / 6.0},
        {1, 1, 3.14159265358979323846},
        {-1, 6, -3.14159265358979323846 / 6.0},
        {-1, 4, -3.14159265358979323846 / 4.0},
        {-1, 3, -3.14159265358979323846 / 3.0},
        {-1, 2, -3.14159265358979323846 / 2.0},
        {-2, 3, -2.0 * 3.14159265358979323846 / 3.0},
        {-3, 4, -3.0 * 3.14159265358979323846 / 4.0},
        {-5, 6, -5.0 * 3.14159265358979323846 / 6.0},
        {-1, 1, -3.14159265358979323846}
    };
    for (const auto& e : table) {
        if (std::fabs(theta - e.value) < 1e-11)
            return piRational(e.n, e.d);
    }
    return nullptr;
}

// cos(u) + i sin(u) ^ n  ->  cos(n u) + i sin(n u), for integer n.
Ex tryDeMoivre(const Ex& base, const Ex& exp, Ex& out) {
    if (!base || !exp || !exp->isNum() || !exp->num.isInt()) return nullptr;
    Ex re, im;
    if (!splitRealImag(base, re, im)) return nullptr;
    if (!re || !im) return nullptr;
    re = simplify(re);
    im = simplify(im);
    if (!re->isFunc("cos") || re->args.size() != 1) return nullptr;
    const Ex u = re->args[0];
    Ex sArg;
    bool positive = true;
    if (im->isFunc("sin") && im->args.size() == 1 && equals(im->args[0], u)) {
        sArg = im->args[0];
    } else if (im->isMul() && im->args.size() == 2) {
        Rational c(0); Ex rest;
        if (im->args[0]->isNum()) { c = im->args[0]->num; rest = im->args[1]; }
        if ((c == Rational(-1) || c == Rational(1)) && rest->isFunc("sin") &&
            rest->args.size() == 1 && equals(rest->args[0], u)) {
            sArg = rest->args[0];
            positive = c.n > 0;
        } else {
            return nullptr;
        }
    } else {
        return nullptr;
    }
    if (!sArg) return nullptr;
    // (cos u - i sin u)^n = cos(n u) - i sin(n u).
    Ex nu = simplify(Mul(exp, u));
    Ex c = Fn("cos", {nu});
    Ex s = Fn("sin", {nu});
    if (!positive) s = Mul(Num(-1), s);
    out = simplify(Add(c, Mul(Sym("i"), s)));
    return out;
}

Ex simplifyComplex(const Ex& a);

Ex simplifyComplexFunc(const Ex& f) {
    const std::string& name = f->name;
    if (f->args.empty()) return f;
    if (name == "conj" && f->args.size() == 1) {
        Ex re, im;
        if (splitRealImag(f->args[0], re, im)) {
            return simplify(Add(re, Mul(Num(-1), Mul(Sym("i"), im))));
        }
        return f;
    }
    if ((name == "re" || name == "im") && f->args.size() == 1) {
        Ex re, im;
        if (splitRealImag(f->args[0], re, im))
            return name == "re" ? simplify(re) : simplify(im);
        return f;
    }
    if (name == "abs" && f->args.size() == 1) {
        if (!containsImagUnit(f->args[0])) return f;
        Ex re, im;
        if (splitRealImag(f->args[0], re, im)) {
            if (simplify(im)->isZero()) return simplify(Fn("abs", {re}));
            return simplify(Pow(Add(Mul(re, re), Mul(im, im)), Num(Rational(1, 2))));
        }
        return f;
    }
    if (name == "arg" && f->args.size() == 1) {
        const Ex& z = f->args[0];
        if (!containsImagUnit(z) && z->isNum() && z->num.isNeg())
            return Sym("pi");
        Ex re, im;
        if (splitRealImag(z, re, im)) {
            if (!containsImagUnit(z)) {
                if (!re->isNum() || re->num.isNeg()) {
                    if (Ex angle = exactArg(re, im)) return simplify(angle);
                }
            }
            if (Ex angle = exactArg(re, im)) return simplify(angle);
            return Fn("atan2", {simplify(im), simplify(re)});
        }
        return f;
    }
    if (name == "atan2" && f->args.size() == 2) {
        if (Ex angle = exactArg(f->args[1], f->args[0])) return simplify(angle);
        return f;
    }
    if (name == "polar" && f->args.size() == 2) {
        Ex r = f->args[0], th = f->args[1];
        Ex cv = specialSinCosValue("cos", th);
        Ex sv = specialSinCosValue("sin", th);
        Ex c = cv ? cv : Fn("cos", {th});
        Ex s = sv ? sv : Fn("sin", {th});
        return simplify(Mul(r, Add(c, Mul(Sym("i"), s))));
    }
    if (name == "exp" && f->args.size() == 1) {
        Ex re, im;
        if (splitRealImag(f->args[0], re, im)) {
            Ex ims = simplify(im);
            if (ims->isZero()) return simplify(Fn("exp", {simplify(re)}));
            Ex ea = simplify(re)->isZero() ? Num(1) : Fn("exp", {simplify(re)});
            Ex cv = specialSinCosValue("cos", ims);
            Ex sv = specialSinCosValue("sin", ims);
            Ex c = cv ? cv : Fn("cos", {ims});
            Ex s = sv ? sv : Fn("sin", {ims});
            return simplify(Mul(ea, Add(c, Mul(Sym("i"), s))));
        }
        return f;
    }
    if ((name == "ln" || name == "log") && f->args.size() == 1) {
        const Ex& z = f->args[0];
        const bool negativeReal = z->isNum() && z->num.isNeg();
        if (containsImagUnit(z) || negativeReal) {
            Ex re, im;
            if (splitRealImag(z, re, im)) {
                Ex mod = simplify(Pow(Add(Mul(re, re), Mul(im, im)), Num(Rational(1, 2))));
                Ex angle = exactArg(re, im);
                if (!angle) angle = Fn("atan2", {simplify(im), simplify(re)});
                Ex lr = simplify(Fn("ln", {mod}));
                return simplify(Add(lr, Mul(Sym("i"), angle)));
            }
        }
        return f;
    }
    return f;
}

Ex makeComplexSum(const Ex& re, const Ex& im) {
    Ex rr = simplify(re);
    Ex ii = simplify(im);
    if (!rr || !ii) return nullptr;
    if (ii->isZero()) return rr;
    Ex imag = Mul(Sym("i"), ii);
    if (rr->isZero()) return simplify(imag);
    return simplify(Add(rr, imag));
}

// Rewrite a complex expression into a + b*i, rationalising denominators and
// reducing integer powers of i.  The split is semantic, so the rectangular
// form wins over a compact but unevaluated shape such as 1/(1+2*i).
Ex normalizeComplexRect(const Ex& e) {
    if (!e || !containsImagUnit(e)) return e;
    Ex re, im;
    if (!splitRealImag(e, re, im)) return e;
    Ex rebuilt = makeComplexSum(re, im);
    return rebuilt ? rebuilt : e;
}

Ex simplifyComplex(const Ex& a) {
    if (!a) return a;
    if (a->isNum() || a->isSym()) return a;
    if (a->isAdd()) {
        std::vector<Ex> v;
        for (const auto& t : a->args) v.push_back(simplifyComplex(t));
        Ex s = simplify(Add(v));
        Ex rect = normalizeComplexRect(s);
        return rect ? rect : s;
    }
    if (a->isMul()) {
        std::vector<Ex> v;
        for (const auto& t : a->args) v.push_back(simplifyComplex(t));
        Ex m = simplify(Mul(v));
        Ex rect = normalizeComplexRect(m);
        return rect ? rect : m;
    }
    if (a->isPow()) {
        Ex base = simplifyComplex(a->args[0]);
        Ex e = simplifyComplex(a->args[1]);
        Ex dm;
        if (tryDeMoivre(base, e, dm)) return dm;
        Ex p = simplify(Pow(base, e));
        Ex rect = normalizeComplexRect(p);
        return rect ? rect : p;
    }
    if (a->isFunc()) {
        std::vector<Ex> v;
        for (const auto& t : a->args) v.push_back(simplifyComplex(t));
        Ex rebuilt = Fn(a->name, v);
        Ex f = simplifyComplexFunc(rebuilt);
        Ex rect = normalizeComplexRect(f);
        return rect ? rect : f;
    }
    return a;
}

// Factor a positive integer into primes with bounded trial division.  Returns
// false when the factorization is not complete within the bound, so callers can
// leave the exact logarithm untouched rather than emit a partial split.
bool factorPositiveInt(long long n, std::map<long long, long long>& factors) {
    if (n < 0) return false;
    for (long long p = 2; p <= n / p; p += (p == 2 ? 1 : 2)) {
        if (p > 1000000) return false;
        while (n % p == 0) {
            factors[p] += 1;
            n /= p;
        }
    }
    if (n > 1) factors[n] += 1;
    return true;
}

// Expand ln(u v) -> ln u + ln v and ln(u^k) -> k ln(u).  A positive rational
// argument is split into its prime powers, which lets numeric log identities
// such as ln(ab) - ln a - ln b cancel.  normalRound accepts the result only
// when it reads shorter, so a lone ln(a*b) is left factored while
// ln(a*b) - ln(a) - ln(b) collapses to 0.
Ex expandLogs(const Ex& a) {
    if (!a) return a;
    if (a->isFunc("ln") && a->args.size() == 1) {
        Ex arg = expandLogs(a->args[0]);
        if (arg->isNum() && arg->num.n > 0 && arg->num.d > 0 &&
            !(arg->num.n == 1 && arg->num.d == 1)) {
            std::map<long long, long long> primePowers;
            std::map<long long, long long> numFactors, denFactors;
            if (factorPositiveInt(arg->num.n, numFactors) &&
                factorPositiveInt(arg->num.d, denFactors)) {
                for (const auto& [p, e] : numFactors) primePowers[p] += e;
                for (const auto& [p, e] : denFactors) primePowers[p] -= e;
                std::vector<Ex> terms;
                for (const auto& [p, e] : primePowers) {
                    if (e == 0) continue;
                    Ex logp = Fn("ln", {Num(p)});
                    terms.push_back(e == 1 ? logp : Mul(Num(e), logp));
                }
                if (terms.empty()) return Num(0);
                if (terms.size() == 1) return terms[0];
                return Add(terms);
            }
        }
        if (arg->isMul()) {
            std::vector<Ex> terms;
            for (const auto& f : arg->args) terms.push_back(expandLogs(Fn("ln", {f})));
            return Add(terms);
        }
        if (arg->isPow() && arg->args.size() == 2 && arg->args[1]->isNum()) {
            const Ex k = arg->args[1];
            Ex base = expandLogs(arg->args[0]);
            return Mul(k, expandLogs(Fn("ln", {base})));
        }
        return Fn("ln", {arg});
    }
    if (a->isAdd()) {
        std::vector<Ex> v;
        for (const auto& t : a->args) v.push_back(expandLogs(t));
        return Add(v);
    }
    if (a->isMul()) {
        std::vector<Ex> v;
        for (const auto& t : a->args) v.push_back(expandLogs(t));
        return Mul(v);
    }
    if (a->isPow()) return Pow(expandLogs(a->args[0]), expandLogs(a->args[1]));
    if (a->isFunc()) {
        std::vector<Ex> v;
        for (const auto& t : a->args) v.push_back(expandLogs(t));
        return Fn(a->name, v);
    }
    return a;
}

// ---------------------------------------------------------------- driver

// A negative leading coefficient in the denominator reads better as a minus in
// front: (x+1)/(-x+1) becomes -(x+1)/(x-1).  Applied after the choice so the
// extra sign does not make a better form look bigger.
Ex positiveDenominator(const Ex& a) {
    Ex num, den;
    if (!splitFraction(a, num, den)) return a;
    std::vector<std::string> dv;
    collectSymbols(den, dv);
    if (dv.size() != 1) return a;
    for (auto& v : dv) {
        if (v == "dx" || v == "dy") continue;
        if (!negativeLead(den, v)) continue;
        Ex nn = simplify(Mul(Num(-1), num));
        // Distribute the sign over the denominator's terms so −x + 1 becomes
        // x − 1; a bare -(−x + 1) would keep the minus inside.
        Ex dd = den;
        if (den->isAdd()) {
            std::vector<Ex> terms;
            for (auto& t : den->args) terms.push_back(simplify(Mul(Num(-1), t)));
            dd = Add(terms);
        } else {
            dd = simplify(Mul(Num(-1), den));
        }
        Ex rebuilt = dd->isOne() ? nn : Mul(nn, Pow(dd, Num(-1)));
        // The explicit leading minus costs one node, so allow that much slack.
        if (readability(rebuilt) <= readability(a) + 1) return rebuilt;
    }
    return a;
}

// Pull a factor shared by several terms out of an expanded sum:
// 2*x*exp(x) + x^2*exp(x) becomes exp(x)*(x^2 + 2*x).  Only a factor that is
// itself an expression (a function or a composite) is considered: a bare
// symbol reads better left distributed over the polynomial.
Ex factorCommonTerm(const Ex& a) {
    if (!a->isAdd()) return a;
    if (a->args.size() < 2 || a->args.size() > 8) return a;
    // Work with integer coefficients: a rational common factor is best kept
    // outside the sum, because the canonical form distributes it again when it
    // sits inside a factor.
    Rational g = numericContent(a);
    if (g.isZero()) return a;
    Ex base = a;
    if (!g.isOne()) {
        // Scale term by term: multiplying the whole sum can wrap it in a
        // leading minus instead of returning an Add.
        std::vector<Ex> scaled;
        for (auto& t : a->args)
            scaled.push_back(simplify(Mul(t, Pow(Num(g), Num(-1)))));
        base = Add(scaled);
    }
    if (!base->isAdd()) return a;
    const auto& ts = base->args;

    // Split a factor into base and integer exponent, so x^2 and x^5 can be
    // treated as the same base.
    auto splitPow = [](const Ex& f, Ex& b, Rational& e) {
        if (f->isPow() && f->args[1]->isNum() && f->args[1]->num.isInt()) {
            b = f->args[0];
            e = f->args[1]->num;
        } else {
            b = f;
            e = Rational(1);
        }
    };
    auto stripPow = [&](const Ex& term, const std::string& key, Rational dec, Ex& out) {
        if (!term->isMul()) {
            Ex b;
            Rational e;
            splitPow(term, b, e);
            if (term->isNum() || toPlain(b) != key) return false;
            Rational left = e - dec;
            if (left.isZero()) {
                out = Num(1);
            } else {
                out = left.isOne() ? b : Pow(b, Num(left));
            }
            return true;
        }
        std::vector<Ex> rest;
        bool done = false;
        for (auto& f : term->args) {
            if (!done && !f->isNum()) {
                Ex b;
                Rational e;
                splitPow(f, b, e);
                if (toPlain(b) == key) {
                    Rational left = e - dec;
                    if (!left.isZero())
                        rest.push_back(left.isOne() ? b : Pow(b, Num(left)));
                    done = true;
                    continue;
                }
            }
            rest.push_back(f);
        }
        if (!done) return false;
        out = rest.empty() ? Num(1) : Mul(rest);
        return true;
    };

    struct Hit {
        Ex base;
        std::vector<size_t> terms;
        std::vector<Rational> exps;
    };
    std::map<std::string, Hit> found;
    for (size_t i = 0; i < ts.size(); ++i) {
        std::vector<Ex> facs;
        if (ts[i]->isMul()) {
            for (auto& f : ts[i]->args)
                if (!f->isNum()) facs.push_back(f);
        } else if (!ts[i]->isNum()) {
            facs.push_back(ts[i]);
        }
        for (auto& f : facs) {
            Ex b;
            Rational e;
            splitPow(f, b, e);
            auto& slot = found[toPlain(b)];
            if (slot.terms.empty() || slot.terms.back() != i) {
                slot.base = b;
                slot.terms.push_back(i);
                slot.exps.push_back(e);
            }
        }
    }
    Ex best = a;
    size_t bestRead = readability(a);
    for (auto& kv : found) {
        auto& hit = kv.second;
        if (hit.terms.size() < 2) continue;
        // A bare symbol is only worth pulling out when it sits in *every* term;
        // factoring it out of some terms gives odd forms such as
        // x*(x + 3) + 2.  A composite factor such as exp(x) may be common to
        // just the terms that carry it.
        if (!hit.base->isFunc() && nodeCount(hit.base) < 3 &&
            hit.terms.size() != ts.size())
            continue;
        Rational minExp = hit.exps[0];
        for (auto& e : hit.exps) minExp = e < minExp ? e : minExp;
        if (minExp.isZero()) continue;
        std::vector<Ex> quot;
        bool ok = true;
        for (size_t i : hit.terms) {
            Ex q;
            if (!stripPow(ts[i], kv.first, minExp, q)) {
                ok = false;
                break;
            }
            quot.push_back(q);
        }
        if (!ok) continue;
        Ex factor = minExp.isOne() ? hit.base : Pow(hit.base, Num(minExp));
        Ex inner = quot.size() == 1 ? quot[0] : Add(quot);
        // Pulling out one factor can expose the next one: A*x*e^x*(...) needs
        // three rounds, and a single round would leave a sum that looks longer
        // than the nested original.
        inner = simplify(inner);
        if (inner->isAdd()) inner = factorCommonTerm(inner);
        Ex factored = simplify(Mul(factor, inner));
        std::vector<Ex> rest;
        for (size_t i = 0; i < ts.size(); ++i) {
            if (std::find(hit.terms.begin(), hit.terms.end(), i) == hit.terms.end())
                rest.push_back(ts[i]);
        }
        Ex rebuilt = rest.empty() ? factored : Add({factored, rest.size() == 1 ? rest[0] : Add(rest)});
        rebuilt = simplify(rebuilt);
        if (!g.isOne()) rebuilt = simplify(Mul(Num(g), rebuilt));
        size_t read = readability(rebuilt);
        if (read < bestRead) {
            best = rebuilt;
            bestRead = read;
        }
    }
    return best;
}

// ---------------------------------------------------------------- presentation

// A plain monomial: a number, a symbol, or a product of those and of symbols
// raised to a positive rational power.  Fractional powers appear in series
// solutions (sqrt(x), x^(3/2)) and deserve the same tidy presentation.
bool monomialForm(const Ex& t, std::map<std::string, Rational>& exps) {
    if (!t) return false;
    if (t->isNum()) return true;
    if (t->isSym()) {
        exps[t->name] = exps[t->name] + Rational(1);
        return true;
    }
    if (t->isMul()) {
        for (auto& f : t->args)
            if (!monomialForm(f, exps)) return false;
        return true;
    }
    if (t->isPow() && t->args.size() == 2 && t->args[0]->isSym() && t->args[1]->isNum()) {
        const Rational e = t->args[1]->num;
        if (e.isNeg() || e.isZero()) return false;
        exps[t->args[0]->name] = exps[t->args[0]->name] + e;
        return true;
    }
    return false;
}

// A polynomial reads best multiplied out with its terms in descending degree:
// 1/3*x^3 - 3/2*x^2 + 2*x, not the canonical 3/2*x*(-x + 2/9*x^2 + 4/3).
// A series with fractional powers reads in the other direction, from the
// lowest power up: sqrt(x) - x^(3/2) + 1/6*x^(5/2).  Fractions and exponential
// answers are left alone, since there the factored shape carries real meaning
// (a denominator or an exponent).
Ex presentPolynomial(const Ex& a) {
    if (!a) return a;
    // Complex numbers keep the canonical a + b*i order handled by Add.
    if (containsImagUnit(a)) return a;
    // Expanding a large product just to inspect it is not worth it.
    if (nodeCount(a) > 400) return a;
    Ex e;
    try {
        e = expand(a);
    } catch (...) {
        return a;
    }
    if (!e || !e->isAdd()) return a;
    std::vector<std::pair<std::map<std::string, Rational>, Ex>> terms;
    std::vector<std::string> names;
    for (auto& t : e->args) {
        std::map<std::string, Rational> exps;
        if (!monomialForm(t, exps)) return a;
        for (auto& kv : exps) names.push_back(kv.first);
        terms.emplace_back(std::move(exps), t);
    }
    std::sort(names.begin(), names.end());
    names.erase(std::unique(names.begin(), names.end()), names.end());
    bool allInteger = true;
    for (auto& p : terms)
        for (auto& kv : p.first)
            if (!kv.second.isInt()) allInteger = false;
    auto degree = [](const std::map<std::string, Rational>& m) {
        Rational d(0);
        for (auto& kv : m) d = d + kv.second;
        return d;
    };
    auto exponentOf = [](const std::map<std::string, Rational>& m, const std::string& n) {
        auto it = m.find(n);
        return it == m.end() ? Rational(0) : it->second;
    };
    std::stable_sort(terms.begin(), terms.end(), [&](const auto& x, const auto& y) {
        const Rational dx = degree(x.first), dy = degree(y.first);
        if (!(dx == dy)) return allInteger ? (dy < dx) : (dx < dy);
        for (auto& n : names) {
            const Rational ex = exponentOf(x.first, n), ey = exponentOf(y.first, n);
            if (!(ex == ey)) return allInteger ? (ey < ex) : (ex < ey);
        }
        return false;
    });
    auto node = std::make_shared<Expr>();
    node->kind = Kind::Add;
    for (auto& p : terms) node->args.push_back(p.second);
    return node;
}

// presentPolynomial only sees the outermost sum, so a polynomial factor inside
// a product keeps its canonical (unsorted) term order:
// exp(x)*(cos(x)*P + sin(x)*Q) printed P as x + x^2 + x^5 + ...
// This walks the tree and presents every polynomial factor it can reach.
Ex presentPolynomialFactors(const Ex& a) {
    if (!a || a->args.empty()) return a;
    try {
        if (a->isAdd()) {
            // Only sort a sum that is already expanded.  Expanding here would
            // turn (s - 2)^2 back into s^2 - 4s + 4 and destroy the grouped
            // shape that presentPolynomial leaves alone in quotients.
            Ex e = expand(a);
            if (equals(e, a)) {
                Ex p = presentPolynomial(a);
                if (!equals(p, a)) return p;
            }
            std::vector<Ex> v;
            bool changed = false;
            for (auto& t : a->args) {
                Ex g = presentPolynomialFactors(t);
                if (!equals(g, t)) changed = true;
                v.push_back(g);
            }
            return changed ? Add(v) : a;
        }
        if (a->isMul()) {
            std::vector<Ex> v;
            bool changed = false;
            for (auto& f : a->args) {
                Ex g = presentPolynomialFactors(f);
                if (!equals(g, f)) changed = true;
                v.push_back(g);
            }
            return changed ? Mul(v) : a;
        }
        if (a->isPow()) {
            Ex g = presentPolynomialFactors(a->args[0]);
            return equals(g, a->args[0]) ? a : Pow(g, a->args[1]);
        }
        if (a->isFunc()) {
            std::vector<Ex> v;
            bool changed = false;
            for (auto& f : a->args) {
                Ex g = presentPolynomialFactors(f);
                if (!equals(g, f)) changed = true;
                v.push_back(g);
            }
            return changed ? Fn(a->name, v) : a;
        }
        return a;
    } catch (...) {
        return a;
    }
}

// 1/(C/x^2 - x/3) hides a division inside a division.  Combining only the
// inner denominator keeps the surrounding sum in its own shape:
//   1/(C/x^2 - x/3)  ->  -3x^2/(x^3 - 3C).
static Ex denestFractions(const Ex& a) {
    if (!a) return a;
    if (a->isPow() && a->args.size() == 2 && a->args[1]->isNum() &&
        a->args[1]->num.isInt() && a->args[1]->num.n < 0 && a->args[0]->isAdd()) {
        Ex num, den;
        if (splitFraction(together(a->args[0]), num, den) && !den->isOne()) {
            const long long n = -a->args[1]->num.n;
            Ex p = Pow(den, Num(n));
            Ex q = Pow(num, Num(n));
            return simplify(Mul(p, Pow(q, Num(-1))));
        }
    }
    if (a->args.empty()) return a;
    std::vector<Ex> v;
    for (auto& c : a->args) v.push_back(denestFractions(c));
    switch (a->kind) {
        case Kind::Add: return Add(v);
        case Kind::Mul: return Mul(v);
        case Kind::Pow: return Pow(v[0], v[1]);
        case Kind::Func: return Fn(a->name, v);
        default: return a;
    }
}

// -(a + b) reads badly inside a fraction numerator; flipping the sign of each
// term keeps a square factored where a full expansion would multiply it out.
static Ex distributeNegatedSum(const Ex& a) {
    if (!a || !a->isMul() || a->args.size() != 2) return a;
    const Ex& c = a->args[0];
    const Ex& s = a->args[1];
    if (!c->isNum() || c->num.n != -1 || !s->isAdd()) return a;
    std::vector<Ex> terms;
    for (const auto& t : s->args) terms.push_back(Mul(Num(-1), t));
    return Add(terms);
}

// True when the expression mentions any symbol that is not a mathematical
// constant.  Constant complex expressions such as exp(i*pi/3) may be written
// in rectangular form even when that costs a few extra nodes.
bool hasFreeSymbol(const Ex& a) {
    if (!a) return false;
    if (a->isSym()) return !(a->name == "i" || a->name == "pi" || a->name == "e");
    for (const auto& arg : a->args)
        if (hasFreeSymbol(arg)) return true;
    return false;
}

// One normalisation round.  Anything that comes out harder to read than it
// went in is discarded, so this can only ever improve the expression.
Ex normalRound(const Ex& a) {
    // Normalisation is cosmetic: if a candidate cannot even be built without
    // overflowing, keep the input rather than failing the whole answer.
    Ex best;
    try {
        best = simplify(a);
    } catch (...) {
        return a;
    }
    // `-(x^2 - 2 ln y)` and `-x^2 + 2 ln y` cost the same to read, but the
    // second has no wrapper to mentally distribute.
    auto leadingNegation = [](const Ex& e) {
        return e && e->isMul() && e->args.size() == 2 && e->args[0]->isNum() &&
               e->args[0]->num.n == -1;
    };
    auto take = [&](const Ex& cand) {
        if (!cand) return;
        const int rc = readability(cand), rb = readability(best);
        if (rc < rb || (rc == rb && leadingNegation(best) && !leadingNegation(cand)))
            best = cand;
    };
    auto consider = [&](const Ex& cand) {
        if (!cand) return;
        take(cand);
        // A cancelled sum often hides one factor repeated in every term.  With
        // fractions, factoring the expanded shape destroys a grouped square
        // such as (s-2)^2 and is left to the numerator pass below.
        if (!hasDivision(cand)) take(factorCommonTerm(cand));
        // The distributed form can be longer than the nested one and still
        // collapse far below it once its common factor comes out:
        // A*x*e^x*(3x + x(x+3) + 6) expands to 22 nodes, but
        // A*x*e^x*(x^2 + 6x + 6) has 14.  With fractions this route only
        // produces compound fractions, so it is limited to division-free
        // expressions.
        if (!hasDivision(cand)) {
            Ex expanded = expand(cand);
            if (!equals(expanded, cand)) {
                Ex flat = simplify(expanded);
                Ex regrouped = factorCommonTerm(flat);
                if (!equals(regrouped, flat)) take(regrouped);
            }
        }
        take(factorCommonTerm(best));
    };
    try {
        // Look at the expanded shape of the round's input before any later
        // transformation can move `best` past it.  Without this, cancelling a
        // polynomial factor can expand a perfect-square denominator and hide
        // the compact form exp(x)/(exp(x)+1)^2 behind exp(x)/(exp(2x)+2exp(x)+1).
        consider(expand(a));
        // An Add nested inside a product never reaches factorCommonTerm above.
        // For example exp(x)*(sin(x)*P + sin(x)*P') keeps both sine terms even
        // though they share sin(x); factor each sum factor and keep the rebuild
        // only when the whole expression reads shorter.
        if (best->isMul()) {
            std::vector<Ex> facs;
            bool changed = false;
            for (auto& f : best->args) {
                if (f->isAdd()) {
                    Ex g = factorCommonTerm(f);
                    if (!equals(g, f)) {
                        facs.push_back(g);
                        changed = true;
                        continue;
                    }
                }
                facs.push_back(f);
            }
            if (changed) take(simplify(Mul(facs)));
        }
        consider(denestFractions(best));
        Ex t = together(best);
        consider(t);
        Ex flat = flattenQuotientPowers(t);
        Ex ft = together(flat);
        consider(ft);
        Ex num, den;
        if (splitFraction(ft, num, den)) {
            // A negated sum in the numerator reads as `-(-s^2+1)/(s^2+1)^2`;
            // flipping the signs gives the tidier `(s^2-1)/(s^2+1)^2`.  The
            // denominator stays factored, and `consider` drops the candidate
            // when the result would not actually be shorter.
            Ex flipped = distributeNegatedSum(num);
            if (!equals(flipped, num)) {
                Ex rebuilt = den->isOne() ? flipped : Mul(flipped, Pow(den, Num(-1)));
                consider(simplify(rebuilt));
            }
            Ex expandedNum = expand(num);
            if (!equals(expandedNum, num)) {
                Ex rebuilt = den->isOne() ? expandedNum
                                          : Mul(expandedNum, Pow(den, Num(-1)));
                consider(simplify(rebuilt));
            }
            // A numerator can hide one repeated composite factor even when no
            // polynomial factor cancels, e.g. the two cosine terms of an
            // oscillatory solution.
            Ex groupedNum = factorCommonTerm(simplify(num));
            Ex groupedDen = den->isOne() ? den : factorCommonTerm(simplify(den));
            if (!equals(groupedNum, num) || !equals(groupedDen, den)) {
                Ex rebuilt = groupedDen->isOne()
                                 ? groupedNum
                                 : Mul(groupedNum, Pow(groupedDen, Num(-1)));
                consider(simplify(rebuilt));
            }
            Ex n2, d2;
            if (cancelPolynomialFactor(num, den, n2, d2)) {
                Ex nn = factorCommonTerm(simplify(n2));
                Ex dd = d2->isOne() ? d2 : factorCommonTerm(simplify(d2));
                Ex rebuilt = dd->isOne() ? nn : Mul(nn, Pow(dd, Num(-1)));
                consider(simplify(rebuilt));
                consider(expand(simplify(rebuilt)));
            }
        }
        consider(expLogRules(best));
        consider(applyLogQuotients(best));
        {
            Ex sc = simplifyComplex(best);
            if (sc && !equals(sc, best) &&
                (readability(sc) <= readability(best) || !hasFreeSymbol(sc)))
                best = sc;
        }
        consider(expand(best));
        consider(factorCommonTerm(best));
    } catch (...) {
    }
    return best;
}

// Split z into real and imaginary parts.  Supports numbers, symbols, sums,
// products, integer powers (including negative ones via rationalisation) and
// the exponential/trigonometric functions on a complex argument.
bool splitRealImagImpl(const Ex& z, Ex& reOut, Ex& imOut) {
    if (!z) return false;
    if (!containsImagUnit(z)) {
        reOut = z;
        imOut = Num(0);
        return true;
    }
    if (z->isSym("i")) {
        reOut = Num(0);
        imOut = Num(1);
        return true;
    }
    if (z->isAdd()) {
        Ex re = Num(0), im = Num(0);
        for (const auto& t : z->args) {
            Ex a, b;
            if (!splitRealImagImpl(t, a, b)) return false;
            re = Add(re, a);
            im = Add(im, b);
        }
        reOut = simplify(re);
        imOut = simplify(im);
        return true;
    }
    if (z->isMul()) {
        Ex re = Num(1), im = Num(0);
        for (const auto& f : z->args) {
            Ex a, b;
            if (!splitRealImagImpl(f, a, b)) return false;
            Ex nr = simplify(Add(Mul(re, a), Mul(Num(-1), Mul(im, b))));
            Ex ni = simplify(Add(Mul(re, b), Mul(im, a)));
            re = nr;
            im = ni;
        }
        reOut = re;
        imOut = im;
        return true;
    }
    if (z->isPow()) {
        const Ex& e = z->args[1];
        if (!e->isNum() || !e->num.isInt()) return false;
        long long n = e->num.n;
        Ex a, b;
        if (!splitRealImagImpl(z->args[0], a, b)) return false;
        if (n < 0) {
            Ex denom = simplify(Add(Mul(a, a), Mul(b, b)));
            Ex inv = simplify(Pow(denom, Num(-1)));
            Ex ia = simplify(Mul(a, inv));
            Ex ib = simplify(Mul(Num(-1), Mul(b, inv)));
            a = ia;
            b = ib;
            n = -n;
        }
        Ex rr = Num(1), ri = Num(0), br = simplify(a), bi = simplify(b);
        while (n > 0) {
            if (n & 1LL) {
                Ex nr = simplify(Add(Mul(rr, br), Mul(Num(-1), Mul(ri, bi))));
                Ex ni = simplify(Add(Mul(rr, bi), Mul(ri, br)));
                rr = nr;
                ri = ni;
            }
            n >>= 1;
            if (n > 0) {
                Ex nbr = simplify(Add(Mul(br, br), Mul(Num(-1), Mul(bi, bi))));
                Ex nbi = simplify(Mul(Num(2), Mul(br, bi)));
                br = nbr;
                bi = nbi;
            }
        }
        reOut = simplify(rr);
        imOut = simplify(ri);
        return true;
    }
    if (z->isFunc() && z->args.size() == 1) {
        const std::string& name = z->name;
        if (name == "exp") {
            Ex a, b;
            if (!splitRealImagImpl(z->args[0], a, b)) return false;
            Ex bs = simplify(b);
            if (bs->isZero()) {
                reOut = simplify(Fn("exp", {simplify(a)}));
                imOut = Num(0);
                return true;
            }
            Ex as = simplify(a);
            Ex ea = as->isZero() ? Num(1) : Fn("exp", {as});
            Ex cv = specialSinCosValue("cos", bs);
            Ex sv = specialSinCosValue("sin", bs);
            reOut = simplify(Mul(ea, cv ? cv : Fn("cos", {bs})));
            imOut = simplify(Mul(ea, sv ? sv : Fn("sin", {bs})));
            return true;
        }
        if (name == "sin" || name == "cos" || name == "sinh" || name == "cosh") {
            Ex a, b;
            if (!splitRealImagImpl(z->args[0], a, b)) return false;
            Ex as = simplify(a), bs = simplify(b);
            if (bs->isZero()) {
                reOut = simplify(Fn(name, {as}));
                imOut = Num(0);
                return true;
            }
            if (name == "sin") {
                reOut = simplify(Mul(Fn("sin", {as}), Fn("cosh", {bs})));
                imOut = simplify(Mul(Fn("cos", {as}), Fn("sinh", {bs})));
            } else if (name == "cos") {
                reOut = simplify(Mul(Fn("cos", {as}), Fn("cosh", {bs})));
                imOut = simplify(Mul(Num(-1), Mul(Fn("sin", {as}), Fn("sinh", {bs}))));
            } else if (name == "sinh") {
                reOut = simplify(Mul(Fn("sinh", {as}), Fn("cos", {bs})));
                imOut = simplify(Mul(Fn("cosh", {as}), Fn("sin", {bs})));
            } else {
                reOut = simplify(Mul(Fn("cosh", {as}), Fn("cos", {bs})));
                imOut = simplify(Mul(Fn("sinh", {as}), Fn("sin", {bs})));
            }
            return true;
        }
        if (name == "conj" || name == "re" || name == "im" || name == "abs" ||
            name == "arg") {
            Ex f = simplifyComplexFunc(z);
            if (!equals(f, z)) return splitRealImagImpl(f, reOut, imOut);
        }
    }
    return false;
}

} // namespace

bool splitRealImag(const Ex& z, Ex& reOut, Ex& imOut) {
    return splitRealImagImpl(z, reOut, imOut);
}

Ex expandLogIdentities(const Ex& a) { return expandLogs(a); }

Ex simplifyStrong(const Ex& a) {
    if (!a) return a;
    // Expanding a machine-sized polynomial just to look for a common factor is
    // not worth it; those are already in normal form.
    if (nodeCount(a) > 800) {
        try {
            return simplify(a);
        } catch (...) {
            return a;
        }
    }
    Ex cur;
    try {
        cur = simplify(a);
    } catch (...) {
        return a;
    }
    for (int round = 0; round < 8; ++round) {
        Ex next = normalRound(cur);
        if (equals(next, cur)) break;
        // Constant complex reinterpretation (Euler, log of a negative number,
        // de Moivre) is semantic even when its rectangular form is longer.
        const bool constantComplex =
            containsImagUnit(next) && !hasFreeSymbol(next);
        if (readability(next) > readability(cur) && !constantComplex)
            break;
        cur = next;
    }
    try {
        return presentPolynomialFactors(
            presentPolynomial(positiveDenominator(cur)));
    } catch (...) {
        // The exact expression is already correct; presentation can fail on a
        // coefficient that does not fit int64.
        return cur;
    }
}

} // namespace ode
