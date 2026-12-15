// Fragment of discrete.cpp — compiled in the same translation unit, so
// linkage and behavior are unchanged.
// ---------------------------------------------------------------- recurrences

bool linearRecurrenceNth(const std::vector<Rational>& coefficients,
                         const std::vector<Rational>& initial,
                         unsigned long long n, Rational* out) {
    if (!out || coefficients.empty() || initial.size() != coefficients.size())
        return false;
    const std::size_t k = coefficients.size();
    if (n < k) {
        *out = initial[static_cast<std::size_t>(n)];
        return true;
    }
    try {
        Poly result(k, Rational(0));
        result[0] = Rational(1);
        Poly base(k, Rational(0));
        if (k == 1)
            base[0] = coefficients[0];
        else
            base[1] = Rational(1);
        unsigned long long exponent = n;
        while (exponent != 0) {
            if (exponent & 1ULL)
                result = multiplyReduce(result, base, coefficients);
            exponent >>= 1;
            if (exponent != 0) base = multiplyReduce(base, base, coefficients);
        }
        Rational value(0);
        for (std::size_t i = 0; i < k; ++i)
            value = value + result[i] * initial[i];
        *out = value;
        return true;
    } catch (const std::exception&) {
        return false;
    }
}

namespace {

// ------------------------------------------------ complex root factors
//
// rationalRoots() only reports rational roots.  When the characteristic
// polynomial still has degree >= 2 after those roots are removed, the rest is
// split into exact monic quadratic factors.  A quadratic with a negative
// discriminant contributes a conjugate pair r e^{±iθ}; its general solution is
// r^n (A cos nθ + B sin nθ), lifted by n^t for a repeated factor.  The
// constants A and B are recovered numerically from the initial values because
// they are usually irrational, while the roots and the exponent r stay exact.

struct QuadraticFactor {
    Rational b, c;
    int multiplicity{1};
};

bool deflateQuadratic(std::vector<long long>* polynomial, long long b,
                      long long c) {
    const int n = static_cast<int>(polynomial->size()) - 1;
    if (n < 2) return false;
    std::vector<Rational> quotient(static_cast<std::size_t>(n) - 1,
                                   Rational(0));
    quotient[static_cast<std::size_t>(n) - 2] = Rational((*polynomial)[n]);
    if (n >= 3)
        quotient[static_cast<std::size_t>(n) - 3] =
            Rational((*polynomial)[n - 1]) -
            Rational(b) * quotient[static_cast<std::size_t>(n) - 2];
    for (int i = n - 2; i >= 2; --i)
        quotient[static_cast<std::size_t>(i) - 2] =
            Rational((*polynomial)[static_cast<std::size_t>(i)]) -
            Rational(b) * quotient[static_cast<std::size_t>(i) - 1] -
            Rational(c) * quotient[static_cast<std::size_t>(i)];
    Rational first = Rational((*polynomial)[1]) -
                     Rational(b) * quotient[0];
    if (quotient.size() >= 2)
        first = first - Rational(c) * quotient[1];
    const Rational zeroth =
        Rational((*polynomial)[0]) - Rational(c) * quotient[0];
    if (!first.isZero() || !zeroth.isZero()) return false;
    std::vector<long long> next;
    if (!integerCoefficients(quotient, &next)) return false;
    if (!next.empty() && next.back() < 0)
        for (long long& value : next) value = ode::negatedOrThrow(value);
    *polynomial = std::move(next);
    return true;
}

// Durand–Kerner on the monic integer polynomial after the rational roots are
// gone.  The roots are only used to guess a factor; every guess is verified by
// the exact synthetic division above before it is accepted.
bool numericPolynomialRoots(const std::vector<long long>& polynomial,
                            std::vector<std::complex<double>>* roots) {
    const int n = static_cast<int>(polynomial.size()) - 1;
    if (n < 1) return false;
    double largest = 0;
    for (int i = 0; i < n; ++i)
        largest = std::max(largest, std::fabs(static_cast<double>(polynomial[static_cast<std::size_t>(i)])));
    if (largest > 1e6) return false;
    const double radius = 1.0 + largest;
    roots->assign(static_cast<std::size_t>(n), {});
    for (int i = 0; i < n; ++i) {
        const double angle = 2.0 * 3.14159265358979323846 *
                                 static_cast<double>(i) /
                                 static_cast<double>(n) +
                             0.4;
        (*roots)[static_cast<std::size_t>(i)] =
            std::polar(radius, angle);
    }
    auto evaluate = [&](const std::complex<double>& z) {
        std::complex<double> value(0, 0);
        for (int i = n; i >= 0; --i)
            value = value * z +
                    static_cast<double>(polynomial[static_cast<std::size_t>(i)]);
        return value;
    };
    for (int iteration = 0; iteration < 500; ++iteration) {
        double largestStep = 0;
        for (int i = 0; i < n; ++i) {
            std::complex<double> denominator(1, 0);
            for (int j = 0; j < n; ++j) {
                if (i == j) continue;
                denominator *= (*roots)[static_cast<std::size_t>(i)] -
                               (*roots)[static_cast<std::size_t>(j)];
            }
            if (std::abs(denominator) < 1e-300) continue;
            const std::complex<double> delta =
                evaluate((*roots)[static_cast<std::size_t>(i)]) / denominator;
            (*roots)[static_cast<std::size_t>(i)] -= delta;
            largestStep = std::max(largestStep, std::abs(delta));
        }
        if (largestStep < 1e-12 * (1.0 + radius)) break;
    }
    return true;
}

bool factorCharacteristic(const Poly& polynomial,
                          std::vector<Root>* linear,
                          std::vector<QuadraticFactor>* quadratics) {
    linear->clear();
    quadratics->clear();
    std::vector<long long> p;
    if (!integerCoefficients(polynomial, &p)) return false;
    while (p.size() > 1 && p.back() == 0) p.pop_back();
    // A zero characteristic root is refused later, but it still has to be
    // factored out so the remaining polynomial is complete.
    while (p.size() > 1 && p.front() == 0) {
        linear->push_back({Rational(0), 1});
        p.erase(p.begin());
    }
    // Rational roots are exact and cheap; repeated roots are common.
    while (p.size() > 2) {
        const long long a0 = p.front();
        const long long an = p.back();
        if (a0 == 0 || an == 0) return false;
        bool found = false;
        const std::vector<long long> numerators = divisorsOf(a0);
        const std::vector<long long> denominators = divisorsOf(an);
        for (long long numerator : numerators) {
            if (numerator == 0) continue;
            for (long long denominator : denominators) {
                if (denominator == 0) continue;
                for (int sign = -1; sign <= 1; sign += 2) {
                    const Rational candidate(sign * numerator, denominator);
                    if (!evalIntegerPoly(p, candidate).isZero()) continue;
                    int multiplicity = 0;
                    while (p.size() > 1 &&
                           evalIntegerPoly(p, candidate).isZero() &&
                           deflateIntegerPoly(&p, candidate))
                        ++multiplicity;
                    if (multiplicity == 0) return false;
                    linear->push_back({candidate, multiplicity});
                    found = true;
                    break;
                }
                if (found) break;
            }
            if (found) break;
        }
        if (!found) break;
    }
    if (p.size() == 2) {
        linear->push_back({Rational(-p[0], p[1]), 1});
        return true;
    }
    if (p.size() <= 1) return true;
    while (p.size() > 1) {
        if (p.size() == 2) {
            linear->push_back({Rational(-p[0], p[1]), 1});
            return true;
        }
        if (p.size() == 3) {
            const long long b = p[1], c = p[0];
            if (!deflateQuadratic(&p, b, c)) {
                // The leading coefficient of a non-monic remainder cannot be
                // a monic factor; report it honestly instead of guessing.
                return false;
            }
            quadratics->push_back({Rational(b), Rational(c), 1});
            continue;
        }
        std::vector<std::complex<double>> roots;
        if (!numericPolynomialRoots(p, &roots)) return false;
        bool found = false;
        // A real root that survived the rational search must be irrational;
        // it is paired with another real root below.  Try exact rational
        // candidates anyway in case rounding hid one.
        for (const auto& root : roots) {
            if (std::fabs(root.imag()) > 1e-7 * (1.0 + std::fabs(root.real())))
                continue;
            const long long candidate = std::llround(root.real());
            if (!evalIntegerPoly(p, Rational(candidate)).isZero()) continue;
            int multiplicity = 0;
            while (p.size() > 1 &&
                   evalIntegerPoly(p, Rational(candidate)).isZero() &&
                   deflateIntegerPoly(&p, Rational(candidate)))
                ++multiplicity;
            if (multiplicity == 0) return false;
            linear->push_back({Rational(candidate), multiplicity});
            found = true;
            break;
        }
        if (found) continue;
        for (std::size_t i = 0; i < roots.size() && !found; ++i) {
            for (std::size_t j = i + 1; j < roots.size() && !found; ++j) {
                const std::complex<double> left = roots[i], right = roots[j];
                const double scale =
                    1.0 + std::max(std::abs(left), std::abs(right));
                const double tolerance = 1e-7 * scale;
                const bool bothReal =
                    std::fabs(left.imag()) < tolerance &&
                    std::fabs(right.imag()) < tolerance;
                const bool conjugate =
                    std::fabs(left.imag() + right.imag()) < tolerance &&
                    std::fabs(left.real() - right.real()) < tolerance;
                if (!bothReal && !conjugate) continue;
                const double sum = -(left.real() + right.real());
                const double product = (left * right).real();
                const long long b = std::llround(sum);
                const long long c = std::llround(product);
                const double sumScale = 1.0 + std::fabs(sum);
                const double productScale = 1.0 + std::fabs(product);
                if (std::fabs(sum - static_cast<double>(b)) > 1e-4 * sumScale ||
                    std::fabs(product - static_cast<double>(c)) >
                        1e-4 * productScale)
                    continue;
                if (!deflateQuadratic(&p, b, c)) continue;
                quadratics->push_back({Rational(b), Rational(c), 1});
                found = true;
            }
        }
        if (found) continue;
        // Repeated quadratic factors make Durand–Kerner split a double root
        // into a small cloud, so the pair test can miss it.  Fall back to an
        // exact bounded search over integer quadratic factors; the product c
        // must divide the constant term and a complex factor needs |b| < 2√c.
        const long long constant = p.front();
        if (constant != 0 && std::llabs(constant) <= 1000000) {
            for (long long magnitude : divisorsOf(std::llabs(constant))) {
                if (magnitude == 0) continue;
                for (int sign = -1; sign <= 1 && !found; sign += 2) {
                    const long long c = sign * magnitude;
                    const long long bound = std::min<long long>(
                        2000, 2 * static_cast<long long>(
                                   std::sqrt(static_cast<double>(
                                       std::llabs(c)))) +
                                 8);
                    for (long long b = -bound; b <= bound; ++b) {
                        if (!deflateQuadratic(&p, b, c)) continue;
                        quadratics->push_back(
                            {Rational(b), Rational(c), 1});
                        found = true;
                        break;
                    }
                }
                if (found) break;
            }
        }
        if (!found) return false;
    }
    return true;
}

struct BasisTerm {
    enum Kind { RationalRoot, RealSurd, ComplexCos, ComplexSin };
    Kind kind{RationalRoot};
    Rational root;
    Rational b, c;
    int sign{1};
    int power{0};
};

bool numericBasisValue(const BasisTerm& term, long long n, double* out) {
    const double power = std::pow(static_cast<double>(n), term.power);
    if (term.kind == BasisTerm::RationalRoot) {
        *out = power * std::pow(term.root.toDouble(), static_cast<double>(n));
        return true;
    }
    if (term.kind == BasisTerm::RealSurd) {
        const long double disc =
            static_cast<long double>(term.b.toDouble()) *
                static_cast<long double>(term.b.toDouble()) -
            4.0L * static_cast<long double>(term.c.toDouble());
        if (!(disc > 0.0L)) return false;
        const long double root =
            (-static_cast<long double>(term.b.toDouble()) +
             static_cast<long double>(term.sign) * std::sqrt(disc)) /
            2.0L;
        *out = power * std::pow(static_cast<double>(root),
                                static_cast<double>(n));
        return std::isfinite(*out);
    }
    const long double disc =
        static_cast<long double>(term.b.toDouble()) *
            static_cast<long double>(term.b.toDouble()) -
        4.0L * static_cast<long double>(term.c.toDouble());
    if (!(disc < 0.0L)) return false;
    const long double radius = std::sqrt(
        static_cast<long double>(term.c.toDouble()));
    const long double angle =
        std::acos(-static_cast<long double>(term.b.toDouble()) /
                  (2.0L * radius));
    const double envelope =
        power * std::pow(static_cast<double>(radius), static_cast<double>(n));
    const double trig = term.kind == BasisTerm::ComplexCos
                            ? std::cos(static_cast<double>(n) *
                                       static_cast<double>(angle))
                            : std::sin(static_cast<double>(n) *
                                       static_cast<double>(angle));
    *out = envelope * trig;
    return std::isfinite(*out);
}

bool solveNumericSystem(std::vector<std::vector<double>> matrix,
                        std::vector<double> rhs, std::vector<double>* out) {
    const std::size_t n = matrix.size();
    if (n == 0 || rhs.size() != n) return false;
    for (std::size_t column = 0; column < n; ++column) {
        std::size_t pivot = column;
        for (std::size_t row = column + 1; row < n; ++row)
            if (std::fabs(matrix[row][column]) >
                std::fabs(matrix[pivot][column]))
                pivot = row;
        if (std::fabs(matrix[pivot][column]) < 1e-12) return false;
        std::swap(matrix[pivot], matrix[column]);
        std::swap(rhs[pivot], rhs[column]);
        for (std::size_t row = 0; row < n; ++row) {
            if (row == column) continue;
            const double factor = matrix[row][column] / matrix[column][column];
            if (factor == 0.0) continue;
            for (std::size_t k = column; k < n; ++k)
                matrix[row][k] -= factor * matrix[column][k];
            rhs[row] -= factor * rhs[column];
        }
    }
    out->assign(n, 0.0);
    for (std::size_t i = 0; i < n; ++i) {
        const double value = rhs[i] / matrix[i][i];
        if (!std::isfinite(value)) return false;
        (*out)[i] = value;
    }
    return true;
}

ode::Ex rationalConstant(double value) {
    return ode::Num(Rational::fromDouble(value, 1000000LL));
}

ClosedForm complexFactorClosedForm(const std::vector<Rational>& initial,
                                   const std::vector<BasisTerm>& basis) {
    ClosedForm form;
    const std::size_t k = initial.size();
    if (basis.size() != k || k == 0) return form;
    std::vector<std::vector<double>> matrix(
        k, std::vector<double>(k, 0.0));
    std::vector<double> rhs(k, 0.0);
    for (std::size_t n = 0; n < k; ++n) {
        for (std::size_t j = 0; j < k; ++j) {
            double value = 0;
            if (!numericBasisValue(basis[j], static_cast<long long>(n),
                                   &value))
                return form;
            matrix[n][j] = value;
        }
        rhs[n] = initial[n].toDouble();
    }
    std::vector<double> constants;
    if (!solveNumericSystem(std::move(matrix), std::move(rhs), &constants))
        return form;
    const ode::Ex nSym = ode::Sym("n");
    std::vector<ode::Ex> terms;
    for (std::size_t j = 0; j < k; ++j) {
        if (std::fabs(constants[j]) < 1e-13) continue;
        ode::Ex coefficient;
        try {
            coefficient = rationalConstant(constants[j]);
        } catch (const std::exception&) {
            return ClosedForm{};
        }
        ode::Ex term = coefficient;
        if (basis[j].power > 0)
            term = ode::Mul(term, powN(nSym, basis[j].power));
        if (basis[j].kind == BasisTerm::RationalRoot) {
            if (!basis[j].root.isOne())
                term = ode::Mul(term,
                                ode::Pow(ode::Num(basis[j].root), nSym));
        } else if (basis[j].kind == BasisTerm::RealSurd) {
            const Rational disc = basis[j].b * basis[j].b -
                                  Rational(4) * basis[j].c;
            const ode::Ex root = ode::Mul(
                ode::Num(Rational(1, 2)),
                ode::Add({ode::Num(-basis[j].b),
                          ode::Mul(ode::Num(basis[j].sign),
                                   ode::Sqrt(ode::Num(disc)))}));
            term = ode::Mul(term, ode::Pow(root, nSym));
        } else {
            const ode::Ex radius = ode::Sqrt(ode::Num(basis[j].c));
            const ode::Ex cosine = ode::Mul(
                ode::Num(basis[j].b / Rational(-2)),
                ode::Pow(radius, ode::Num(-1)));
            const ode::Ex angle = ode::Fn("acos", {cosine});
            const ode::Ex body = ode::Fn(
                basis[j].kind == BasisTerm::ComplexCos ? "cos" : "sin",
                {ode::Mul(nSym, angle)});
            term = ode::Mul(term, ode::Pow(radius, nSym));
            term = ode::Mul(term, body);
        }
        terms.push_back(term);
    }
    form.expression =
        terms.empty() ? ode::Num(0) : ode::simplify(ode::Add(terms));
    if (!form.expression) return ClosedForm{};
    form.ok = true;
    form.plain = ode::toPlain(form.expression);
    form.latex = ode::toLatex(form.expression);
    form.note = "quadratic_factors";
    return form;
}

}  // namespace

