// Fragment of geometry_proj.cpp — compiled in the same translation unit, so
// linkage and behavior are unchanged.
// ---------------------------------------------------------------- Bezier

long long binomial(int n, int k) {
    if (k < 0 || k > n) return 0;
    if (k > n - k) k = n - k;
    long long result = 1;
    for (int i = 1; i <= k; ++i) result = result * (n - k + i) / i;
    return result;
}

Ex bernstein(int n, int i, const Ex& t) {
    return Mul(Num(binomial(n, i)), Pow(t, Num(i)),
               Pow(Add({Num(1), Mul(Num(-1), t)}), Num(n - i)));
}

Vec2 bezierPoint(const std::vector<Vec2>& points, const Ex& t) {
    const int n = static_cast<int>(points.size()) - 1;
    Vec2 out{Num(0), Num(0)};
    for (int i = 0; i <= n; ++i) {
        const Ex b = simplifyStrong(bernstein(n, i, t));
        out.x = Add({out.x, Mul(b, points[static_cast<size_t>(i)].x)});
        out.y = Add({out.y, Mul(b, points[static_cast<size_t>(i)].y)});
    }
    return {simplifyStrong(out.x), simplifyStrong(out.y)};
}

std::vector<Vec2> bezierDerivativeControl(const std::vector<Vec2>& points) {
    const int n = static_cast<int>(points.size()) - 1;
    std::vector<Vec2> out;
    for (int i = 0; i < n; ++i) {
        out.push_back({Add({points[static_cast<size_t>(i + 1)].x,
                            Mul(Num(-1), points[static_cast<size_t>(i)].x)}),
                       Add({points[static_cast<size_t>(i + 1)].y,
                            Mul(Num(-1), points[static_cast<size_t>(i)].y)})});
    }
    return out;
}

Vec2 bezierDerivative(const std::vector<Vec2>& points, const Ex& t) {
    const int n = static_cast<int>(points.size()) - 1;
    const std::vector<Vec2> d = bezierDerivativeControl(points);
    Vec2 out{Num(0), Num(0)};
    for (size_t i = 0; i < d.size(); ++i) {
        const Ex b =
            simplifyStrong(bernstein(static_cast<int>(d.size()) - 1,
                                     static_cast<int>(i), t));
        out.x = Add({out.x, Mul(b, d[i].x)});
        out.y = Add({out.y, Mul(b, d[i].y)});
    }
    return {simplifyStrong(Mul(Num(n), out.x)),
            simplifyStrong(Mul(Num(n), out.y))};
}

Vec2 bezierSecondDerivative(const std::vector<Vec2>& points, const Ex& t) {
    const int n = static_cast<int>(points.size()) - 1;
    if (n < 2) return {Num(0), Num(0)};
    std::vector<Vec2> d;
    for (int i = 0; i < n - 1; ++i) {
        d.push_back(
            {Add({points[static_cast<size_t>(i + 2)].x,
                  Mul(Num(-2), points[static_cast<size_t>(i + 1)].x),
                  points[static_cast<size_t>(i)].x}),
             Add({points[static_cast<size_t>(i + 2)].y,
                  Mul(Num(-2), points[static_cast<size_t>(i + 1)].y),
                  points[static_cast<size_t>(i)].y})});
    }
    Vec2 out{Num(0), Num(0)};
    for (size_t i = 0; i < d.size(); ++i) {
        const Ex b =
            simplifyStrong(bernstein(static_cast<int>(d.size()) - 1,
                                     static_cast<int>(i), t));
        out.x = Add({out.x, Mul(b, d[i].x)});
        out.y = Add({out.y, Mul(b, d[i].y)});
    }
    const Ex scale = Num(n * (n - 1));
    return {simplifyStrong(Mul(scale, out.x)),
            simplifyStrong(Mul(scale, out.y))};
}

// Signed curvature of a plane curve: kappa = (x' y'' - y' x'') / |r'|^3.
// A vanishing tangent leaves it undefined rather than dividing by zero.
Ex signedCurvature(const Vec2& d, const Vec2& dd, bool* ok) {
    const Ex speed2 = simplifyStrong(Add({geom::sq(d.x), geom::sq(d.y)}));
    if (geom::isZeroEx(speed2)) {
        *ok = false;
        return Num(0);
    }
    const Ex numerator = simplifyStrong(
        Add({Mul(d.x, dd.y), Mul(Num(-1), Mul(d.y, dd.x))}));
    const Ex denominator = simplifyStrong(Mul(Sqrt(speed2), speed2));
    *ok = true;
    return simplifyStrong(Mul(numerator, Pow(denominator, Num(-1))));
}

