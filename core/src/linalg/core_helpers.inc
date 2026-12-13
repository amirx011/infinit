// Fragment of linalg.cpp — compiled in the same translation unit and
// anonymous namespace, so internal linkage and behavior are unchanged.
using SMat = std::vector<std::vector<Ex>>;


// Every linear-algebra step carries a prose explanation, so the worked solution
// reads as a lesson rather than a list of operations.  The note key is derived
// from the title key, which keeps the two in sync: `step.title.row_reduce` is
// explained by `step.note.row_reduce`.
std::string noteKeyFor(const std::string& titleKey) {
    const std::string prefix = "step.title.";
    if (titleKey.rfind(prefix, 0) != 0) return "";
    return "step.note." + titleKey.substr(prefix.size());
}

// Linear-algebra steps default to the prose note derived from the title
// key, so a lesson never renders an unexplained operation.
void addStep(Result& r, const std::string& titleKey, const Ex& math = nullptr,
             const std::string& noteKey = "", const std::string& params = "") {
    ::addStep(r, titleKey, math, noteKey.empty() ? noteKeyFor(titleKey) : noteKey, params);
}

// Zero-snapping threshold for this workbench; the formatter itself lives in
// topic_common.hpp so the rule is stated once.
std::string numStr(double v, int digits = 8) {
    return formatNumber(v, digits, 1e-13);
}

// ---------------------------------------------------------------- exact helpers
size_t sizeOf(const Ex& e);

Ex simp(const Ex& e) {
    if (!e) return Num(0);
    try {
        return simplify(e);
    } catch (...) {
        return e;
    }
}

Ex tidy(const Ex& e) {
    if (!e) return Num(0);
    // Deep simplification is quadratic in the worst case; a very large
    // symbolic entry keeps its canonical form instead of stalling the page.
    if (sizeOf(e) > 2000) return simp(e);
    try {
        return simplifyStrong(e);
    } catch (...) {
        return simp(e);
    }
}

bool zeroFast(const Ex& e) {
    if (!e) return true;
    try {
        return simplify(e)->isZero();
    } catch (...) {
        return false;
    }
}

// A zero test that also survives a symbolic cancellation: simplify, then
// simplifyStrong, then a numeric probe on the free symbols.
bool zeroEx(const Ex& e) {
    if (!e) return true;
    if (zeroFast(e)) return true;
    try {
        if (simplifyStrong(e)->isZero()) return true;
    } catch (...) {
    }
    std::vector<std::string> syms;
    collectSymbols(e, syms);
    if (syms.empty()) {
        bool ok = false;
        const double v = evalReal(e, {}, &ok);
        return ok && std::fabs(v) < 1e-9;
    }
    try {
        return numericallyZero(e, syms, 8, 1e-7);
    } catch (...) {
        return false;
    }
}

size_t sizeOf(const Ex& e) {
    if (!e) return 0;
    size_t s = 1;
    for (auto& x : e->args) s += sizeOf(x);
    return s;
}

bool hasSymbols(const Ex& e) {
    std::vector<std::string> syms;
    collectSymbols(e, syms);
    return !syms.empty();
}

bool hasDivision(const Ex& e) {
    if (!e) return false;
    if (e->isPow() && e->args.size() == 2 && e->args[1]->isNum() &&
        e->args[1]->num.n < 0)
        return true;
    for (auto& x : e->args)
        if (hasDivision(x)) return true;
    return false;
}

std::string normalizeText(int row, const Ex& pivot) {
    const std::string r = "R" + std::to_string(row + 1);
    Ex p = simp(pivot);
    if (p->isNum() && p->num.n == -1) return r + " <- -" + r;
    if (p->isNum() && p->num.isInt()) return r + " <- " + r + " / " +
                                                std::to_string(p->num.n);
    return r + " <- " + r + " / (" + toPlain(p) + ")";
}

std::string plain(const Ex& e) { return toPlain(tidy(e)); }

// A factor of 1/det in front of the adjugate.  A bare symbol or number needs
// no parentheses; anything that could absorb the following `*` does.
std::string reciprocalFactor(const Ex& det) {
    const std::string text = toPlain(det);
    if (det->isSym() || det->isNum()) return "1/" + text;
    return "1/(" + text + ")";
}

