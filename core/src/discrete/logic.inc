// Fragment of discrete.cpp — compiled in the same translation unit, so
// linkage and behavior are unchanged.
// ---------------------------------------------------------------- logic

namespace {

struct BoolParser {
    const std::string& text;
    std::size_t pos{0};
    std::vector<std::string>* variables{nullptr};
    std::string* error{nullptr};

    void skip() {
        while (pos < text.size() &&
               std::isspace(static_cast<unsigned char>(text[pos])))
            ++pos;
    }

    bool consume(const std::string& token) {
        skip();
        if (text.compare(pos, token.size(), token) != 0) return false;
        pos += token.size();
        return true;
    }

    void fail(const std::string& message) {
        if (error && error->empty()) *error = message;
    }

    int variableIndex(const std::string& name) {
        for (std::size_t i = 0; i < variables->size(); ++i)
            if ((*variables)[i] == name) return static_cast<int>(i);
        variables->push_back(name);
        return static_cast<int>(variables->size() - 1);
    }

    BoolExprPtr make(BoolKind kind, std::vector<BoolExprPtr> args = {}) {
        auto node = std::make_shared<BoolExpr>();
        node->kind = kind;
        node->args = std::move(args);
        return node;
    }

    BoolExprPtr parse() {
        BoolExprPtr result = parseIff();
        skip();
        if (pos != text.size()) fail("unexpected token");
        return result;
    }

    BoolExprPtr parseIff() {
        BoolExprPtr left = parseImplies();
        while (true) {
            skip();
            if (!consume("<->")) break;
            left = make(BoolKind::Iff, {left, parseImplies()});
        }
        return left;
    }

    BoolExprPtr parseImplies() {
        BoolExprPtr left = parseOr();
        skip();
        if (consume("->")) return make(BoolKind::Implies, {left, parseImplies()});
        return left;
    }

    BoolExprPtr parseOr() {
        BoolExprPtr left = parseXor();
        while (true) {
            skip();
            if (consume("||")) {
                left = make(BoolKind::Or, {left, parseXor()});
            } else if (pos < text.size() && text[pos] == '|' &&
                       !(pos + 1 < text.size() && text[pos + 1] == '|')) {
                ++pos;
                left = make(BoolKind::Or, {left, parseXor()});
            } else {
                break;
            }
        }
        return left;
    }

    BoolExprPtr parseXor() {
        BoolExprPtr left = parseAnd();
        while (true) {
            skip();
            if (consume("^")) {
                left = make(BoolKind::Xor, {left, parseAnd()});
            } else {
                break;
            }
        }
        return left;
    }

    BoolExprPtr parseAnd() {
        BoolExprPtr left = parseNot();
        while (true) {
            skip();
            if (consume("&&")) {
                left = make(BoolKind::And, {left, parseNot()});
            } else if (pos < text.size() && text[pos] == '&' &&
                       !(pos + 1 < text.size() && text[pos + 1] == '&')) {
                ++pos;
                left = make(BoolKind::And, {left, parseNot()});
            } else {
                break;
            }
        }
        return left;
    }

    BoolExprPtr parseNot() {
        skip();
        if (pos < text.size() && (text[pos] == '!' || text[pos] == '~')) {
            ++pos;
            return make(BoolKind::Not, {parseNot()});
        }
        return parsePrimary();
    }

    BoolExprPtr parsePrimary() {
        skip();
        if (pos >= text.size()) {
            fail("unexpected end of formula");
            return nullptr;
        }
        if (text[pos] == '(') {
            ++pos;
            BoolExprPtr inner = parseIff();
            skip();
            if (pos >= text.size() || text[pos] != ')') {
                fail("missing closing parenthesis");
                return nullptr;
            }
            ++pos;
            return inner;
        }
        if (std::isdigit(static_cast<unsigned char>(text[pos]))) {
            const char c = text[pos++];
            auto node = std::make_shared<BoolExpr>();
            node->kind = BoolKind::Const;
            node->constant = c != '0';
            return node;
        }
        if (!(std::isalpha(static_cast<unsigned char>(text[pos])) ||
              text[pos] == '_')) {
            fail("expected a variable");
            return nullptr;
        }
        const std::size_t start = pos;
        while (pos < text.size() &&
               (std::isalnum(static_cast<unsigned char>(text[pos])) ||
                text[pos] == '_'))
            ++pos;
        const std::string name = text.substr(start, pos - start);
        if (name == "true" || name == "True" || name == "T") {
            auto node = std::make_shared<BoolExpr>();
            node->kind = BoolKind::Const;
            node->constant = true;
            return node;
        }
        if (name == "false" || name == "False" || name == "F") {
            auto node = std::make_shared<BoolExpr>();
            node->kind = BoolKind::Const;
            node->constant = false;
            return node;
        }
        auto node = std::make_shared<BoolExpr>();
        node->kind = BoolKind::Var;
        node->var = variableIndex(name);
        return node;
    }
};

bool evalBool(const BoolExprPtr& node, const std::vector<int>& assignment) {
    if (!node) return false;
    switch (node->kind) {
        case BoolKind::Var:
            return node->var >= 0 &&
                   node->var < static_cast<int>(assignment.size()) &&
                   assignment[static_cast<std::size_t>(node->var)] != 0;
        case BoolKind::Const:
            return node->constant;
        case BoolKind::Not:
            return !evalBool(node->args[0], assignment);
        case BoolKind::And: {
            for (const auto& arg : node->args)
                if (!evalBool(arg, assignment)) return false;
            return true;
        }
        case BoolKind::Or: {
            for (const auto& arg : node->args)
                if (evalBool(arg, assignment)) return true;
            return false;
        }
        case BoolKind::Xor: {
            bool value = false;
            for (const auto& arg : node->args) value ^= evalBool(arg, assignment);
            return value;
        }
        case BoolKind::Implies:
            return !evalBool(node->args[0], assignment) ||
                   evalBool(node->args[1], assignment);
        case BoolKind::Iff:
            return evalBool(node->args[0], assignment) ==
                   evalBool(node->args[1], assignment);
    }
    return false;
}

std::string literal(const TruthTable& table, std::size_t var, bool positive) {
    return (positive ? "" : "!") + table.variables[var];
}

} // namespace

