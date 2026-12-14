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
        return form;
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
    form->note = "forced_particular_solution";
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

