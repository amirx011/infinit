// Infinit Lab — exact equation solver plugin: inequality implementation.
// SPDX-License-Identifier: Apache-2.0

#include "algebra/equations/internal.hpp"

namespace calc_kernel {

using namespace solveset_detail;

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility push(hidden)
#endif

namespace solveset_detail {

// --------------------------------------------------------------- inequality
int sturmVariations(const std::vector<Poly>& seq, bool plusInfinity) {
    int changes = 0, last = 0;
    for (const auto& p : seq) {
        if (p.c.empty()) continue;
        int s = p.c.back().n > 0 ? 1 : -1;
        if (!plusInfinity && p.deg() % 2 != 0) s = -s;
        if (last != 0 && s != last) ++changes;
        last = s;
    }
    return changes;
}

// Number of distinct real roots by the Sturm theorem.  The certificate is
// used to reject partial factorisations instead of dropping roots silently.
int sturmRealRootCount(const Poly& p0) {
    Poly p = p0;
    p.trim();
    if (p.deg() < 1) return 0;
    std::vector<Poly> seq;
    seq.push_back(p);
    Poly d = p.derivative();
    d.trim();
    if (d.isZero()) return 0;
    seq.push_back(d);
    while (seq.size() >= 2) {
        Poly q, r;
        ode::polyDivMod(seq[seq.size() - 2], seq[seq.size() - 1], q, r);
        r = ode::polyScale(r, Rational(-1));
        r.trim();
        if (r.isZero()) break;
        seq.push_back(r);
        if (seq.size() > 64) return -1;
    }
    return sturmVariations(seq, false) - sturmVariations(seq, true);
}

// Multiplicity of a known real root; only called where the answer is cheap
// (a repeated rational root), never for a full irreducible factor.
int rootMultiplicity(const Poly& p0, const Ex& r) {
    std::vector<Rational> c = p0.c;
    c.resize(p0.deg() + 1);
    for (int k = 0; k <= p0.deg(); ++k) {
        Ex value = ode::Num(0);
        for (int i = (int)c.size() - 1; i >= 0; --i)
            value = ode::Add(ode::Mul(value, r), ode::Num(c[i]));
        if (!isZeroExact(value)) return k;
        for (size_t i = 0; i + 1 < c.size(); ++i)
            c[i] = c[i + 1] * Rational((long long)(i + 1));
        c.pop_back();
    }
    return p0.deg();
}

// Every distinct real root as an exact expression, with multiplicity.
// factorPolynomial splits over Q into linear and quadratic factors, so
// radicands stay exact; cubic factors go through the trigonometric/Cardano
// solver.  Sturm then checks that the list is complete, which keeps an
// unfactored residual from producing a wrong sign chart.
bool collectExactRoots(const Poly& p0, std::vector<RootEntry>* roots) {
    Poly p = p0;
    p.trim();
    roots->clear();
    if (p.deg() < 1) return true;
    const int expected = sturmRealRootCount(p);
    if (expected < 0) return false;
    std::vector<RootEntry> found;
    std::vector<ode::Factor> factors;
    if (ode::factorPolynomial(p, factors)) {
        for (const auto& f : factors) {
            const Poly& q = f.p;
            if (q.deg() == 1) {
                found.push_back({ode::Num(-q.c[0] / q.c[1]), f.mult});
            } else if (q.deg() == 2) {
                const Rational disc =
                    q.c[1] * q.c[1] - Rational(4) * q.c[2] * q.c[0];
                std::vector<Ex> r =
                    ode::solveQuadraticExact(q.c[2], q.c[1], q.c[0]);
                if (disc.isZero() && r.size() == 1) {
                    found.push_back({r[0], 2 * f.mult});
                } else {
                    for (const auto& x : r) found.push_back({x, f.mult});
                }
            } else if (q.deg() == 3) {
                std::vector<Ex> r =
                    solveCubic(q.c[3], q.c[2], q.c[1], q.c[0]);
                // A rational cubic factor is square-free unless its
                // discriminant vanishes; only that case needs a check.
                const Rational b = q.c[2], c = q.c[1], d = q.c[0];
                const Rational disc =
                    Rational(18) * q.c[3] * b * c * d -
                    Rational(4) * b * b * b * d + b * b * c * c -
                    Rational(4) * q.c[3] * c * c * c -
                    Rational(27) * q.c[3] * q.c[3] * d * d;
                for (const auto& x : r) {
                    const int mult = disc.isZero()
                                         ? rootMultiplicity(q, x) * f.mult
                                         : f.mult;
                    found.push_back({x, mult});
                }
            } else {
                return false;
            }
        }
    } else {
        std::vector<Ex> r = ode::solvePoly(ode::polyToExpr(p, "x"), "x", 4);
        if (r.empty() && p.deg() == 3)
            r = solveCubic(p.c[3], p.c[2], p.c[1], p.c[0]);
        for (const auto& x : r) found.push_back({x, 1});
    }

    // Merge coincident roots (a shared factor can appear twice) and count
    // distinct roots for the Sturm certificate.
    std::vector<RootEntry> unique;
    for (const auto& r : found) {
        if (!r.at) continue;
        bool merged = false;
        for (auto& u : unique) {
            if (sameValue(u.at, r.at)) {
                u.mult += r.mult;
                merged = true;
                break;
            }
        }
        if (!merged) unique.push_back(r);
    }
    if ((int)unique.size() != expected) return false;
    std::stable_sort(unique.begin(), unique.end(),
                     [](const RootEntry& a, const RootEntry& b) {
                         return approx(a.at) < approx(b.at);
                     });
    for (size_t i = 1; i < unique.size(); ++i) {
        if (!(approx(unique[i].at) > approx(unique[i - 1].at))) return false;
    }
    *roots = unique;
    return true;
}

// Move base^power to the numerator or denominator.  The full exponent is
// preserved: 1/(x-1)^2 must stay a double pole, not become a simple one.
void addSignedFactor(const Ex& base, const Rational& power,
                     std::vector<Ex>* num, std::vector<Ex>* den) {
    if (!base || power.isZero()) return;
    if (base->isMul()) {
        for (const auto& f : base->args) addSignedFactor(f, power, num, den);
        return;
    }
    if (base->isPow() && base->args.size() == 2 && base->args[1]->isNum()) {
        addSignedFactor(base->args[0], power * base->args[1]->num, num, den);
        return;
    }
    const Rational magnitude =
        power.isNeg() ? Rational(-power.n, power.d) : power;
    Ex factor = magnitude.isOne() ? base : ode::Pow(base, ode::Num(magnitude));
    (power.isNeg() ? den : num)->push_back(factor);
}

// Split a rational expression into numerator and denominator factors without
// expanding the quotient.
void splitRationalFactors(const Ex& e, std::vector<Ex>* num, std::vector<Ex>* den) {
    if (!e) return;
    if (e->isMul()) {
        for (const auto& a : e->args) splitRationalFactors(a, num, den);
        return;
    }
    if (e->isPow() && e->args.size() == 2 && e->args[1]->isNum() &&
        e->args[1]->num.isInt()) {
        addSignedFactor(e->args[0], e->args[1]->num, num, den);
        return;
    }
    num->push_back(e);
}

// A sign chart over the real zeros of N and the poles of N/D.  Endpoints are
// exact expressions (rationals or radicals).  Signs come from the leading
// coefficient and root multiplicities instead of rational probes, so a radical
// boundary needs no approximate substitution.  Sturm certifies that every root
// was found before any set is emitted.
std::string signChartSet(const Ex& numerator, const Ex& denominator,
                         const std::string& var, const std::string& relation) {
    Poly numPoly, denPoly;
    if (!ode::toPoly(ode::expand(numerator), var, numPoly)) return {};
    const bool oneDen = isZeroExact(ode::Add(denominator, ode::Num(-1)));
    if (!oneDen && (!ode::toPoly(ode::expand(denominator), var, denPoly) ||
                    denPoly.deg() < 1))
        return {};
    numPoly.trim();
    denPoly.trim();

    std::vector<RootEntry> numRoots, denRoots;
    if (!collectExactRoots(numPoly, &numRoots)) return {};
    if (!oneDen && !collectExactRoots(denPoly, &denRoots)) return {};

    struct Cut {
        Ex at;
        bool pole;
    };
    std::vector<Cut> cuts;
    for (const auto& r : numRoots) cuts.push_back({r.at, false});
    if (!oneDen)
        for (const auto& r : denRoots) cuts.push_back({r.at, true});

    std::stable_sort(cuts.begin(), cuts.end(), [](const Cut& a, const Cut& b) {
        return approx(a.at) < approx(b.at);
    });
    std::vector<Cut> uniqueCuts;
    for (const auto& c : cuts) {
        bool merged = false;
        for (auto& u : uniqueCuts) {
            if (sameValue(u.at, c.at)) {
                u.pole = u.pole || c.pole;
                merged = true;
                break;
            }
        }
        if (!merged) uniqueCuts.push_back(c);
    }
    cuts.swap(uniqueCuts);
    for (size_t i = 1; i < cuts.size(); ++i) {
        if (!(approx(cuts[i].at) > approx(cuts[i - 1].at))) return {};
    }

    const bool wantPositive = relation == ">" || relation == ">=";
    const bool strict = relation == ">" || relation == "<";

    if (numPoly.deg() < 0 || numPoly.isZero()) {
        if (strict) return "\\varnothing";
        std::vector<Ex> poles;
        for (const auto& c : cuts)
            if (c.pole) poles.push_back(c.at);
        if (poles.empty()) return "\\mathbb{R}";
        std::string set;
        auto add = [&](const std::string& text) {
            if (!set.empty()) set += " \\cup ";
            set += text;
        };
        add("(-\\infty," + detail::latex(poles.front()) + ")");
        for (size_t i = 0; i + 1 < poles.size(); ++i)
            add("(" + detail::latex(poles[i]) + "," +
                detail::latex(poles[i + 1]) + ")");
        add("(" + detail::latex(poles.back()) + ",\\infty)");
        return set;
    }

    const int numLead = numPoly.lead().n > 0 ? 1 : -1;
    const int denLead = oneDen || denPoly.lead().n > 0 ? 1 : -1;
    // sign = leading sign * (-1)^(number of odd-multiplicity roots to the
    // right of the interval).
    auto signOn = [&](const std::vector<RootEntry>& roots, int lead,
                      size_t interval) -> int {
        int oddRight = 0;
        for (const auto& r : roots) {
            const bool right = interval == 0 ||
                               approx(r.at) > approx(cuts[interval - 1].at);
            if (right && (r.mult % 2 != 0)) ++oddRight;
        }
        return (oddRight % 2 != 0) ? -lead : lead;
    };

    std::vector<IntervalPiece> pieces;
    const size_t intervals = cuts.size() + 1;
    for (size_t i = 0; i < intervals; ++i) {
        int s = signOn(numRoots, numLead, i);
        if (!oneDen) s *= signOn(denRoots, denLead, i);
        if (s == 0) return {};
        if ((s > 0) != wantPositive) continue;
        IntervalPiece piece;
        piece.unboundedLow = (i == 0);
        piece.unboundedHigh = (i == cuts.size());
        if (!piece.unboundedLow) {
            piece.lo = cuts[i - 1].at;
            piece.lowClosed = !strict && !cuts[i - 1].pole;
        }
        if (!piece.unboundedHigh) {
            piece.hi = cuts[i].at;
            piece.highClosed = !strict && !cuts[i].pole;
        }
        pieces.push_back(piece);
    }
    if (!strict) {
        for (const auto& c : cuts) {
            if (c.pole) continue;
            IntervalPiece dot;
            dot.lo = dot.hi = c.at;
            dot.lowClosed = dot.highClosed = true;
            dot.point = true;
            pieces.push_back(dot);
        }
    }
    if (pieces.empty()) return "\\varnothing";

    std::stable_sort(pieces.begin(), pieces.end(),
                     [](const IntervalPiece& a, const IntervalPiece& b) {
        if (a.unboundedLow != b.unboundedLow) return a.unboundedLow;
        if (!a.unboundedLow && !sameValue(a.lo, b.lo))
            return approx(a.lo) < approx(b.lo);
        if (a.unboundedHigh != b.unboundedHigh) return !a.unboundedHigh;
        if (!a.unboundedHigh && !sameValue(a.hi, b.hi))
            return approx(a.hi) < approx(b.hi);
        if (a.point != b.point) return a.point;
        if (a.lowClosed != b.lowClosed) return a.lowClosed;
        return a.highClosed && !b.highClosed;
    });

    std::vector<IntervalPiece> merged;
    for (const auto& piece : pieces) {
        if (merged.empty()) {
            merged.push_back(piece);
            continue;
        }
        IntervalPiece& last = merged.back();
        bool touch = false;
        if (last.unboundedHigh) {
            touch = true;
        } else if (!piece.unboundedLow) {
            if (sameValue(piece.lo, last.hi)) {
                touch = last.highClosed && piece.lowClosed;
            } else if (approx(piece.lo) < approx(last.hi)) {
                touch = true;
            }
        }
        if (!touch) {
            merged.push_back(piece);
            continue;
        }
        if (piece.unboundedHigh) {
            last.unboundedHigh = true;
        } else if (!last.unboundedHigh) {
            if (approx(last.hi) < approx(piece.hi) ||
                (sameValue(last.hi, piece.hi) && piece.highClosed)) {
                last.hi = piece.hi;
                last.highClosed = piece.highClosed;
            }
        }
        last.point = false;
    }

    std::string out;
    auto append = [&](const std::string& piece) {
        if (!out.empty()) out += " \\cup ";
        out += piece;
    };
    for (const auto& p : merged) {
        if (p.point) {
            append("\\{" + detail::latex(p.lo) + "\\}");
            continue;
        }
        std::string text;
        if (p.unboundedLow) text += "(-\\infty,";
        else text += std::string(p.lowClosed ? "[" : "(") +
                     detail::latex(p.lo) + ",";
        if (p.unboundedHigh) text += "\\infty)";
        else text += detail::latex(p.hi) +
                     std::string(p.highClosed ? "]" : ")");
        append(text);
    }
    return out.empty() ? "\\varnothing" : out;
}

std::string solvePolynomialInequality(const Ex& diff, const std::string& var,
                                      const std::string& relation) {
    std::vector<Ex> numFactors, denFactors;
    splitRationalFactors(ode::together(diff), &numFactors, &denFactors);
    Ex numerator = numFactors.empty() ? ode::Num(1) : ode::Mul(numFactors);
    Ex denominator = denFactors.empty() ? ode::Num(1) : ode::Mul(denFactors);
    return signChartSet(numerator, denominator, var, relation);
}

void collectAbsAtoms(const Ex& e, std::vector<Ex>* atoms) {
    if (!e) return;
    if (e->isFunc("abs") && e->args.size() == 1) {
        const std::string key = ode::toPlain(e);
        for (const auto& a : *atoms)
            if (ode::toPlain(a) == key) return;
        atoms->push_back(e);
        return;
    }
    for (const auto& a : e->args) collectAbsAtoms(a, atoms);
}

// |u| < k, |u| <= k, |u| > k, |u| >= k reduce to a polynomial inequality in
// u through u^2 < k^2 and its variants.  That keeps the exact sign chart and
// avoids intersecting interval sets.  Only a single absolute value with a
// constant offset is accepted; anything else falls through to the generic
// path, which reports exact.unsupported_inequality instead of guessing.
bool solveAbsInequality(const SolveRequest& req, const Ex& f,
                        const std::string& var, const std::string& relation,
                        SolveOutcome* out) {
    std::vector<Ex> atoms;
    collectAbsAtoms(f, &atoms);
    if (atoms.size() != 1) return false;
    Ex t = ode::Sym("__a");
    Ex sub = ode::simplifyStrong(ode::substituteSubexpr(f, atoms[0], t));
    if (!sub || ode::dependsOn(sub, var)) return false;
    Poly p;
    if (!ode::toPoly(ode::expand(sub), "__a", p) || p.deg() != 1) return false;
    const Rational A = p.c[1], B = p.c[0];
    if (A.isZero()) return false;

    const Rational k = -B / A;
    bool greater = relation == ">" || relation == ">=";
    const bool strict = relation == ">" || relation == "<";
    if (A.isNeg()) greater = !greater;

    const Ex& arg = atoms[0]->args[0];
    const Ex square = ode::Pow(arg, ode::Num(2));
    std::string set;
    if (greater) {
        if (k.isNeg() || (k.isZero() && !strict)) {
            // |u| >= 0 holds wherever u is defined; the sign chart on u^2
            // removes poles such as the one in |1/x| >= 0.
            set = solvePolynomialInequality(square, var, ">=");
        } else if (k.isZero()) {
            set = solvePolynomialInequality(square, var, ">");
        } else {
            const Ex diff = ode::expand(ode::Add(square, ode::Num(-(k * k))));
            set = solvePolynomialInequality(diff, var, strict ? ">" : ">=");
        }
    } else {
        if (k.isNeg()) {
            set = "\\varnothing";
        } else if (k.isZero()) {
            set = strict ? "\\varnothing"
                         : solvePolynomialInequality(ode::expand(square), var, "<=");
        } else {
            const Ex diff = ode::expand(ode::Add(square, ode::Num(-(k * k))));
            set = solvePolynomialInequality(diff, var, strict ? "<" : "<=");
        }
    }
    if (set.empty()) return false;

    out->handled = true;
    out->numeric_only = false;
    out->closed_form = true;
    out->solution_set = set;
    out->result_expr = set;
    out->result_latex = set;
    out->result_ir = *detail::irFromExpr(ode::Num(0));
    detail::addStep(*out, "Absolute value branches", set, "solveset.inequality_abs");
    return true;
}

// Equations that are rational in a single radical with an affine base, such
// as 1/sqrt(x) = 2 or x*sqrt(x) = 8.  Writing base(x) = t^q turns every
// fractional power into an integer power, so the equation becomes rational in
// t.  Candidates are mapped back through x = (t^q - intercept)/slope and are
// still verified against the original equation by the caller.
//
// Returns true only when the substitution applied and the polynomial in t was
// solved completely; an empty root list is then a genuine empty solution set.
bool solveRadicalSubstitution(const Ex& f, const std::string& var,
                              std::vector<Ex>* roots) {
    struct RadicalAtom {
        Ex atom;
        Rational exponent;
        Ex base;
    };
    std::vector<RadicalAtom> atoms;
    std::function<void(const Ex&)> collect = [&](const Ex& e) {
        if (!e) return;
        if (e->isPow() && e->args.size() == 2 && e->args[1]->isNum() &&
            !e->args[1]->num.isInt() && ode::dependsOn(e->args[0], var)) {
            atoms.push_back({e, e->args[1]->num, e->args[0]});
            // Nested radicals are outside this single-base substitution.
            return;
        }
        for (const auto& a : e->args) collect(a);
    };
    collect(f);
    if (atoms.empty()) return false;

    // Every radical must share the same base, and that base must be affine so
    // the substitution can be inverted exactly.
    const Ex base = atoms.front().base;
    Poly basePoly;
    if (!ode::toPoly(ode::expand(base), var, basePoly) || basePoly.deg() != 1)
        return false;
    for (const auto& a : atoms)
        if (!sameValue(a.base, base)) return false;

    long long q = 1;
    for (const auto& a : atoms) {
        const long long d = a.exponent.d;
        if (d < 2 || d > 6) return false;
        q = std::lcm(q, d);
        if (q > 6) return false;
    }

    // A fresh symbol keeps the substitution separate from the variable and
    // from any parameter already in the equation.
    std::vector<std::string> symbols;
    ode::collectSymbols(f, symbols);
    std::string tName = "t";
    for (int suffix = 0;
         std::find(symbols.begin(), symbols.end(), tName) != symbols.end();
         ++suffix)
        tName = "t" + std::to_string(suffix + 1);
    const Ex t = ode::Sym(tName);

    // base^(p/q) becomes t^p because base = t^q on this branch.
    Ex substituted = f;
    for (const auto& a : atoms) {
        const long long p = a.exponent.n * (q / a.exponent.d);
        substituted = ode::substituteSubexpr(
            substituted, a.atom, ode::Pow(t, ode::Num(p)));
    }
    const Ex inverse = ode::expand(ode::Mul(
        ode::Add(ode::Pow(t, ode::Num(q)), ode::Num(-basePoly.c[0])),
        ode::Pow(ode::Num(basePoly.c[1]), ode::Num(-1))));
    substituted =
        ode::simplifyStrong(ode::substitute(substituted, var, inverse));

    std::vector<Ex> numFactors, denFactors;
    splitRationalFactors(ode::together(substituted), &numFactors, &denFactors);
    const Ex numerator =
        numFactors.empty() ? ode::Num(1) : ode::Mul(numFactors);
    const Ex denominator =
        denFactors.empty() ? ode::Num(1) : ode::Mul(denFactors);
    Poly poly;
    if (!ode::toPoly(ode::expand(numerator), tName, poly)) return false;
    // Only degrees one through three have a complete exact method here.
    if (poly.deg() < 1 || poly.deg() > 3) return false;

    std::vector<Ex> tRoots;
    if (poly.deg() == 1) {
        tRoots.push_back(ode::Num(-poly.c[0] / poly.c[1]));
    } else if (poly.deg() == 2) {
        tRoots = ode::solveQuadraticExact(poly.c[2], poly.c[1], poly.c[0]);
    } else {
        tRoots = ode::solvePoly(numerator, tName, 3);
        if (tRoots.empty())
            tRoots = solveCubic(poly.c[3], poly.c[2], poly.c[1], poly.c[0]);
        if (tRoots.empty()) return false;
    }

    for (const auto& r : tRoots) {
        // A pole in t is not a solution of the original equation.
        if (isZeroExact(ode::substitute(denominator, tName, r))) continue;
        roots->push_back(
            ode::simplifyStrong(ode::substitute(inverse, tName, r)));
    }
    return true;
}

} // namespace solveset_detail

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility pop
#endif

} // namespace calc_kernel