void replaceAll(std::string& s, const std::string& from, const std::string& to) {
    if (from.empty()) return;
    size_t p = 0;
    while ((p = s.find(from, p)) != std::string::npos) {
        s.replace(p, from.size(), to);
        p += to.size();
    }
}

// ---------------------------------------------------------------- matrix I/O
std::string matText(const SMat& A) {
    std::string s = "[";
    for (size_t i = 0; i < A.size(); ++i) {
        if (i) s += "; ";
        s += "[";
        for (size_t j = 0; j < A[i].size(); ++j) {
            if (j) s += ", ";
            s += toPlain(simp(A[i][j]));
        }
        s += "]";
    }
    return s + "]";
}

std::string vectorText(const std::vector<Ex>& v) {
    std::string s = "[";
    for (size_t i = 0; i < v.size(); ++i) {
        if (i) s += "; ";
        s += "[" + toPlain(simp(v[i])) + "]";
    }
    return s + "]";
}

// A row vector stays on one line: the row space is a set of rows, not of
// columns.
std::string rowVectorText(const std::vector<Ex>& v) {
    std::string s = "[";
    for (size_t i = 0; i < v.size(); ++i) {
        if (i) s += ", ";
        s += toPlain(simp(v[i]));
    }
    return s + "]";
}

std::string tupleText(const std::vector<Ex>& v) {
    std::string s = "(";
    for (size_t i = 0; i < v.size(); ++i) {
        if (i) s += ", ";
        s += toPlain(tidy(v[i]));
    }
    return s + ")";
}

std::vector<std::string> splitCells(const std::string& row) {
    std::vector<std::string> out;
    std::string cur;
    int depth = 0;
    for (const char c : row) {
        if (c == '(') ++depth;
        if (c == ')') --depth;
        if (c == ',' && depth == 0) {
            out.push_back(cur);
            cur.clear();
        } else {
            cur.push_back(c);
        }
    }
    out.push_back(cur);
    return out;
}