std::pair<std::vector<Vec2>, std::vector<Vec2>> deCasteljauSplit(
    const std::vector<Vec2>& points, const Ex& t) {
    const int n = static_cast<int>(points.size()) - 1;
    std::vector<std::vector<Vec2>> levels;
    levels.push_back(points);
    for (int level = 1; level <= n; ++level) {
        std::vector<Vec2> next;
        for (int i = 0; i <= n - level; ++i) {
            const Vec2& p = levels[static_cast<size_t>(level - 1)]
                                  [static_cast<size_t>(i)];
            const Vec2& q = levels[static_cast<size_t>(level - 1)]
                                  [static_cast<size_t>(i + 1)];
            next.push_back(
                {simplifyStrong(Add({Mul(Add({Num(1), Mul(Num(-1), t)}), p.x),
                                     Mul(t, q.x)})),
                 simplifyStrong(Add({Mul(Add({Num(1), Mul(Num(-1), t)}), p.y),
                                     Mul(t, q.y)}))});
        }
        levels.push_back(next);
    }
    std::vector<Vec2> left, right;
    for (int level = 0; level <= n; ++level)
        left.push_back(levels[static_cast<size_t>(level)][0]);
    for (int level = n; level >= 0; --level)
        right.push_back(levels[static_cast<size_t>(level)]
                              [static_cast<size_t>(n - level)]);
    return {left, right};
}

double bezierSpeed(const std::vector<Vec2>& derivative, double t) {
    bool ok = true;
    const Ex ts = Num(Rational::fromDouble(t));
    Ex dx = Num(0), dy = Num(0);
    const int n = static_cast<int>(derivative.size()) - 1;
    for (int i = 0; i <= n; ++i) {
        const Ex b = simplifyStrong(bernstein(n, i, ts));
        dx = Add({dx, Mul(b, derivative[static_cast<size_t>(i)].x)});
        dy = Add({dy, Mul(b, derivative[static_cast<size_t>(i)].y)});
    }
    const double vx = geom::realValue(dx, &ok);
    const double vy = geom::realValue(dy, &ok);
    if (!ok || !std::isfinite(vx) || !std::isfinite(vy)) return NAN;
    // The difference polygon is the derivative divided by the curve degree.
    return static_cast<double>(derivative.size()) * std::hypot(vx, vy);
}

double simpson(const std::vector<Vec2>& derivative, double a, double b,
               double eps, int depth) {
    const double c = (a + b) / 2.0;
    const double fa = bezierSpeed(derivative, a);
    const double fb = bezierSpeed(derivative, b);
    const double fc = bezierSpeed(derivative, c);
    if (!std::isfinite(fa) || !std::isfinite(fb) || !std::isfinite(fc))
        return NAN;
    const double whole = (b - a) * (fa + 4.0 * fc + fb) / 6.0;
    const double left = (c - a) * (fa + 4.0 * bezierSpeed(derivative, (a + c) / 2.0) + fc) / 6.0;
    const double right = (b - c) * (fc + 4.0 * bezierSpeed(derivative, (c + b) / 2.0) + fb) / 6.0;
    if (depth <= 0 || std::fabs(left + right - whole) <= 15.0 * eps)
        return left + right + (left + right - whole) / 15.0;
    return simpson(derivative, a, c, eps / 2.0, depth - 1) +
           simpson(derivative, c, b, eps / 2.0, depth - 1);
}

double bezierLength(const std::vector<Vec2>& points, bool* ok) {
    const std::vector<Vec2> derivative = bezierDerivativeControl(points);
    const double value = simpson(derivative, 0.0, 1.0, 1e-10, 20);
    *ok = std::isfinite(value);
    return value;
}