BoolExprPtr parseBoolFormula(const std::string& text,
                             std::vector<std::string>* variables,
                             std::string* error) {
    std::vector<std::string> names;
    std::string localError;
    BoolParser parser{text, 0, &names, error ? error : &localError};
    if (variables) variables->clear();
    BoolExprPtr result = parser.parse();
    if (!parser.error->empty() || !result) {
        if (variables) variables->clear();
        return nullptr;
    }
    if (variables) *variables = names;
    return result;
}

bool truthTable(const std::string& formula, TruthTable* out,
                std::string* error) {
    if (!out) return false;
    std::vector<std::string> variables;
    std::string parseError;
    BoolExprPtr expr = parseBoolFormula(formula, &variables, &parseError);
    if (!expr) {
        if (error) *error = parseError.empty() ? "invalid formula" : parseError;
        return false;
    }
    if (variables.size() > 12) {
        if (error) *error = "truth tables are limited to 12 variables";
        return false;
    }
    out->variables = variables;
    out->assignments.clear();
    out->outputs.clear();
    const std::size_t rows = std::size_t(1) << variables.size();
    for (std::size_t row = 0; row < rows; ++row) {
        std::vector<int> assignment(variables.size(), 0);
        for (std::size_t bit = 0; bit < variables.size(); ++bit)
            assignment[bit] = int((row >> (variables.size() - 1 - bit)) & 1);
        out->assignments.push_back(assignment);
        out->outputs.push_back(evalBool(expr, assignment) ? 1 : 0);
    }
    out->tautology = true;
    out->contradiction = true;
    out->satisfiable = false;
    for (int value : out->outputs) {
        if (value) {
            out->contradiction = false;
            out->satisfiable = true;
        } else {
            out->tautology = false;
        }
    }
    return true;
}

std::string canonicalDnf(const TruthTable& table) {
    std::vector<std::string> terms;
    for (std::size_t row = 0; row < table.outputs.size(); ++row) {
        if (!table.outputs[row]) continue;
        if (table.variables.empty()) return "1";
        std::vector<std::string> literals;
        for (std::size_t v = 0; v < table.variables.size(); ++v)
            literals.push_back(
                literal(table, v, table.assignments[row][v] != 0));
        std::string term;
        for (std::size_t i = 0; i < literals.size(); ++i) {
            if (i) term += " & ";
            term += literals[i];
        }
        terms.push_back(term);
    }
    if (terms.empty()) return "0";
    std::string out;
    for (std::size_t i = 0; i < terms.size(); ++i) {
        if (i) out += " | ";
        out += terms[i];
    }
    return out;
}

std::string canonicalCnf(const TruthTable& table) {
    std::vector<std::string> clauses;
    for (std::size_t row = 0; row < table.outputs.size(); ++row) {
        if (table.outputs[row]) continue;
        if (table.variables.empty()) return "0";
        std::vector<std::string> literals;
        for (std::size_t v = 0; v < table.variables.size(); ++v)
            literals.push_back(
                literal(table, v, table.assignments[row][v] == 0));
        std::string clause = "(";
        for (std::size_t i = 0; i < literals.size(); ++i) {
            if (i) clause += " | ";
            clause += literals[i];
        }
        clause += ")";
        clauses.push_back(clause);
    }
    if (clauses.empty()) return "1";
    std::string out;
    for (std::size_t i = 0; i < clauses.size(); ++i) {
        if (i) out += " & ";
        out += clauses[i];
    }
    return out;
}