// Accepts all the shapes the app already prints and the reader is likely to
// type:
//   2, 1; 1, -1        [[2, 1], [1, -1]]        [[2,1];[1,-1]]
// with entries that are numbers or expressions such as a, a-1, sqrt(2).
bool parseMatrixText(const std::string& raw, SMat& A, std::string& code,
                     int maxSize, int maxRows = 0) {
    std::string s = raw;
    replaceAll(s, "\xE2\x88\x92", "-");  // U+2212 minus
    replaceAll(s, "\xC2\xB7", "*");      // U+00B7 middle dot
    replaceAll(s, "\xC3\x97", "*");      // U+00D7 multiplication sign
    replaceAll(s, "\xE2\x8B\x85", "*");  // U+22C5 dot operator
    for (char& c : s) {
        if (c == '\n' || c == '\r') c = ';';
    }
    if (s.find('[') != std::string::npos) {
        replaceAll(s, "],[", ";");
        replaceAll(s, "];[", ";");
        s.erase(std::remove_if(s.begin(), s.end(),
                               [](char c) { return c == '[' || c == ']'; }),
                s.end());
    }
    // A row typed without commas ("1 2 3") is three entries, not the number
    // 123.  Split such a row on whitespace, but only when every token is a
    // complete expression, so "a - 1" and "1 - 2" stay single expressions.
    {
        std::vector<std::string> rows;
        std::string cur;
        for (char c : s) {
            if (c == ';') {
                rows.push_back(cur);
                cur.clear();
            } else {
                cur.push_back(c);
            }
        }
        rows.push_back(cur);
        s.clear();
        for (size_t i = 0; i < rows.size(); ++i) {
            std::string row = rows[i];
            if (row.find(',') == std::string::npos) {
                std::vector<std::string> tokens;
                std::string tok;
                for (char c : row) {
                    if (std::isspace((unsigned char)c)) {
                        if (!tok.empty()) {
                            tokens.push_back(tok);
                            tok.clear();
                        }
                    } else {
                        tok.push_back(c);
                    }
                }
                if (!tok.empty()) tokens.push_back(tok);
                bool allParse = tokens.size() > 1;
                for (const auto& t : tokens) {
                    if (!allParse) break;
                    try {
                        if (!parseExpr(t)) allParse = false;
                    } catch (...) {
                        allParse = false;
                    }
                }
                if (allParse) {
                    row.clear();
                    for (size_t k = 0; k < tokens.size(); ++k) {
                        if (k) row.push_back(',');
                        row += tokens[k];
                    }
                }
            }
            if (i) s.push_back(';');
            s += row;
        }
    }
    s.erase(std::remove_if(s.begin(), s.end(),
                           [](unsigned char c) { return std::isspace(c) != 0; }),
            s.end());
    if (s.empty()) {
        code = "linalg_bad_matrix";
        return false;
    }

    std::vector<std::string> rows;
    std::string current;
    for (const char c : s) {
        if (c == ';') {
            if (!current.empty()) rows.push_back(current);
            current.clear();
        } else {
            current.push_back(c);
        }
    }
    if (!current.empty()) rows.push_back(current);
    if (rows.empty()) {
        code = "linalg_bad_matrix";
        return false;
    }

    const int rowLimit = maxRows > 0 ? maxRows : maxSize;
    A.clear();
    for (const std::string& row : rows) {
        // A ten-thousand-entry matrix used to be parsed entry by entry before
        // the size check rejected it; refusing past the limit keeps the cost
        // of an adversarial request proportional to the limit, not the input.
        if ((int)A.size() >= rowLimit) {
            code = "linalg_too_large";
            return false;
        }
        std::vector<Ex> entries;
        for (const std::string& cell : splitCells(row)) {
            if ((int)entries.size() >= maxSize) {
                code = "linalg_too_large";
                return false;
            }
            if (cell.empty()) {
                code = "linalg_bad_matrix";
                return false;
            }
            try {
                Ex e = parseExpr(cell);
                if (!e) {
                    code = "linalg_entry_invalid";
                    return false;
                }
                entries.push_back(e);
            } catch (...) {
                code = "linalg_entry_invalid";
                return false;
            }
        }
        if (entries.empty()) {
            code = "linalg_bad_matrix";
            return false;
        }
        if (!A.empty() && entries.size() != A.front().size()) {
            code = "linalg_ragged_matrix";
            return false;
        }
        A.push_back(std::move(entries));
    }
    if (A.empty() || A.front().empty()) {
        code = "linalg_bad_matrix";
        return false;
    }
    if ((int)A.size() > rowLimit || (int)A.front().size() > maxSize) {
        code = "linalg_too_large";
        return false;
    }
    code.clear();
    return true;
}

bool parseVectorText(const std::string& raw, std::vector<Ex>& v,
                     std::string& code) {
    SMat M;
    if (!parseMatrixText(raw, M, code, 8)) return false;
    if (M.size() == 1) {
        v = M.front();
        return true;
    }
    if (M.front().size() == 1) {
        v.clear();
        for (auto& row : M) v.push_back(row.front());
        return true;
    }
    code = "linalg_bad_rhs";
    return false;
}

// ---------------------------------------------------------------- operations
SMat identityMatrix(int n) {
    SMat I(n, std::vector<Ex>(n, Num(0)));
    for (int i = 0; i < n; ++i) I[i][i] = Num(1);
    return I;
}

SMat multiplyMatrices(const SMat& A, const SMat& B) {
    if (A.empty() || B.empty() || A.front().size() != B.size()) return {};
    const int n = (int)A.size(), m = (int)B.front().size();
    SMat C(n, std::vector<Ex>(m, Num(0)));
    for (int i = 0; i < n; ++i) {
        for (int j = 0; j < m; ++j) {
            Ex sum = Num(0);
            for (int k = 0; k < (int)B.size(); ++k)
                if (!zeroFast(A[i][k]) && !zeroFast(B[k][j]))
                    sum = Add(sum, Mul(A[i][k], B[k][j]));
            C[i][j] = simp(sum);
        }
    }
    return C;
}

std::vector<Ex> multiplyMatrixVector(const SMat& A, const std::vector<Ex>& v) {
    std::vector<Ex> out(A.size(), Num(0));
    for (size_t i = 0; i < A.size(); ++i) {
        Ex sum = Num(0);
        for (size_t j = 0; j < A[i].size(); ++j)
            if (!zeroFast(A[i][j]) && !zeroFast(v[j]))
                sum = Add(sum, Mul(A[i][j], v[j]));
        out[i] = simp(sum);
    }
    return out;
}