ClosedForm solveLinearRecurrence(const std::vector<Rational>& coefficients,
                                 const std::vector<Rational>& initial) {
    ClosedForm form;
    try {
    if (coefficients.empty() || initial.size() != coefficients.size())
        return form;
    const std::size_t k = coefficients.size();
    // Characteristic polynomial in ascending order:
    // x^k - c0*x^(k-1) - ... - c_{k-1}.
    Poly characteristic(k + 1, Rational(0));
    characteristic[k] = Rational(1);
    for (std::size_t i = 0; i < k; ++i)
        characteristic[k - 1 - i] = -coefficients[i];

    const auto roots = rationalRoots(characteristic);
    if (!rationalRootsComplete(roots, static_cast<int>(k))) {
        // One irreducible quadratic factor is still solvable exactly.
        if (k == 2) {
            const Rational a = characteristic[2];
            const Rational b = characteristic[1];
            const Rational c = characteristic[0];
            const Rational disc = b * b - Rational(4) * a * c;
            if (disc.isNeg()) {
                // Complex conjugate pair r e^{±iθ}: a_n = r^n (C cos nθ +
                // D sin nθ).  cos θ = α/r with α = -b/(2a), so the angle is
                // acos(-p/2 / r); acos takes one argument only.
                const Rational q = c / a;
                const Rational p = b / a;
                if (q.isZero() || q.isNeg()) return form;
                const ode::Ex r = ode::Sqrt(ode::Num(q));
                const ode::Ex cosTheta = ode::Mul(
                    ode::Num(p / Rational(-2)), ode::Pow(r, ode::Num(-1)));
                const ode::Ex theta = ode::Fn("acos", {cosTheta});
                const ode::Ex c1 = ode::Num(initial[0]);
                const ode::Ex c2 = ode::simplify(ode::Mul(
                    ode::Add(ode::Mul(ode::Num(initial[1]),
                                      ode::Pow(r, ode::Num(-1))),
                             ode::Mul(ode::Num(-1), ode::Mul(c1, ode::Fn("cos", {theta})))),
                    ode::Pow(ode::Fn("sin", {theta}), ode::Num(-1))));
                const ode::Ex nSym = ode::Sym("n");
                ode::Ex body = ode::Add(
                    ode::Mul(c1, ode::Fn("cos", {ode::Mul(nSym, theta)})),
                    ode::Mul(c2, ode::Fn("sin", {ode::Mul(nSym, theta)})));
                form.expression =
                    ode::simplify(ode::Mul(ode::Pow(r, nSym), body));
                form.ok = form.expression != nullptr;
                if (form.ok) {
                    form.plain = ode::toPlain(form.expression);
                    form.latex = ode::toLatex(form.expression);
                    form.note = "complex_conjugate_roots";
                }
                return form;
            }
            const auto quad = ode::solveQuadraticExact(a, b, c);
            if (quad.size() == 2) {
                const ode::Ex r1 = quad[0], r2 = quad[1];
                const ode::Ex a0 = ode::Num(initial[0]);
                const ode::Ex a1 = ode::Num(initial[1]);
                const ode::Ex den = ode::Add(r1, ode::Mul(ode::Num(-1), r2));
                const ode::Ex c1 = ode::simplify(ode::Mul(
                    ode::Add(a1, ode::Mul(ode::Num(-1), ode::Mul(a0, r2))), ode::Pow(den, ode::Num(-1))));
                const ode::Ex c2 = ode::simplify(ode::Mul(
                    ode::Add(ode::Mul(a0, r1), ode::Mul(ode::Num(-1), a1)), ode::Pow(den, ode::Num(-1))));
                const ode::Ex nSym = ode::Sym("n");
                form.expression = ode::simplify(ode::Add(
                    ode::Mul(c1, ode::Pow(r1, nSym)),
                    ode::Mul(c2, ode::Pow(r2, nSym))));
                form.ok = form.expression != nullptr;
                if (form.ok) {
                    form.plain = ode::toPlain(form.expression);
                    form.latex = ode::toLatex(form.expression);
                    form.note = "quadratic_roots";
                }
                return form;
            }
        }
        // Any order: split the remaining characteristic polynomial into exact
        // quadratic factors and solve the confluent basis numerically.
        std::vector<Root> linear;
        std::vector<QuadraticFactor> quadratics;
        if (!factorCharacteristic(characteristic, &linear, &quadratics))
            return form;
        // The same irreducible factor can be found once per power; merge it
        // into one entry with the right multiplicity so the basis stays
        // independent (duplicate columns make the confluent system singular).
        std::vector<QuadraticFactor> merged;
        for (const QuadraticFactor& factor : quadratics) {
            bool combined = false;
            for (QuadraticFactor& seen : merged) {
                if (seen.b == factor.b && seen.c == factor.c) {
                    seen.multiplicity += factor.multiplicity;
                    combined = true;
                    break;
                }
            }
            if (!combined) merged.push_back(factor);
        }
        quadratics = std::move(merged);
        std::vector<BasisTerm> basis;
        int total = 0;
        for (const Root& root : linear) {
            if (root.value.isZero()) return form;
            for (int t = 0; t < root.multiplicity; ++t) {
                BasisTerm term;
                term.kind = BasisTerm::RationalRoot;
                term.root = root.value;
                term.power = t;
                basis.push_back(term);
                ++total;
            }
        }
        for (const QuadraticFactor& factor : quadratics) {
            const Rational disc =
                factor.b * factor.b - Rational(4) * factor.c;
            if (disc.isZero()) {
                const Rational root = factor.b / Rational(-2);
                if (root.isZero()) return form;
                for (int t = 0; t < 2 * factor.multiplicity; ++t) {
                    BasisTerm term;
                    term.kind = BasisTerm::RationalRoot;
                    term.root = root;
                    term.power = t;
                    basis.push_back(term);
                    ++total;
                }
            } else if (disc.isNeg()) {
                if (!(Rational(0) < factor.c)) return form;
                for (int t = 0; t < factor.multiplicity; ++t) {
                    for (int trigonometric = 0; trigonometric < 2;
                         ++trigonometric) {
                        BasisTerm term;
                        term.kind = trigonometric == 0
                                        ? BasisTerm::ComplexCos
                                        : BasisTerm::ComplexSin;
                        term.b = factor.b;
                        term.c = factor.c;
                        term.power = t;
                        basis.push_back(term);
                        ++total;
                    }
                }
            } else {
                for (int t = 0; t < factor.multiplicity; ++t) {
                    for (int sign = -1; sign <= 1; sign += 2) {
                        BasisTerm term;
                        term.kind = BasisTerm::RealSurd;
                        term.b = factor.b;
                        term.c = factor.c;
                        term.sign = sign;
                        term.power = t;
                        basis.push_back(term);
                        ++total;
                    }
                }
            }
        }
        if (total != static_cast<int>(k)) return form;
        return complexFactorClosedForm(initial, basis);
    }

    // Refuse a zero root: 0^n needs a piecewise Kronecker convention.
    for (const auto& root : roots)
        if (root.value.isZero()) return form;

    // Build the basis n^t r^n for every root and multiplicity, evaluate it at
    // n = 0..k-1 and solve the Vandermonde system exactly.
    struct Basis { Rational root; int power; };
    std::vector<Basis> basis;
    for (const auto& root : roots)
        for (int t = 0; t < root.multiplicity; ++t)
            basis.push_back({root.value, t});
    if (basis.size() != k) return form;

    Matrix system(k, std::vector<Rational>(k, Rational(0)));
    std::vector<Rational> rhs(k, Rational(0));
    for (std::size_t n = 0; n < k; ++n) {
        for (std::size_t j = 0; j < k; ++j) {
            Rational value(1);
            for (int t = 0; t < basis[j].power; ++t) value = value * Rational(static_cast<long long>(n));
            Rational power(1);
            for (std::size_t e = 0; e < n; ++e) power = power * basis[j].root;
            system[n][j] = value * power;
        }
        rhs[n] = initial[n];
    }
    std::vector<Rational> constants;
    if (!solveRationalSystem(std::move(system), std::move(rhs), &constants))
        return form;

    const ode::Ex nSym = ode::Sym("n");
    std::vector<ode::Ex> terms;
    for (std::size_t j = 0; j < k; ++j) {
        if (constants[j].isZero()) continue;
        ode::Ex term = ode::Num(constants[j]);
        if (basis[j].power > 0)
            term = ode::Mul(term, powN(nSym, basis[j].power));
        if (!basis[j].root.isOne())
            term = ode::Mul(term, ode::Pow(ode::Num(basis[j].root), nSym));
        terms.push_back(term);
    }
    form.expression = terms.empty() ? ode::Num(0) : ode::simplify(ode::Add(terms));
    if (!form.expression) return form;
    form.ok = true;
    form.plain = ode::toPlain(form.expression);
    form.latex = ode::toLatex(form.expression);
    form.note = "rational_roots";
    return form;
    } catch (const std::exception&) {
        // A characteristic value outside int64 has no exact closed form here.
        return ClosedForm{};
    }
}

