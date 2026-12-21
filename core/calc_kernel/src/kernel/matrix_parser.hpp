// infinit — unified matrix text parser.
// SPDX-License-Identifier: Apache-2.0
//
// Accepts all three spellings used by the app and by printed exercises:
//   [[1,2],[3,4]]    nested row brackets
//   [1,2;3,4]        one outer bracket, semicolon rows
//   1,2;3,4          bare rows
// Splitting honours nested (), [] and {} so entries such as sin(pi/2) or
// 1/(x+1) stay intact.
#pragma once

#include <cstddef>
#include <string>
#include <vector>

namespace calc_kernel {

struct ParsedMatrix {
    std::vector<std::vector<std::string>> rows;
    bool ok{false};
    std::string error;
};

inline std::string trimMatrixWs(const std::string& s) {
    const size_t a = s.find_first_not_of(" \t\r\n");
    if (a == std::string::npos) return "";
    const size_t b = s.find_last_not_of(" \t\r\n");
    return s.substr(a, b - a + 1);
}

inline bool matrixDelimitersBalanced(const std::string& s) {
    int paren = 0, bracket = 0, brace = 0;
    for (char c : s) {
        if (c == '(') ++paren;
        else if (c == ')') {
            if (--paren < 0) return false;
        } else if (c == '[') ++bracket;
        else if (c == ']') {
            if (--bracket < 0) return false;
        } else if (c == '{') ++brace;
        else if (c == '}') {
            if (--brace < 0) return false;
        }
    }
    return paren == 0 && bracket == 0 && brace == 0;
}

inline bool outerPairWrapsWhole(const std::string& s) {
    if (s.size() < 2 || s.front() != '[' || s.back() != ']') return false;
    int depth = 0;
    int paren = 0, brace = 0;
    for (size_t i = 0; i < s.size(); ++i) {
        const char c = s[i];
        if (c == '(') ++paren;
        else if (c == ')') --paren;
        else if (c == '{') ++brace;
        else if (c == '}') --brace;
        else if (c == '[') ++depth;
        else if (c == ']') {
            if (--depth < 0) return false;
            if (depth == 0 && i + 1 != s.size()) return false;
        }
        if (paren < 0 || brace < 0) return false;
    }
    return depth == 0 && paren == 0 && brace == 0;
}

// Splits on `delim` at bracket depth zero.
inline std::vector<std::string> splitMatrixTopLevel(const std::string& s, char delim) {
    std::vector<std::string> parts;
    std::string cur;
    int paren = 0, bracket = 0, brace = 0;
    for (char c : s) {
        if (c == '(') ++paren;
        else if (c == ')') --paren;
        else if (c == '[') ++bracket;
        else if (c == ']') --bracket;
        else if (c == '{') ++brace;
        else if (c == '}') --brace;
        if (c == delim && paren == 0 && bracket == 0 && brace == 0) {
            parts.push_back(trimMatrixWs(cur));
            cur.clear();
            continue;
        }
        cur.push_back(c);
    }
    parts.push_back(trimMatrixWs(cur));
    return parts;
}

inline bool matrixRowIsBracketed(const std::string& row) {
    return row.size() >= 2 && row.front() == '[' && row.back() == ']' &&
           outerPairWrapsWhole(row);
}

inline ParsedMatrix parseUnifiedMatrix(const std::string& raw) {
    ParsedMatrix res;
    std::string s = trimMatrixWs(raw);
    if (s.empty()) {
        res.error = "empty matrix";
        return res;
    }
    if (!matrixDelimitersBalanced(s)) {
        res.error = "unbalanced delimiters";
        return res;
    }

    // Strip one outer bracket pair only when it wraps the whole matrix:
    // [[1,2],[3,4]] or [1,2;3,4], never [1,2],[3,4].
    if (outerPairWrapsWhole(s)) {
        s = trimMatrixWs(s.substr(1, s.size() - 2));
    }
    if (s.empty()) {
        res.error = "empty matrix";
        return res;
    }
    if (!matrixDelimitersBalanced(s)) {
        res.error = "unbalanced delimiters";
        return res;
    }

    std::vector<std::string> rowTokens;
    const std::vector<std::string> semicolonRows = splitMatrixTopLevel(s, ';');
    if (semicolonRows.size() > 1) {
        rowTokens = semicolonRows;
    } else if (s.front() == '[') {
        // Nested rows: every top-level comma separates one [...] row.
        rowTokens = splitMatrixTopLevel(s, ',');
    } else {
        // A single flat row.
        rowTokens = {s};
    }

    size_t expectedCols = 0;
    for (std::string rowText : rowTokens) {
        if (rowText.empty()) {
            res.error = "empty matrix row";
            return res;
        }
        if (matrixRowIsBracketed(rowText))
            rowText = trimMatrixWs(rowText.substr(1, rowText.size() - 2));
        if (rowText.empty()) {
            res.error = "empty matrix row";
            return res;
        }
        std::vector<std::string> cells = splitMatrixTopLevel(rowText, ',');
        for (const auto& cell : cells) {
            if (cell.empty()) {
                res.error = "empty matrix entry";
                return res;
            }
        }
        if (expectedCols == 0) {
            expectedCols = cells.size();
        } else if (cells.size() != expectedCols) {
            res.error = "ragged matrix rows";
            return res;
        }
        res.rows.push_back(std::move(cells));
    }

    if (res.rows.empty()) {
        res.error = "matrix has no rows";
        return res;
    }
    res.ok = true;
    return res;
}

} // namespace calc_kernel