std::string rowOpText(int target, int pivot, const Ex& factor) {
    const std::string t = "R" + std::to_string(target + 1);
    const std::string p = "R" + std::to_string(pivot + 1);
    Ex f = simp(factor);
    if (f->isOne()) return t + " <- " + t + " - " + p;
    if (f->isNum() && f->num.n == -1) return t + " <- " + t + " + " + p;
    return t + " <- " + t + " - (" + toPlain(f) + ") " + p;
}

struct Rref {
    SMat m;
    std::vector<int> pivots;
    std::vector<std::string> ops;
    bool symbolic = false;
};

Rref rowReduce(SMat A, bool recordOps) {
    Rref out;
    out.m = std::move(A);
    if (out.m.empty()) return out;
    const int rows = (int)out.m.size();
    const int cols = (int)out.m.front().size();
    int row = 0;
    for (int col = 0; col < cols && row < rows; ++col) {
        // The smallest pivot keeps symbolic elimination readable.
        int best = -1;
        size_t bestSize = (size_t)-1;
        for (int r = row; r < rows; ++r) {
            Ex v = simp(out.m[r][col]);
            if (v->isZero()) continue;
            const size_t s = sizeOf(v);
            if (s < bestSize) {
                bestSize = s;
                best = r;
            }
        }
        if (best < 0) continue;
        if (best != row) {
            std::swap(out.m[best], out.m[row]);
            if (recordOps)
                out.ops.push_back("R" + std::to_string(row + 1) + " <-> R" +
                                  std::to_string(best + 1));
        }
        Ex pivot = simp(out.m[row][col]);
        if (hasSymbols(pivot)) out.symbolic = true;
        if (!pivot->isOne()) {
            Ex inv = Pow(pivot, Num(-1));
            for (int j = col; j < cols; ++j)
                out.m[row][j] = simp(Mul(out.m[row][j], inv));
            if (recordOps) out.ops.push_back(normalizeText(row, pivot));
        }
        for (int r = 0; r < rows; ++r) {
            if (r == row) continue;
            Ex factor = simp(out.m[r][col]);
            if (factor->isZero()) continue;
            for (int j = col; j < cols; ++j)
                out.m[r][j] = simp(Add(out.m[r][j],
                                       Mul(Num(-1), factor, out.m[row][j])));
            if (recordOps) out.ops.push_back(rowOpText(r, row, factor));
        }
        out.pivots.push_back(col);
        ++row;
    }
    return out;
}

struct Determinant {
    Ex value;
    bool singular = false;
    bool symbolic = false;
    std::vector<std::string> ops;
};

Determinant determinantByElimination(SMat A) {
    Determinant out;
    const int n = (int)A.size();
    Ex sign = Num(1);
    std::vector<Ex> diagonal;
    for (int k = 0; k < n; ++k) {
        int best = -1;
        size_t bestSize = (size_t)-1;
        for (int r = k; r < n; ++r) {
            Ex v = simp(A[r][k]);
            if (v->isZero()) continue;
            const size_t s = sizeOf(v);
            if (s < bestSize) {
                bestSize = s;
                best = r;
            }
        }
        if (best < 0) {
            out.value = Num(0);
            out.singular = true;
            out.ops.push_back("column " + std::to_string(k + 1) +
                              " has no pivot, so the determinant is zero");
            return out;
        }
        if (best != k) {
            std::swap(A[best], A[k]);
            sign = Mul(sign, Num(-1));
            out.ops.push_back("R" + std::to_string(k + 1) + " <-> R" +
                              std::to_string(best + 1) +
                              "   (the sign flips)");
        }
        Ex pivot = simp(A[k][k]);
        if (hasSymbols(pivot)) out.symbolic = true;
        diagonal.push_back(pivot);
        for (int r = k + 1; r < n; ++r) {
            Ex factor = simp(Mul(A[r][k], Pow(pivot, Num(-1))));
            if (factor->isZero()) continue;
            for (int j = k; j < n; ++j)
                A[r][j] = simp(Add(A[r][j],
                                   Mul(Num(-1), factor, A[k][j])));
            out.ops.push_back(rowOpText(r, k, factor));
        }
    }
    Ex value = sign;
    for (auto& d : diagonal) value = Mul(value, d);
    out.value = tidy(value);
    out.singular = out.value->isZero();
    return out;
}