namespace {

Rational rationalPower(const Rational& base, long long exponent) {
    Rational result(1);
    const long long magnitude = exponent < 0 ? -exponent : exponent;
    for (long long i = 0; i < magnitude; ++i) result = result * base;
    return exponent < 0 ? Rational(1) / result : result;
}

Rational binomialSmall(long long n, long long k) {
    if (n < 0 || k < 0 || k > n) return Rational(0);
    if (k > n - k) k = n - k;
    long long result = 1;
    for (long long i = 1; i <= k; ++i) result = result * (n - k + i) / i;
    return Rational(result);
}

// How often (x - root) divides x^k - c_1 x^{k-1} - ... - c_k.
int rootMultiplicity(const std::vector<Rational>& coefficients,
                     const Rational& root) {
    const std::size_t k = coefficients.size();
    std::vector<Rational> poly(k + 1, Rational(0));
    poly[0] = Rational(1);
    for (std::size_t i = 0; i < k; ++i) poly[i + 1] = -coefficients[i];
    int multiplicity = 0;
    while (poly.size() > 1) {
        const std::size_t degree = poly.size() - 1;
        std::vector<Rational> quotient(degree, Rational(0));
        quotient[0] = poly[0];
        for (std::size_t i = 1; i < degree; ++i)
            quotient[i] = poly[i] + root * quotient[i - 1];
        const Rational remainder = poly[degree] + root * quotient[degree - 1];
        if (!remainder.isZero()) break;
        poly = quotient;
        ++multiplicity;
    }
    return multiplicity;
}

Rational forcingPolynomial(const std::vector<Rational>& forcing, long long n) {
    Rational value(0);
    Rational power(1);
    for (const Rational& coefficient : forcing) {
        value = value + coefficient * power;
        power = power * Rational(n);
    }
    return value;
}

}  // namespace