Result geomBezierSplineTopicImpl(const TopicRequest& req) {
    Result r;
    geom::baseId(r, req.topic, "t");
    const std::vector<Vec2> points =
        parsePoints(req.listText("points", "0,0; 1,2; 2,2; 3,0"), "points");
    if (points.size() < 2 || points.size() > 20) {
        geom::failCode(r, "geom_bad_data",
                       "a Bezier curve needs between 2 and 20 control points");
        return r;
    }
    const Ex t = geom::parseCoord(req, "t", "1/2");
    bool okT = false;
    const double td = geom::realValue(t, &okT);
    if (!okT || !std::isfinite(td) || td < -1e-12 || td > 1.0 + 1e-12) {
        geom::failCode(r, "geom_bad_parameter", toPlain(t));
        return r;
    }
    const int n = static_cast<int>(points.size()) - 1;

    geom::addStep(r, "step.title.geom_bezier_bernstein",
                  Sym("B(t) = sum_i C(n,i) t^i (1-t)^{n-i} P_i"),
                  "step.note.geom_bezier_bernstein");
    geom::addStep(r, "step.title.geom_bezier_subdivision",
                  Sym("de Casteljau at t"),
                  "step.note.geom_bezier_subdivision");

    const Vec2 point = bezierPoint(points, t);
    const Vec2 derivative = bezierDerivative(points, t);
    const Vec2 second = bezierSecondDerivative(points, t);
    const Vec2 startDerivative = bezierDerivative(points, Num(0));
    const Vec2 startSecond = bezierSecondDerivative(points, Num(0));
    const Vec2 endDerivative = bezierDerivative(points, Num(1));
    const Vec2 endSecond = bezierSecondDerivative(points, Num(1));
    bool curvatureOk = true, startCurvatureOk = true, endCurvatureOk = true;
    const Ex curvature = signedCurvature(derivative, second, &curvatureOk);
    const Ex startCurvature =
        signedCurvature(startDerivative, startSecond, &startCurvatureOk);
    const Ex endCurvature =
        signedCurvature(endDerivative, endSecond, &endCurvatureOk);
    const auto split = deCasteljauSplit(points, t);
    const Vec2 atZero = bezierPoint(points, Num(0));
    const Vec2 atOne = bezierPoint(points, Num(1));

    // The polynomial derivative must agree with the difference form.
    Ex curvePoly = Num(0);
    for (int i = 0; i <= n; ++i) {
        const Ex b = bernstein(n, i, Sym("t"));
        curvePoly = Add({curvePoly, Mul(b, points[static_cast<size_t>(i)].x)});
    }
    Ex curvePolyY = Num(0);
    for (int i = 0; i <= n; ++i) {
        const Ex b = bernstein(n, i, Sym("t"));
        curvePolyY = Add({curvePolyY, Mul(b, points[static_cast<size_t>(i)].y)});
    }
    const Ex dxPoly = substituteMany(diff(curvePoly, "t"), {{"t", t}});
    const Ex dyPoly = substituteMany(diff(curvePolyY, "t"), {{"t", t}});

    std::string leftText, rightText;
    auto polygonText = [](const std::vector<Vec2>& v) {
        std::string out;
        for (size_t i = 0; i < v.size(); ++i) {
            if (i) out += ", ";
            out += geom::point2Text(v[i].x, v[i].y);
        }
        return out;
    };
    leftText = polygonText(split.first);
    rightText = polygonText(split.second);

    bool lengthOk = true;
    const double length = bezierLength(points, &lengthOk);
    const Vec2 first = points.front(), last = points.back();
    bool chordOk = false;
    const double chord = std::hypot(
        geom::realValue(Add({last.x, Mul(Num(-1), first.x)}), &chordOk),
        geom::realValue(Add({last.y, Mul(Num(-1), first.y)}), &chordOk));
    double polygon = 0.0;
    for (size_t i = 0; i + 1 < points.size(); ++i) {
        bool ok = false;
        const double dx = geom::realValue(
            Add({points[i + 1].x, Mul(Num(-1), points[i].x)}), &ok);
        const double dy = geom::realValue(
            Add({points[i + 1].y, Mul(Num(-1), points[i].y)}), &ok);
        if (!ok) {
            polygon = NAN;
            break;
        }
        polygon += std::hypot(dx, dy);
    }

    r.solution = Sym("B(" + toPlain(t) + ") = " +
                     geom::point2Text(point.x, point.y));
    r.functions.push_back("degree = " + std::to_string(n));
    r.functions.push_back("control = " + polygonText(points));
    r.functions.push_back("point = " + geom::point2Text(point.x, point.y));
    r.functions.push_back(
        "derivative = " + geom::point2Text(derivative.x, derivative.y));
    r.functions.push_back(
        "second_derivative = " + geom::point2Text(second.x, second.y));
    r.functions.push_back(
        "curvature = " + (curvatureOk ? toPlain(curvature)
                                      : std::string("undefined")));
    r.functions.push_back(
        "curvature_start = " + (startCurvatureOk ? toPlain(startCurvature)
                                                 : std::string("undefined")));
    r.functions.push_back(
        "curvature_end = " + (endCurvatureOk ? toPlain(endCurvature)
                                             : std::string("undefined")));
    if (!curvatureOk || !startCurvatureOk || !endCurvatureOk)
        r.warnings.push_back("warning.geom_bezier_curvature_undefined");
    r.functions.push_back("left_control = " + leftText);
    r.functions.push_back("right_control = " + rightText);
    r.functions.push_back("start = " + geom::point2Text(atZero.x, atZero.y));
    r.functions.push_back("end = " + geom::point2Text(atOne.x, atOne.y));
    if (lengthOk) {
        r.functions.push_back("arc_length ~ " + geom::decimalText(length, 6));
        r.functions.push_back("chord ~ " + geom::decimalText(chord, 6));
        r.functions.push_back("control_polygon ~ " +
                              geom::decimalText(polygon, 6));
        r.closedForm = false;
        r.warnings.push_back("warning.geom_bezier_numeric_length");
    } else {
        r.warnings.push_back("warning.geom_bezier_length_unavailable");
    }

    addCheck(r, "check.geom_bezier_endpoints",
             geom::isZeroEx(Add({atZero.x, Mul(Num(-1), first.x)})) &&
                 geom::isZeroEx(Add({atZero.y, Mul(Num(-1), first.y)})) &&
                 geom::isZeroEx(Add({atOne.x, Mul(Num(-1), last.x)})) &&
                 geom::isZeroEx(Add({atOne.y, Mul(Num(-1), last.y)})),
             "", "", "B(0) = P_0 and B(1) = P_n");
    Ex basisSum = Num(0);
    for (int i = 0; i <= n; ++i) basisSum = Add({basisSum, bernstein(n, i, t)});
    addCheck(r, "check.geom_bezier_partition",
             geom::isZeroEx(Add({basisSum, Num(-1)})), "", "",
             "sum_i B_i(t) = 1");
    addCheck(r, "check.geom_bezier_derivative",
             geom::isZeroEx(Add({derivative.x, Mul(Num(-1), dxPoly)})) &&
                 geom::isZeroEx(Add({derivative.y, Mul(Num(-1), dyPoly)})),
             "", "", "the difference form matches dB/dt");
    addCheck(r, "check.geom_bezier_subdivision",
             geom::isZeroEx(Add({split.first.back().x,
                                 Mul(Num(-1), point.x)})) &&
                 geom::isZeroEx(Add({split.first.back().y,
                                     Mul(Num(-1), point.y)})) &&
                 geom::isZeroEx(Add({split.second.front().x,
                                     Mul(Num(-1), point.x)})) &&
                 geom::isZeroEx(Add({split.second.front().y,
                                     Mul(Num(-1), point.y)})) &&
                 geom::isZeroEx(Add({split.first.front().x,
                                     Mul(Num(-1), first.x)})) &&
                 geom::isZeroEx(Add({split.second.back().x,
                                     Mul(Num(-1), last.x)})) &&
                 geom::isZeroEx(Add({split.second.back().y,
                                     Mul(Num(-1), last.y)})),
             "", "", "the two control polygons meet at B(t)");
    auto curvatureIdentity = [](const Ex& k, const Vec2& d, const Vec2& dd,
                                bool ok) {
        if (!ok) return true;
        const Ex speed2 = simplifyStrong(Add({geom::sq(d.x), geom::sq(d.y)}));
        const Ex numerator = simplifyStrong(
            Add({Mul(d.x, dd.y), Mul(Num(-1), Mul(d.y, dd.x))}));
        return geom::isZeroEx(Add(
            {Mul(k, Mul(Sqrt(speed2), speed2)), Mul(Num(-1), numerator)}));
    };
    addCheck(r, "check.geom_bezier_curvature",
             curvatureIdentity(curvature, derivative, second, curvatureOk) &&
                 curvatureIdentity(startCurvature, startDerivative, startSecond,
                                   startCurvatureOk) &&
                 curvatureIdentity(endCurvature, endDerivative, endSecond,
                                   endCurvatureOk),
             "", "", "kappa |B'|^3 = x' y'' - y' x''");
    if (lengthOk && std::isfinite(chord) && std::isfinite(polygon)) {
        addCheck(r, "check.geom_bezier_length",
                 length >= chord - 1e-7 && length <= polygon + 1e-7, "", "",
                 "chord <= length <= control polygon");
    }
    return r;
}