// Independent certificate: Laplace expansion along the first row.
Ex determinantByCofactors(const SMat& A) {
    const int n = (int)A.size();
    if (n == 0) return Num(1);
    if (n == 1) return A[0][0];
    if (n == 2)
        return simp(Add(Mul(A[0][0], A[1][1]),
                        Mul(Num(-1), A[0][1], A[1][0])));
    Ex total = Num(0);
    for (int j = 0; j < n; ++j) {
        if (zeroFast(A[0][j])) continue;
        SMat minor(n - 1, std::vector<Ex>(n - 1, Num(0)));
        for (int i = 1; i < n; ++i) {
            int target = 0;
            for (int c = 0; c < n; ++c) {
                if (c == j) continue;
                minor[i - 1][target++] = A[i][c];
            }
        }
        Ex term = Mul(A[0][j], determinantByCofactors(minor));
        total = (j % 2 == 0) ? Add(total, term)
                             : Add(total, Mul(Num(-1), term));
    }
    return tidy(total);
}

struct Inverse {
    bool ok = false;
    SMat value;
    std::vector<std::string> ops;
    bool symbolic = false;
};

Inverse inverseByGaussJordan(const SMat& A, bool recordOps) {
    Inverse out;
    const int n = (int)A.size();
    SMat aug(n, std::vector<Ex>(2 * n, Num(0)));
    for (int i = 0; i < n; ++i) {
        for (int j = 0; j < n; ++j) aug[i][j] = A[i][j];
        aug[i][n + i] = Num(1);
    }
    for (int k = 0; k < n; ++k) {
        int best = -1;
        size_t bestSize = (size_t)-1;
        for (int r = k; r < n; ++r) {
            Ex v = simp(aug[r][k]);
            if (v->isZero()) continue;
            const size_t s = sizeOf(v);
            if (s < bestSize) {
                bestSize = s;
                best = r;
            }
        }
        if (best < 0) return out;  // singular
        if (best != k) {
            std::swap(aug[best], aug[k]);
            if (recordOps)
                out.ops.push_back("R" + std::to_string(k + 1) + " <-> R" +
                                  std::to_string(best + 1));
        }
        Ex pivot = simp(aug[k][k]);
        if (hasSymbols(pivot)) out.symbolic = true;
        if (!pivot->isOne()) {
            Ex inv = Pow(pivot, Num(-1));
            for (int j = 0; j < 2 * n; ++j)
                aug[k][j] = simp(Mul(aug[k][j], inv));
            if (recordOps) out.ops.push_back(normalizeText(k, pivot));
        }
        for (int r = 0; r < n; ++r) {
            if (r == k) continue;
            Ex factor = simp(aug[r][k]);
            if (factor->isZero()) continue;
            for (int j = 0; j < 2 * n; ++j)
                aug[r][j] = simp(Add(aug[r][j],
                                     Mul(Num(-1), factor, aug[k][j])));
            if (recordOps) out.ops.push_back(rowOpText(r, k, factor));
        }
    }
    out.ok = true;
    out.value.assign(n, std::vector<Ex>(n, Num(0)));
    for (int i = 0; i < n; ++i)
        for (int j = 0; j < n; ++j) out.value[i][j] = tidy(aug[i][n + j]);
    return out;
}

struct Lu {
    SMat L, U, P;
    std::vector<std::string> ops;
    bool zeroPivot = false;
    bool symbolic = false;
};