bool solveForcedLinearRecurrence(
    const std::vector<Rational>& coefficients,
    const std::vector<Rational>& initial,
    const std::vector<Rational>& forcing, const Rational& base,
    ClosedForm* form, std::vector<Rational>* particular, int* shift) {
    if (!form || coefficients.empty() || initial.size() != coefficients.size() ||
        forcing.empty())
        return false;
    *form = ClosedForm{};
    if (particular) particular->clear();
    if (shift) *shift = 0;
    std::size_t degree = forcing.size();
    while (degree > 0 && forcing[degree - 1].isZero()) --degree;
    if (degree == 0) return false;
    --degree;
    const std::size_t k = coefficients.size();
    const int multiplicity = rootMultiplicity(coefficients, base);
    if (degree + static_cast<std::size_t>(multiplicity) > 40) return false;

    const std::size_t unknowns = degree + 1;
    Matrix system(unknowns, std::vector<Rational>(unknowns, Rational(0)));
    std::vector<Rational> rhs(unknowns, Rational(0));
    for (std::size_t q = 0; q <= degree; ++q) {
        rhs[q] = forcing[q];
        for (std::size_t j = 0; j <= degree; ++j) {
            const long long power =
                static_cast<long long>(j) + multiplicity;
            Rational value =
                (q == static_cast<std::size_t>(power)) ? Rational(1)
                                                       : Rational(0);
            for (std::size_t i = 1; i <= k; ++i) {
                const long long gap = power - static_cast<long long>(q);
                Rational term = coefficients[i - 1] *
                                rationalPower(base, -static_cast<long long>(i)) *
                                binomialSmall(power, static_cast<long long>(q)) *
                                rationalPower(Rational(static_cast<long long>(i)),
                                              gap);
                if (gap % 2 == 1) term = term * Rational(-1);
                value = value - term;
            }
            system[q][j] = value;
        }
    }
    std::vector<Rational> coefficientsOut;
    if (!solveRationalSystem(std::move(system), std::move(rhs),
                             &coefficientsOut))
        return false;

    auto particularAt = [&](long long n) {
        Rational poly(0);
        Rational power(1);
        for (std::size_t j = 0; j <= degree; ++j) {
            poly = poly + coefficientsOut[j] * power;
            power = power * Rational(n);
        }
        return poly * rationalPower(base, n) *
               rationalPower(Rational(n), multiplicity);
    };

    std::vector<Rational> homogeneousInitial(k, Rational(0));
    for (std::size_t j = 0; j < k; ++j)
        homogeneousInitial[j] =
            initial[j] - particularAt(static_cast<long long>(j));
    const ClosedForm homogeneous =
        solveLinearRecurrence(coefficients, homogeneousInitial);
    if (!homogeneous.ok) return false;

    const ode::Ex nSym = ode::Sym("n");
    ode::Ex polynomial = ode::Num(0);
    ode::Ex nPower = ode::Num(1);
    for (std::size_t j = 0; j <= degree; ++j) {
        polynomial = ode::Add(
            {polynomial, ode::Mul(ode::Num(coefficientsOut[j]), nPower)});
        nPower = ode::Mul(nPower, nSym);
    }
    ode::Ex term = polynomial;
    if (multiplicity > 0)
        term = ode::Mul(term, ode::Pow(nSym, ode::Num(multiplicity)));
    // 1^n is 1; printing it would clutter the closed form.
    if (!(base == Rational(1)))
        term = ode::Mul(term, ode::Pow(ode::Num(base), nSym));
    form->expression = ode::simplify(ode::Add({homogeneous.expression, term}));
    if (!form->expression) return false;
    form->ok = true;
    form->plain = ode::toPlain(form->expression);
    form->latex = ode::toLatex(form->expression);
    form->note = (homogeneous.note == "quadratic_factors")
                     ? "forced_quadratic_factors"
                     : "forced_particular_solution";
    if (particular) *particular = coefficientsOut;
    if (shift) *shift = multiplicity;
    return true;
}

