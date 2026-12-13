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