std::string minimalSop(const TruthTable& table) {
    const std::size_t n = table.variables.size();
    if (n > 6) return {};
    std::vector<int> minterms;
    for (std::size_t row = 0; row < table.outputs.size(); ++row)
        if (table.outputs[row]) {
            int term = 0;
            for (std::size_t v = 0; v < n; ++v)
                if (table.assignments[row][v])
                    term |= 1 << (n - 1 - v);
            minterms.push_back(term);
        }
    if (minterms.empty()) return "0";
    if (minterms.size() == (std::size_t(1) << n)) return "1";

    struct Term { int value; int dash; bool operator<(const Term& o) const {
        return value != o.value ? value < o.value : dash < o.dash;
    } };
    std::vector<Term> current;
    for (int m : minterms) current.push_back({m, 0});
    std::sort(current.begin(), current.end());
    current.erase(std::unique(current.begin(), current.end(),
                              [](const Term& a, const Term& b) {
                                  return a.value == b.value && a.dash == b.dash;
                              }),
                  current.end());
    std::vector<Term> primes;
    while (!current.empty()) {
        std::vector<Term> next;
        std::vector<char> used(current.size(), 0);
        for (std::size_t i = 0; i < current.size(); ++i) {
            for (std::size_t j = i + 1; j < current.size(); ++j) {
                if (current[i].dash != current[j].dash) continue;
                const int diff = current[i].value ^ current[j].value;
                if (popcount32(static_cast<unsigned>(diff)) != 1) continue;
                if ((diff & ~current[i].dash) != diff) continue;
                used[i] = used[j] = 1;
                next.push_back({current[i].value & ~diff,
                                current[i].dash | diff});
            }
        }
        for (std::size_t i = 0; i < current.size(); ++i)
            if (!used[i]) primes.push_back(current[i]);
        std::sort(next.begin(), next.end());
        next.erase(std::unique(next.begin(), next.end(),
                               [](const Term& a, const Term& b) {
                                   return a.value == b.value && a.dash == b.dash;
                               }),
                   next.end());
        current.swap(next);
    }
    // Deduplicate primes.
    std::sort(primes.begin(), primes.end());
    primes.erase(std::unique(primes.begin(), primes.end(),
                             [](const Term& a, const Term& b) {
                                 return a.value == b.value && a.dash == b.dash;
                             }),
                 primes.end());

    const std::size_t count = minterms.size();
    std::vector<unsigned long long> cover(primes.size(), 0);
    for (std::size_t p = 0; p < primes.size(); ++p) {
        for (std::size_t i = 0; i < count; ++i) {
            const int diff = primes[p].value ^ minterms[i];
            if ((diff & ~primes[p].dash) == 0)
                cover[p] |= 1ULL << i;
        }
    }
    const unsigned long long all = (count == 64) ? ~0ULL : ((1ULL << count) - 1);

    std::vector<int> best;
    std::vector<int> chosen;
    std::size_t bestLiterals = std::numeric_limits<std::size_t>::max();
    std::size_t nodes = 0;

    std::function<void(unsigned long long, std::size_t)> search =
        [&](unsigned long long covered, std::size_t literals) {
            if (++nodes > 500000) return;
            if (covered == all) {
                if (best.empty() || chosen.size() < best.size() ||
                    (chosen.size() == best.size() && literals < bestLiterals)) {
                    best = chosen;
                    bestLiterals = literals;
                }
                return;
            }
            // A cover with more terms than the incumbent cannot win, and an
            // equal-term cover can only win with fewer literals.
            if (!best.empty() &&
                (chosen.size() > best.size() ||
                 (chosen.size() == best.size() && literals >= bestLiterals)))
                return;
            int uncovered = -1;
            int bestCount = 1 << 30;
            for (std::size_t i = 0; i < count; ++i) {
                if (covered & (1ULL << i)) continue;
                int candidates = 0;
                for (std::size_t p = 0; p < primes.size(); ++p)
                    if (cover[p] & (1ULL << i)) ++candidates;
                if (candidates < bestCount) {
                    bestCount = candidates;
                    uncovered = static_cast<int>(i);
                }
            }
            if (uncovered < 0) return;
            for (std::size_t p = 0; p < primes.size(); ++p) {
                if (!(cover[p] & (1ULL << static_cast<std::size_t>(uncovered))))
                    continue;
                chosen.push_back(static_cast<int>(p));
                search(covered | cover[p],
                       literals + static_cast<std::size_t>(
                                      popcount32(static_cast<unsigned>(
                                          (~primes[p].dash) & ((1 << n) - 1)))));
                chosen.pop_back();
            }
        };
    search(0, 0);
    if (best.empty()) return canonicalDnf(table);

    std::vector<std::string> terms;
    for (int index : best) {
        const Term& term = primes[static_cast<std::size_t>(index)];
        const int fixed = (~term.dash) & ((1 << n) - 1);
        if (fixed == 0) return "1";
        std::string text;
        for (std::size_t v = 0; v < n; ++v) {
            const int bit = 1 << (n - 1 - v);
            if (!(fixed & bit)) continue;
            if (!text.empty()) text += " & ";
            text += literal(table, v, (term.value & bit) != 0);
        }
        terms.push_back(text);
    }
    std::string out;
    for (std::size_t i = 0; i < terms.size(); ++i) {
        if (i) out += " | ";
        out += terms[i];
    }
    return out;
}