bool linearRecurrenceTermsForced(
    const std::vector<Rational>& coefficients,
    const std::vector<Rational>& initial,
    const std::vector<Rational>& forcing, const Rational& base,
    unsigned long long count, std::vector<Rational>* out) {
    if (!out || coefficients.empty() || initial.size() != coefficients.size() ||
        forcing.empty())
        return false;
    const std::size_t k = coefficients.size();
    out->assign(static_cast<std::size_t>(count), Rational(0));
    Rational basePower(1);
    for (unsigned long long n = 0; n < count; ++n) {
        if (n < k) {
            (*out)[static_cast<std::size_t>(n)] =
                initial[static_cast<std::size_t>(n)];
            basePower = basePower * base;
            continue;
        }
        Rational value(0);
        for (std::size_t i = 0; i < k; ++i)
            value = value +
                    coefficients[i] *
                        (*out)[static_cast<std::size_t>(n - 1 - i)];
        value = value + forcingPolynomial(forcing, static_cast<long long>(n)) *
                            basePower;
        (*out)[static_cast<std::size_t>(n)] = value;
        basePower = basePower * base;
    }
    return true;
}

bool linearRecurrenceNthForced(
    const std::vector<Rational>& coefficients,
    const std::vector<Rational>& initial,
    const std::vector<Rational>& forcing, const Rational& base,
    unsigned long long n, Rational* out) {
    if (!out || coefficients.empty() || initial.size() != coefficients.size() ||
        forcing.empty())
        return false;
    const std::size_t k = coefficients.size();
    if (n < k) {
        *out = initial[static_cast<std::size_t>(n)];
        return true;
    }
    std::vector<Rational> window(k, Rational(0));
    Rational basePower(1);
    for (std::size_t i = 0; i < k; ++i) {
        window[i] = initial[i];
        basePower = basePower * base;
    }
    Rational value(0);
    for (unsigned long long m = k; m <= n; ++m) {
        value = Rational(0);
        for (std::size_t i = 0; i < k; ++i)
            value = value +
                    coefficients[i] *
                        window[(m - 1 - i) % k];
        value = value +
                forcingPolynomial(forcing, static_cast<long long>(m)) *
                    basePower;
        window[m % k] = value;
        basePower = basePower * base;
    }
    *out = value;
    return true;
}

