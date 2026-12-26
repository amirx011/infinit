// infinit — advanced linear algebra: sparse matrix representation and parsing.
// SPDX-License-Identifier: Apache-2.0

#include "algebra/linear_algebra/internal.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <string>
#include <utility>
#include <vector>

namespace ode {
namespace linalg_detail {

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility push(hidden)
#endif

// ---------------------------------------------------------------- sparse
DVec sparseMultiply(const SparseMatrix& A, const DVec& x) {
    DVec y(A.n, 0.0);
    for (int i = 0; i < A.n; ++i) {
        double s = 0.0;
        for (int k = A.rowPtr[i]; k < A.rowPtr[i + 1]; ++k)
            s += A.val[k] * x[A.col[k]];
        y[i] = s;
    }
    return y;
}

double sparseResidual(const SparseMatrix& A, const DVec& x, const DVec& b) {
    DVec y = sparseMultiply(A, x);
    DVec r(A.n, 0.0);
    for (int i = 0; i < A.n; ++i) r[i] = y[i] - b[i];
    return vectorNorm2(r);
}

std::string lowerAscii(std::string s) {
    for (char& c : s) c = (char)std::tolower(static_cast<unsigned char>(c));
    return s;
}

bool parseSparseMatrix(const std::string& raw, SparseMatrix& A,
                       std::string& code, bool& hadHeader) {
    hadHeader = false;
    A = SparseMatrix();
    if (raw.size() > kMaxMatrixInput) {
        code = "linalg_too_large";
        return false;
    }
    std::string s = raw;
    replaceAll(s, "\r\n", "\n");
    replaceAll(s, "\xE2\x88\x92", "-");
    // A triple list can be typed on one line with semicolons between entries;
    // MatrixMarket files keep their own line structure.
    if (s.find("%%MatrixMarket") == std::string::npos) {
        for (char& c : s)
            if (c == ';') c = '\n';
    }
    std::vector<std::string> lines;
    {
        std::string cur;
        for (char c : s) {
            if (c == '\n') {
                lines.push_back(cur);
                cur.clear();
            } else {
                cur.push_back(c);
            }
        }
        lines.push_back(cur);
    }
    std::vector<std::string> data;
    bool matrixMarket = raw.find("%%MatrixMarket") != std::string::npos;
    int mmRows = -1, mmCols = -1;
    size_t mmNnz = 0;
    bool expectMmHeader = matrixMarket;
    enum class MmSymmetry { General, Symmetric, SkewSymmetric, Hermitian };
    MmSymmetry mmSym = MmSymmetry::General;
    bool mmPattern = false;
    for (const auto& rawLine : lines) {
        std::string line = trimText(rawLine);
        if (line.empty()) continue;
        if (line.rfind("%%MatrixMarket", 0) == 0) {
            std::istringstream hdr(line);
            std::string banner, obj, fmt, field, sym;
            if (hdr >> banner >> obj >> fmt >> field >> sym) {
                const std::string lowerField = lowerAscii(field);
                const std::string lowerSym = lowerAscii(sym);
                mmPattern = (lowerField == "pattern");
                if (lowerField == "complex") {
                    code = "linalg_numeric_required";
                    return false;
                }
                if (lowerSym == "symmetric")
                    mmSym = MmSymmetry::Symmetric;
                else if (lowerSym == "skew-symmetric")
                    mmSym = MmSymmetry::SkewSymmetric;
                else if (lowerSym == "hermitian")
                    mmSym = MmSymmetry::Hermitian;
            }
            continue;
        }
        if (line[0] == '%' || line[0] == '#') continue;
        if (expectMmHeader) {
            std::istringstream in(line);
            if (!(in >> mmRows >> mmCols >> mmNnz)) {
                code = "linalg_bad_matrix";
                return false;
            }
            expectMmHeader = false;
            continue;
        }
        data.push_back(line);
    }
    if (matrixMarket) {
        if (mmRows <= 0 || mmCols <= 0) {
            code = "linalg_bad_matrix";
            return false;
        }
        if (mmRows != mmCols) {
            code = "linalg_not_square";
            return false;
        }
        if (mmRows > kSparseMaxN || mmNnz > kSparseMaxNnz) {
            code = "linalg_too_large";
            return false;
        }
        hadHeader = true;
        A.n = mmRows;
    } else if (!data.empty()) {
        // Optional plain header: "n n nnz".
        std::istringstream in(data[0]);
        long long a = 0, b = 0, c = 0;
        if ((in >> a >> b >> c) && a > 0 && a == b &&
            c == (long long)data.size() - 1) {
            if (a > kSparseMaxN || c > (long long)kSparseMaxNnz) {
                code = "linalg_too_large";
                return false;
            }
            hadHeader = true;
            A.n = (int)a;
            data.erase(data.begin());
        }
    }
    struct Triplet {
        int i, j;
        double v;
    };
    std::vector<Triplet> trip;
    trip.reserve(data.size());
    int inferred = A.n;
    int lineNo = 0;
    for (const auto& line : data) {
        ++lineNo;
        std::string norm = line;
        for (char& c : norm)
            if (c == ',' || c == ';' || c == '\t') c = ' ';
        std::istringstream in(norm);
        long long i = 0, j = 0;
        bool parsed = (bool)(in >> i >> j);
        if (parsed && !mmPattern) {
            std::string valTok;
            if (!(in >> valTok)) {
                code = "linalg_bad_matrix";
                return false;
            }
            Ex e;
            try {
                e = parseExpr(valTok);
            } catch (...) {
                e = nullptr;
            }
            if (!e || hasSymbols(e)) {
                code = hasSymbols(e ? e : Num(0)) ? "linalg_numeric_required"
                                                   : "linalg_entry_invalid";
                return false;
            }
            bool ok = false;
            const double v = evalReal(e, {}, &ok);
            if (!ok || !std::isfinite(v)) {
                code = "linalg_numeric_required";
                return false;
            }
            if (i < 1 || j < 1 || i > kSparseMaxN || j > kSparseMaxN) {
                code = "linalg_too_large";
                return false;
            }
            if (A.n == 0) inferred = std::max(inferred, (int)std::max(i, j));
            trip.push_back({(int)i - 1, (int)j - 1, v});
            if (mmSym != MmSymmetry::General && i != j) {
                const double mirrored =
                    (mmSym == MmSymmetry::SkewSymmetric) ? -v : v;
                trip.push_back({(int)j - 1, (int)i - 1, mirrored});
            }
        } else if (parsed && mmPattern) {
            if (i < 1 || j < 1 || i > kSparseMaxN || j > kSparseMaxN) {
                code = "linalg_too_large";
                return false;
            }
            if (A.n == 0) inferred = std::max(inferred, (int)std::max(i, j));
            trip.push_back({(int)i - 1, (int)j - 1, 1.0});
            if (mmSym != MmSymmetry::General && i != j) {
                const double mirrored =
                    (mmSym == MmSymmetry::SkewSymmetric) ? -1.0 : 1.0;
                trip.push_back({(int)j - 1, (int)i - 1, mirrored});
            }
        } else {
            code = "linalg_bad_matrix";
            return false;
        }
        if (trip.size() > kSparseMaxNnz) {
            code = "linalg_too_large";
            return false;
        }
    }
    if (A.n == 0) A.n = inferred;
    if (A.n <= 0 || A.n > kSparseMaxN || trip.empty()) {
        code = trip.empty() ? "linalg_bad_matrix" : "linalg_too_large";
        return false;
    }
    if (!hadHeader) {
        // Ensure every row/column of the announced square size exists; the
        // inferred size is the largest index and missing rows stay empty.
    }
    // Merge duplicates and sort by row then column.
    std::vector<std::vector<std::pair<int, double>>> rows(A.n);
    for (const auto& t : trip) {
        if (t.i < 0 || t.j < 0 || t.i >= A.n || t.j >= A.n) {
            code = "linalg_bad_matrix";
            return false;
        }
        rows[t.i].push_back({t.j, t.v});
    }
    A.rowPtr.assign(A.n + 1, 0);
    for (int i = 0; i < A.n; ++i) {
        auto& r = rows[i];
        std::sort(r.begin(), r.end(),
                  [](const auto& a, const auto& b) { return a.first < b.first; });
        for (size_t k = 0; k < r.size();) {
            size_t m = k;
            double sum = 0.0;
            while (m < r.size() && r[m].first == r[k].first) {
                sum += r[m].second;
                ++m;
            }
            if (std::fabs(sum) > 0.0) {
                A.col.push_back(r[k].first);
                A.val.push_back(sum);
            }
            k = m;
        }
        A.rowPtr[i + 1] = (int)A.col.size();
    }
    if (A.nnz() > kSparseMaxNnz) {
        code = "linalg_too_large";
        return false;
    }
    code.clear();
    return true;
}

} // namespace linalg_detail

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility pop
#endif

} // namespace ode