Lu luDecompose(SMat A) {
    Lu out;
    const int n = (int)A.size();
    out.L = identityMatrix(n);
    out.U = std::move(A);
    out.P = identityMatrix(n);
    for (int k = 0; k < n; ++k) {
        int best = -1;
        size_t bestSize = (size_t)-1;
        for (int r = k; r < n; ++r) {
            Ex v = simp(out.U[r][k]);
            if (v->isZero()) continue;
            const size_t s = sizeOf(v);
            if (s < bestSize) {
                bestSize = s;
                best = r;
            }
        }
        if (best < 0) {
            out.zeroPivot = true;
            out.ops.push_back("column " + std::to_string(k + 1) +
                              " has no pivot; U keeps a zero on the diagonal");
            continue;
        }
        if (best != k) {
            std::swap(out.U[best], out.U[k]);
            std::swap(out.P[best], out.P[k]);
            for (int j = 0; j < k; ++j) std::swap(out.L[best][j], out.L[k][j]);
            out.ops.push_back("swap R" + std::to_string(k + 1) + " and R" +
                              std::to_string(best + 1) +
                              "   (recorded in P)");
        }
        Ex pivot = simp(out.U[k][k]);
        if (hasSymbols(pivot)) out.symbolic = true;
        for (int i = k + 1; i < n; ++i) {
            Ex factor = simp(Mul(out.U[i][k], Pow(pivot, Num(-1))));
            if (factor->isZero()) continue;
            out.L[i][k] = tidy(factor);
            for (int j = k; j < n; ++j)
                out.U[i][j] = simp(Add(out.U[i][j],
                                       Mul(Num(-1), factor, out.U[k][j])));
            out.ops.push_back(rowOpText(i, k, factor));
        }
    }
    for (auto& row : out.U)
        for (auto& e : row) e = tidy(e);
    for (auto& row : out.L)
        for (auto& e : row) e = tidy(e);
    return out;
}

bool matricesEqual(const SMat& A, const SMat& B) {
    if (A.size() != B.size()) return false;
    for (size_t i = 0; i < A.size(); ++i) {
        if (A[i].size() != B[i].size()) return false;
        for (size_t j = 0; j < A[i].size(); ++j)
            if (!zeroEx(Add(A[i][j], Mul(Num(-1), B[i][j])))) return false;
    }
    return true;
}

// Equality up to a numeric tolerance, for matrices whose entries carry
// decimal approximations.
bool matricesClose(const SMat& A, const SMat& B, double tol = 1e-6) {
    if (A.size() != B.size()) return false;
    for (size_t i = 0; i < A.size(); ++i) {
        if (A[i].size() != B[i].size()) return false;
        for (size_t j = 0; j < A[i].size(); ++j) {
            bool okA = false, okB = false;
            const double a = evalReal(A[i][j], {}, &okA);
            const double b = evalReal(B[i][j], {}, &okB);
            if (!okA || !okB) return false;
            if (std::fabs(a - b) > tol * std::max(1.0, std::fabs(a))) return false;
        }
    }
    return true;
}

bool isIdentity(const SMat& A) {
    for (size_t i = 0; i < A.size(); ++i)
        for (size_t j = 0; j < A[i].size(); ++j) {
            Ex want = (i == j) ? Num(1) : Num(0);
            if (!zeroEx(Add(A[i][j], Mul(Num(-1), want)))) return false;
        }
    return true;
}

// The same check for entries that carry decimal approximations, where the
// symbolic zero test cannot collapse a sum of decimal coefficients.
bool isIdentityNumeric(const SMat& A, double tol = 1e-6) {
    for (size_t i = 0; i < A.size(); ++i)
        for (size_t j = 0; j < A[i].size(); ++j) {
            bool ok = false;
            const double v = evalReal(A[i][j], {}, &ok);
            if (!ok || !std::isfinite(v)) return false;
            const double want = (i == j) ? 1.0 : 0.0;
            if (std::fabs(v - want) > tol) return false;
        }
    return true;
}

bool numericMatrix(const SMat& A, std::vector<std::vector<double>>& out) {
    out.assign(A.size(), std::vector<double>(A.front().size(), 0.0));
    for (size_t i = 0; i < A.size(); ++i)
        for (size_t j = 0; j < A[i].size(); ++j) {
            if (hasSymbols(A[i][j])) return false;
            bool ok = false;
            const double v = evalReal(A[i][j], {}, &ok);
            if (!ok || !std::isfinite(v)) return false;
            out[i][j] = v;
        }
    return true;
}

bool numericValue(const Ex& e, double& out) {
    if (hasSymbols(e)) return false;
    bool ok = false;
    out = evalReal(e, {}, &ok);
    return ok && std::isfinite(out);
}

// ---------------------------------------------------------------- topics