std::vector<long long> berlekampMassey(const std::vector<long long>& sequence,
                                       long long modulus) {
    if (sequence.empty() || modulus <= 1) return {};
    std::vector<long long> C{1}, B{1};
    long long L = 0, m = 1, b = 1;
    for (std::size_t n = 0; n < sequence.size(); ++n) {
        long long d = sequence[n] % modulus;
        if (d < 0) d += modulus;
        for (long long i = 1; i <= L; ++i) {
            const long long ci = C[static_cast<std::size_t>(i)];
            const long long sn = sequence[n - static_cast<std::size_t>(i)] % modulus;
            const unsigned long long product = mulModUnsigned(
                static_cast<unsigned long long>(ci % modulus),
                static_cast<unsigned long long>((sn + modulus) % modulus),
                static_cast<unsigned long long>(modulus));
            // d and product are both below the modulus; their sum can exceed
            // LLONG_MAX for a large prime, so accumulate in unsigned space.
            d = static_cast<long long>(
                (static_cast<unsigned long long>(d) + product) %
                static_cast<unsigned long long>(modulus));
        }
        if (d == 0) {
            ++m;
            continue;
        }
        const std::vector<long long> T = C;
        long long inverse = 0;
        if (!modInverse(b, modulus, &inverse)) return {};
        const long long coef = static_cast<long long>(mulModUnsigned(
            static_cast<unsigned long long>(d),
            static_cast<unsigned long long>(inverse),
            static_cast<unsigned long long>(modulus)));
        C.resize(std::max(C.size(), B.size() + static_cast<std::size_t>(m)), 0);
        for (std::size_t j = 0; j < B.size(); ++j) {
            const long long sub = static_cast<long long>(mulModUnsigned(
                static_cast<unsigned long long>(coef),
                static_cast<unsigned long long>((B[j] % modulus + modulus) % modulus),
                static_cast<unsigned long long>(modulus)));
            long long value = C[j + static_cast<std::size_t>(m)] - sub;
            value %= modulus;
            if (value < 0) value += modulus;
            C[j + static_cast<std::size_t>(m)] = value;
        }
        if (2 * L <= static_cast<long long>(n)) {
            L = static_cast<long long>(n) + 1 - L;
            B = T;
            b = d;
            m = 1;
        } else {
            ++m;
        }
    }
    std::vector<long long> result(static_cast<std::size_t>(L));
    for (long long i = 1; i <= L; ++i) {
        long long value = -C[static_cast<std::size_t>(i)] % modulus;
        if (value < 0) value += modulus;
        result[static_cast<std::size_t>(i - 1)] = value;
    }
    return result;
}

