// Infinit Lab — function graph and trajectory workbenches: domain_and_sampling implementation.
// SPDX-License-Identifier: Apache-2.0

#include "visualization/plotting/internal.hpp"

namespace ode {

using namespace graph_detail;

SampleOutput sampleFunction(const std::string& input, const std::string& x, double xmin,
                            double xmax, int count,
                            const std::map<std::string, double>& constants) {
    SampleOutput out;
    try {
        Ex f = withConstants(parseExpr(input), constants);
        if (!(xmin < xmax)) {
            out.error = "plot.empty_window";
            return out;
        }
        count = std::max(2, std::min(count, 20000));
        out.xs.reserve(count);
        out.ys.reserve(count);
        for (int i = 0; i < count; ++i) {
            const double t = count == 1 ? 0.0 : (double)i / (double)(count - 1);
            const double xv = xmin + (xmax - xmin) * t;
            bool ok = false;
            double yv = at(f, x, xv, &ok);
            out.xs.push_back(xv);
            out.ys.push_back(ok && finiteValue(yv) ? yv : kNaN);
        }
        out.ok = true;
    } catch (const std::exception& e) {
        out.error = "plot.failed";
    }
    return out;
}

DomainOutput analyseDomain(const std::string& input, const std::string& x, double xmin,
                           double xmax, int samples) {
    DomainOutput out;
    try {
        Ex f = parseExpr(input);
        if (!(xmin < xmax)) {
            out.error = "plot.empty_window";
            return out;
        }
        samples = std::max(401, std::min(samples, 12001));
        if (samples % 2 == 0) ++samples;

        Traits traits;
        collectTraits(f, traits);
        out.kind = classify(traits);

        const double step = (xmax - xmin) / (double)(samples - 1);
        const double snapScale = std::max(1.0, std::max(std::fabs(xmin), std::fabs(xmax)));
        auto snap = [&](double v) {
            if (!std::isfinite(v)) return v;
            if (std::fabs(v) < 1e-9 * snapScale) return 0.0;
            const double mag = std::max(1.0, std::fabs(v));
            const double quantum = std::pow(10.0, std::floor(std::log10(mag)) - 6.0);
            return std::round(v / quantum) * quantum;
        };
        std::vector<double> xs(samples);
        std::vector<double> ys(samples, kNaN);
        std::vector<bool> valid(samples, false);
        for (int i = 0; i < samples; ++i) {
            xs[i] = xmin + step * i;
            bool ok = false;
            const double yv = at(f, x, xs[i], &ok);
            if (ok && finiteValue(yv)) {
                ys[i] = yv;
                valid[i] = true;
            }
        }

        // A pole that falls on a grid point can produce one enormous but
        // finite value (for example 1/(x−2)² at x = 2.000000000000002).
        // Treat such isolated spikes as undefined samples.
        for (int i = 1; i + 1 < samples; ++i) {
            if (!valid[i]) continue;
            const double before = valid[i - 1] ? std::fabs(ys[i - 1]) : 0.0;
            const double after = valid[i + 1] ? std::fabs(ys[i + 1]) : 0.0;
            const double neighbour = std::max(1.0, std::max(before, after));
            if (std::fabs(ys[i]) > 1e4 && std::fabs(ys[i]) > 100.0 * neighbour) {
                valid[i] = false;
            }
        }

        // Contiguous runs of defined samples.
        std::vector<std::pair<int, int>> runs;
        for (int i = 0; i < samples;) {
            if (!valid[i]) {
                ++i;
                continue;
            }
            int j = i;
            while (j + 1 < samples && valid[j + 1]) ++j;
            runs.emplace_back(i, j);
            i = j + 1;
        }

        for (size_t r = 0; r < runs.size(); ++r) {
            Interval in;
            const int s = runs[r].first;
            const int e = runs[r].second;
            if (s == 0) {
                in.loInfinite = true;
                in.loOpen = true;
            } else {
                in.lo = snap(refineBoundary(f, x, xs[s], xs[s - 1]));
                in.loOpen = !definedAt(f, x, in.lo);
            }
            if (e == samples - 1) {
                in.hiInfinite = true;
                in.hiOpen = true;
            } else {
                in.hi = snap(refineBoundary(f, x, xs[e], xs[e + 1]));
                in.hiOpen = !definedAt(f, x, in.hi);
            }
            if (in.loInfinite && in.hiInfinite) {
                in.loOpen = true;
                in.hiOpen = true;
            }
            out.domain.push_back(in);
        }

        // Classify the gaps between runs as removable holes or asymptotes.
        for (size_t r = 0; r + 1 < runs.size();) {
            const int badStart = runs[r].second + 1;
            const int badEnd = runs[r + 1].first - 1;
            const int width = badEnd - badStart + 1;
            const double centre = 0.5 * (xs[runs[r].second] + xs[runs[r + 1].first]);
            bool lok = false;
            bool rok = false;
            const double lv = sideLimit(f, x, centre, -1, &lok);
            const double rv = sideLimit(f, x, centre, +1, &rok);
            int ds = 1;
            const bool diverges = divergesAt(f, x, centre, -1, &ds) ||
                                  divergesAt(f, x, centre, +1, &ds);
            bool hole = !diverges && width <= 4 && lok && rok &&
                        std::fabs(lv - rv) <= 1e-3 * (1.0 + std::fabs(lv) + std::fabs(rv));

            if (hole) {
                out.holes.push_back(centre);
                if (lok && std::isfinite(lv)) out.rangeHoles.push_back(lv);
                // The two runs belong to one interval with a puncture.
                out.domain[r].hi = out.domain[r + 1].hi;
                out.domain[r].hiInfinite = out.domain[r + 1].hiInfinite;
                out.domain[r].hiOpen = out.domain[r + 1].hiOpen;
                out.domain.erase(out.domain.begin() + (long)r + 1);
                runs.erase(runs.begin() + (long)r + 1);
            } else {
                if (width <= 4) {
                    const double a = snap(centre);
                    out.asymptotes.push_back(a);
                    out.domain[r].hi = a;
                    out.domain[r].hiInfinite = false;
                    out.domain[r].hiOpen = true;
                    out.domain[r + 1].lo = a;
                    out.domain[r + 1].loInfinite = false;
                    out.domain[r + 1].loOpen = true;
                }
                // A wide gap is a missing interval of the domain (for example
                // sqrt(x² − 1)); its refined endpoints are already correct.
                ++r;
            }
        }

        // Periodic poles (tan and friends) can fall between grid points and
        // never produce an invalid sample. A large sign flip identifies them.
        for (int i = 1; i < samples; ++i) {
            if (!valid[i - 1] || !valid[i]) continue;
            const double a = ys[i - 1];
            const double b = ys[i];
            if (a * b >= 0) continue;
            if (std::fabs(a) < 50.0 || std::fabs(b) < 50.0) continue;
            if (std::fabs(a - b) < 100.0) continue;
            double xa = snap(0.5 * (xs[i - 1] + xs[i]));
            // The pole lies between two samples.  Refine it as a zero of 1/f
            // (cot for tan, cos for sec, …) so the reported location is the
            // actual singular point rather than the grid midpoint.
            {
                double lo = xs[i - 1], hi = xs[i];
                bool okLo = false, okHi = false;
                const double fLo = at(f, x, lo, &okLo);
                const double fHi = at(f, x, hi, &okHi);
                if (okLo && okHi && std::fabs(fLo) > 1e-12 && std::fabs(fHi) > 1e-12) {
                    double gLo = 1.0 / fLo, gHi = 1.0 / fHi;
                    if (gLo * gHi < 0) {
                        for (int it = 0; it < 60; ++it) {
                            const double mid = 0.5 * (lo + hi);
                            bool okMid = false;
                            const double fMid = at(f, x, mid, &okMid);
                            if (!okMid || std::fabs(fMid) < 1e-300) break;
                            const double gMid = 1.0 / fMid;
                            if (gLo * gMid <= 0) { hi = mid; gHi = gMid; }
                            else { lo = mid; gLo = gMid; }
                        }
                        xa = snap(0.5 * (lo + hi));
                    }
                }
            }
            bool duplicate = false;
            for (double old : out.asymptotes) {
                if (std::fabs(old - xa) <= step * 2.0) {
                    duplicate = true;
                    break;
                }
            }
            if (!duplicate) out.asymptotes.push_back(xa);
        }

        // ------------------------------------------------ range estimation
        double minY = std::numeric_limits<double>::infinity();
        double maxY = -std::numeric_limits<double>::infinity();
        bool minAttained = true;
        bool maxAttained = true;
        for (double v : ys) {
            if (!std::isfinite(v)) continue;
            minY = std::min(minY, v);
            maxY = std::max(maxY, v);
        }

        // A removable hole can carry the extreme value of the range even
        // though the scan never sees it (sin(x)/x peaks at 1 as x → 0 but the
        // sample at 0 is undefined). The hole limit is a supremum or infimum,
        // never an attained value, so it only extends the open end.
        for (double h : out.rangeHoles) {
            if (!std::isfinite(h)) continue;
            if (h < minY) {
                minY = h;
                minAttained = false;
            } else if (h > maxY) {
                maxY = h;
                maxAttained = false;
            }
        }

        bool unboundedBelow = false;
        bool unboundedAbove = false;

        if (!std::isfinite(minY)) minY = -1;
        if (!std::isfinite(maxY)) maxY = 1;
        if (maxY - minY < 1e-12) {
            minY -= 0.5;
            maxY += 0.5;
        }

        // Does the range straddle zero without attaining it?
        const double scale = std::max(1.0, std::max(std::fabs(minY), std::fabs(maxY)));
        bool hasNegative = false;
        bool hasPositive = false;
        bool hasZero = false;
        double negSup = -std::numeric_limits<double>::infinity();
        double posSup = std::numeric_limits<double>::infinity();
        bool negSupAttained = false;
        bool posSupAttained = false;
        for (double v : ys) {
            if (!std::isfinite(v)) continue;
            if (v < -1e-9 * scale) {
                hasNegative = true;
                if (v > negSup) {
                    negSup = v;
                    negSupAttained = true;
                }
            }
            if (v > 1e-9 * scale) {
                hasPositive = true;
                if (v < posSup) {
                    posSup = v;
                    posSupAttained = true;
                }
            }
            if (std::fabs(v) <= 1e-9 * scale) hasZero = true;
        }
        // A sign change between two neighbouring samples of one continuous
        // run proves the function attains zero there (cot(x) passes through
        // zero at every multiple of π even when no grid point lands on it),
        // so the range is connected and must not be split at zero.
        bool crossesZero = false;
        for (const auto& run : runs) {
            for (int i = run.first; i < run.second; ++i) {
                if (valid[i] && valid[i + 1] && ys[i] * ys[i + 1] < 0) {
                    crossesZero = true;
                    break;
                }
            }
            if (crossesZero) break;
        }
        out.splitAtZero = hasNegative && hasPositive && !hasZero && !crossesZero &&
                          out.domain.size() > 1;

        // A finite tail can tighten the open end of the range (exp(x) → 0 as
        // x → −∞, for example). A negative tail approaching zero is a
        // supremum of the negative branch.
        double firstFinite = kNaN;
        double lastFinite = kNaN;
        for (double v : ys) {
            if (!std::isfinite(v)) continue;
            if (!std::isfinite(firstFinite)) firstFinite = v;
            lastFinite = v;
        }
        auto tightenTail = [&](double lim, double edgeValue) {
            if (!std::isfinite(lim)) return;
            if (lim < -1e-9 * scale) {
                if (lim > negSup) {
                    negSup = lim;
                    negSupAttained = false;
                }
            } else if (lim > 1e-9 * scale) {
                if (lim < posSup) {
                    posSup = lim;
                    posSupAttained = false;
                }
            } else if (std::isfinite(edgeValue)) {
                if (edgeValue < 0 && 0.0 > negSup) {
                    negSup = 0.0;
                    negSupAttained = false;
                } else if (edgeValue > 0 && 0.0 < posSup) {
                    posSup = 0.0;
                    posSupAttained = false;
                }
            }
        };
        auto applyTail = [&](double lim, double edgeValue) {
            if (!std::isfinite(lim)) return;
            const double tol = 1e-9 * scale;
            if (lim <= minY + tol) {
                if (lim < minY) {
                    minY = lim;
                    minAttained = false;
                }
            }
            if (lim >= maxY - tol) {
                if (lim > maxY) {
                    maxY = lim;
                    maxAttained = false;
                }
            }
            tightenTail(lim, edgeValue);
        };
        for (const auto& in : out.domain) {
            if (in.loInfinite) {
                int sign = 1;
                const double edge = std::min(xmin, -1.0);
                if (divergesAtInfinity(f, x, edge, -1, &sign)) {
                    (sign < 0 ? unboundedBelow : unboundedAbove) = true;
                } else {
                    bool finite = false;
                    const double lim = tailLimit(f, x, edge, -1, &finite);
                    if (finite) applyTail(lim, firstFinite);
                }
            }
            if (in.hiInfinite) {
                int sign = 1;
                const double edge = std::max(xmax, 1.0);
                if (divergesAtInfinity(f, x, edge, +1, &sign)) {
                    (sign < 0 ? unboundedBelow : unboundedAbove) = true;
                } else {
                    bool finite = false;
                    const double lim = tailLimit(f, x, edge, +1, &finite);
                    if (finite) applyTail(lim, lastFinite);
                }
            }
        }
        for (double a : out.asymptotes) {
            int ls = 1;
            int rs = 1;
            if (divergesAt(f, x, a, -1, &ls)) {
                (ls < 0 ? unboundedBelow : unboundedAbove) = true;
            }
            if (divergesAt(f, x, a, +1, &rs)) {
                (rs < 0 ? unboundedBelow : unboundedAbove) = true;
            }
        }
        // One-sided behaviour at a finite domain edge: ln(x) at 0⁺ and
        // 1/sqrt(x) at 0⁺ diverge without any interior gap.
        for (const auto& in : out.domain) {
            if (!in.loInfinite) {
                int s = 1;
                if (divergesAt(f, x, in.lo, +1, &s)) {
                    (s < 0 ? unboundedBelow : unboundedAbove) = true;
                }
            }
            if (!in.hiInfinite) {
                int s = 1;
                if (divergesAt(f, x, in.hi, -1, &s)) {
                    (s < 0 ? unboundedBelow : unboundedAbove) = true;
                }
            }
        }

        if (!std::isfinite(minY)) minY = -1;
        if (!std::isfinite(maxY)) maxY = 1;
        if (maxY - minY < 1e-12) {
            minY -= 0.5;
            maxY += 0.5;
        }

        out.rangeUnboundedBelow = unboundedBelow;
        out.rangeUnboundedAbove = unboundedAbove;

        auto makeRange = [&](double lo, bool loInf, double hi, bool hiInf, bool loOpen,
                             bool hiOpen) {
            Interval in;
            in.lo = lo;
            in.hi = hi;
            in.loInfinite = loInf;
            in.hiInfinite = hiInf;
            in.loOpen = loInf || loOpen;
            in.hiOpen = hiInf || hiOpen;
            out.range.push_back(in);
        };

        // Base intervals: either one branch, or the negative and positive
        // branches separated by the value the function never attains.
        std::vector<Interval> base;
        auto addBase = [&](double lo, bool loInf, double hi, bool hiInf, bool loOpen,
                           bool hiOpen) {
            Interval in;
            in.lo = lo;
            in.hi = hi;
            in.loInfinite = loInf;
            in.hiInfinite = hiInf;
            in.loOpen = loInf || loOpen;
            in.hiOpen = hiInf || hiOpen;
            base.push_back(in);
        };
        if (out.splitAtZero) {
            addBase(minY, unboundedBelow, negSup, false,
                    unboundedBelow || !minAttained, !negSupAttained);
            addBase(posSup, false, maxY, unboundedAbove, !posSupAttained,
                    unboundedAbove || !maxAttained);
        } else {
            addBase(minY, unboundedBelow, maxY, unboundedAbove, !minAttained,
                    !maxAttained);
        }

        // Values omitted by removable holes split the range once more.
        for (const auto& in : base) {
            std::vector<double> cuts;
            for (double h : out.rangeHoles) {
                if (!std::isfinite(h)) continue;
                const double eps = 1e-9 * scale;
                if (in.loInfinite || h > in.lo + eps) {
                    if (in.hiInfinite || h < in.hi - eps) {
                        bool duplicate = false;
                        for (double c : cuts)
                            if (std::fabs(c - h) <= eps) duplicate = true;
                        if (!duplicate) cuts.push_back(h);
                    }
                }
            }
            std::sort(cuts.begin(), cuts.end());
            double lo = in.lo;
            bool loInf = in.loInfinite;
            bool loOpen = in.loOpen;
            for (double cut : cuts) {
                Interval piece;
                piece.lo = lo;
                piece.hi = cut;
                piece.loInfinite = loInf;
                piece.hiInfinite = false;
                piece.loOpen = loInf || loOpen;
                piece.hiOpen = true;
                if (piece.loInfinite || piece.hi - piece.lo > 1e-12) out.range.push_back(piece);
                lo = cut;
                loInf = false;
                loOpen = true;
            }
            Interval last;
            last.lo = lo;
            last.hi = in.hi;
            last.loInfinite = loInf;
            last.hiInfinite = in.hiInfinite;
            last.loOpen = loInf || loOpen;
            last.hiOpen = in.hiOpen;
            if (last.loInfinite || last.hiInfinite || last.hi - last.lo > 1e-12) {
                out.range.push_back(last);
            }
        }
        if (out.range.empty()) {
            makeRange(minY, unboundedBelow, maxY, unboundedAbove, unboundedBelow,
                      unboundedAbove);
        }

        // A lighter point set is enough for drawing but keeps the JSON small.
        const int stride = std::max(1, samples / 700);
        out.xs.reserve(samples / stride + 2);
        out.ys.reserve(samples / stride + 2);
        for (int i = 0; i < samples; i += stride) {
            out.xs.push_back(xs[i]);
            out.ys.push_back(ys[i]);
        }
        if (out.xs.empty() || out.xs.back() != xs.back()) {
            out.xs.push_back(xs.back());
            out.ys.push_back(ys.back());
        }
        out.ok = true;
    } catch (const std::exception& e) {
        out.error = "plot.failed";
    }
    return out;
}

} // namespace ode