std::vector<Rational> berlekampMasseyRational(
    const std::vector<Rational>& sequence) {
    if (sequence.empty()) return {};
    std::vector<Rational> C{Rational(1)}, B{Rational(1)};
    long long L = 0, m = 1;
    Rational b(1);
    for (std::size_t n = 0; n < sequence.size(); ++n) {
        Rational d = sequence[n];
        for (long long i = 1; i <= L; ++i)
            d = d + C[static_cast<std::size_t>(i)] *
                        sequence[n - static_cast<std::size_t>(i)];
        if (d.isZero()) {
            ++m;
            continue;
        }
        const std::vector<Rational> T = C;
        const Rational coef = d / b;
        C.resize(std::max(C.size(), B.size() + static_cast<std::size_t>(m)),
                 Rational(0));
        for (std::size_t j = 0; j < B.size(); ++j)
            C[j + static_cast<std::size_t>(m)] =
                C[j + static_cast<std::size_t>(m)] - coef * B[j];
        if (2 * L <= static_cast<long long>(n)) {
            L = static_cast<long long>(n) + 1 - L;
            B = T;
            b = d;
            m = 1;
        } else {
            ++m;
        }
    }
    std::vector<Rational> result(static_cast<std::size_t>(L));
    for (long long i = 1; i <= L; ++i)
        result[static_cast<std::size_t>(i - 1)] = -C[static_cast<std::size_t>(i)];
    return result;
}

bool recurrenceGeneratingFunction(
    const std::vector<Rational>& coefficients,
    const std::vector<Rational>& initial, std::vector<Rational>* p,
    std::vector<Rational>* q) {
    if (!p || !q || coefficients.empty() ||
        initial.size() != coefficients.size())
        return false;
    const std::size_t k = coefficients.size();
    q->assign(k + 1, Rational(0));
    (*q)[0] = Rational(1);
    for (std::size_t i = 0; i < k; ++i) (*q)[i + 1] = -coefficients[i];
    p->assign(k, Rational(0));
    for (std::size_t i = 0; i < k; ++i) {
        Rational value = initial[i];
        for (std::size_t j = 1; j <= i; ++j)
            value = value - coefficients[j - 1] * initial[i - j];
        (*p)[i] = value;
    }
    while (p->size() > 1 && p->back().isZero()) p->pop_back();
    return true;
}

namespace {

Poly multiplyPolynomials(const Poly& a, const Poly& b) {
    if (a.empty() || b.empty()) return Poly{Rational(0)};
    Poly out(a.size() + b.size() - 1, Rational(0));
    for (std::size_t i = 0; i < a.size(); ++i) {
        if (a[i].isZero()) continue;
        for (std::size_t j = 0; j < b.size(); ++j)
            out[i + j] = out[i + j] + a[i] * b[j];
    }
    return out;
}

} // namespace

bool partialFractionDecomposition(const std::vector<Rational>& numerator,
                                  const std::vector<Rational>& denominator,
                                  std::vector<PartialFractionTerm>* terms) {
    if (!terms) return false;
    terms->clear();
    if (denominator.empty() || denominator[0].isZero()) return false;
    try {
        Poly p = numerator.empty() ? Poly{Rational(0)} : numerator;
        Poly q = denominator;
        // Normalise Q(0) = 1 so the expansion is in powers of (1 - r x).
        const Rational scale = q[0];
        if (!scale.isOne()) {
            for (auto& c : p) c = c / scale;
            for (auto& c : q) c = c / scale;
        }
        while (p.size() > 1 && p.back().isZero()) p.pop_back();
        while (q.size() > 1 && q.back().isZero()) q.pop_back();
        const std::size_t degree = q.size() - 1;
        if (degree == 0 || p.size() > degree) return false;

        // Q splits over the rationals exactly when the rational-root search
        // accounts for every factor.  Each x-root becomes the pole r = 1/x of
        // a factor (1 - r x).
        const auto roots = rationalRoots(q);
        if (!rationalRootsComplete(roots, static_cast<int>(degree)))
            return false;
        std::vector<Root> poles;
        for (const Root& root : roots) {
            if (root.value.isZero()) return false;
            poles.push_back({root.value.inv(), root.multiplicity});
        }
        std::sort(poles.begin(), poles.end(), [](const Root& a, const Root& b) {
            return a.value < b.value;
        });

        struct Slot {
            const Root* pole;
            int power;
        };
        std::vector<Slot> slots;
        for (const Root& pole : poles)
            for (int t = 1; t <= pole.multiplicity; ++t)
                slots.push_back({&pole, t});

        // Coefficient of A_{r,t} in P is (1 - r x)^{m - t} times every other
        // factor to its full multiplicity.  That basis has degree < deg Q, so
        // comparing coefficients gives a square system.
        std::vector<Poly> basis;
        for (const Slot& slot : slots) {
            Poly poly{Rational(1)};
            for (const Root& pole : poles) {
                int exponent = pole.multiplicity;
                if (&pole == slot.pole) exponent -= slot.power;
                for (int e = 0; e < exponent; ++e) {
                    const Poly factor{Rational(1), -pole.value};
                    poly = multiplyPolynomials(poly, factor);
                }
            }
            poly.resize(degree, Rational(0));
            basis.push_back(poly);
        }
        Matrix system(degree, std::vector<Rational>(slots.size(), Rational(0)));
        std::vector<Rational> rhs(degree, Rational(0));
        for (std::size_t row = 0; row < degree; ++row) {
            for (std::size_t col = 0; col < slots.size(); ++col)
                system[row][col] = basis[col][row];
            rhs[row] = row < p.size() ? p[row] : Rational(0);
        }
        std::vector<Rational> solved;
        if (!solveRationalSystem(std::move(system), std::move(rhs), &solved))
            return false;
        for (std::size_t i = 0; i < slots.size(); ++i) {
            if (solved[i].isZero()) continue;
            terms->push_back({slots[i].pole->value, slots[i].power, solved[i]});
        }
        return true;
    } catch (const std::exception&) {
        return false;
    }
}

