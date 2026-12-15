// Fragment of topics_discrete.cpp — compiled in the same translation unit, so
// linkage and behavior are unchanged.
using infinit::discrete::Congruence;
using infinit::discrete::ClosedForm;
using infinit::discrete::TruthTable;
using infinit::discrete::WeightedEdge;
using infinit::discrete::GroupTable;
using infinit::discrete::GroupAxiomWitness;
using infinit::discrete::Permutation;
using infinit::probability::DiscreteLawAnalysis;
using infinit::probability::analyzeDiscreteLaw;
using infinit::probability::discreteMomentGeneratingFunction;
using infinit::probability::discreteCumulantGeneratingFunction;
using infinit::probability::JointPmfTable;
using infinit::probability::JointPmfAnalysis;
using infinit::probability::analyzeJointPmf;
using infinit::probability::jointCorrelation;
using infinit::probability::MarkovChainResult;
using infinit::probability::MomentSummary;
using infinit::probability::RegressionResult;
using infinit::probability::TestResult;
using infinit::probability::WelfordStats;

Result baseResult(const std::string& typeId) {
    Result r;
    r.ok = true;
    r.mode = "topic";
    r.typeId = typeId;
    r.engine = "native";
    r.closedForm = true;
    r.verified = true;
    return r;
}

Result codedFailure(const std::string& code) {
    Result r;
    r.ok = false;
    r.mode = "topic";
    r.errorCode = code;
    r.verified = false;
    return r;
}

/// Exact answer: a rational printed as the simplest answer, with a labelled
/// LaTeX line for the proof card.
void answerExact(Result& r, const Rational& value, const std::string& latex) {
    r.solution = Num(value);
    r.solutionLatex = latex.empty() ? toLatex(Num(value)) : latex;
}

/// An answer that reads as a sentence/formula, for counts that are already
/// exact integers or for structured results (truth tables, graph reports).
void answerText(Result& r, const std::string& plain, const std::string& latex) {
    r.solution = Sym(plain);
    r.solutionLatex = latex;
}

/// Numeric answer.  The caller has already decided that no closed form exists.
void answerNumeric(Result& r, double value, const std::string& latex) {
    r.closedForm = false;
    r.hasNumeric = true;
    r.numericValue = value;
    const std::string shown = formatNumber(value, 10, 0.0);
    r.solution = Sym(shown);
    r.solutionLatex = latex.empty() ? shown : latex;
}

// ------------------------------------------------------------------ parsing

std::string trimCopy(std::string s) {
    while (!s.empty() && (s.front() == ' ' || s.front() == '\t' ||
                          s.front() == '\n' || s.front() == '\r'))
        s.erase(s.begin());
    while (!s.empty() && (s.back() == ' ' || s.back() == '\t' ||
                          s.back() == '\n' || s.back() == '\r'))
        s.pop_back();
    return s;
}

std::string lowerCopy(std::string s) {
    for (char& c : s)
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

/// One finite decimal token.  Used for optional scalars that must be told
/// apart from an absent field.
bool parseDoubleToken(const std::string& text, double* out) {
    const std::string t = trimCopy(text);
    if (t.empty()) return false;
    errno = 0;
    char* end = nullptr;
    const double value = std::strtod(t.c_str(), &end);
    if (errno == ERANGE || end == t.c_str() || *end != '\0' ||
        !std::isfinite(value))
        return false;
    *out = value;
    return true;
}

std::vector<std::string> splitOn(const std::string& text, char a, char b) {
    std::vector<std::string> out;
    std::string current;
    for (const char ch : text) {
        if (ch == a || ch == b) {
            const std::string token = trimCopy(current);
            if (!token.empty()) out.push_back(token);
            current.clear();
        } else {
            current.push_back(ch);
        }
    }
    const std::string token = trimCopy(current);
    if (!token.empty()) out.push_back(token);
    return out;
}

bool parseExactInteger(const std::string& text, long long* out) {
    if (text.empty()) return false;
    errno = 0;
    char* end = nullptr;
    const long long value = std::strtoll(text.c_str(), &end, 10);
    if (errno == ERANGE) return false;
    if (end == text.c_str() || *end != '\0') return false;
    *out = value;
    return true;
}

bool parseRationalToken(const std::string& token, Rational* out) {
    const std::string t = trimCopy(token);
    if (t.empty()) return false;
    const std::size_t slash = t.find('/');
    if (slash != std::string::npos) {
        const std::string left = trimCopy(t.substr(0, slash));
        const std::string right = trimCopy(t.substr(slash + 1));
        long long n = 0, d = 0;
        if (!parseExactInteger(left, &n) || !parseExactInteger(right, &d) || d == 0)
            return false;
        *out = Rational(n, d);
        return true;
    }
    long long integer = 0;
    if (parseExactInteger(t, &integer)) {
        // An integer stays exact at its full width; scaling by 1e9 would lose
        // anything above 2^53 and overflow int64 near 9.22e9.
        *out = Rational(integer, 1);
        return true;
    }
    // Decimal (optionally with an exponent): scale the digits into an exact
    // numerator over a power of ten, digit by digit.  Rounding through a
    // double would turn 1e-12 into zero and truncate long integers.
    std::size_t i = 0;
    bool negative = false;
    if (t[i] == '+' || t[i] == '-') {
        negative = t[i] == '-';
        ++i;
    }
    std::string digits;
    int scale = 0;
    bool point = false;
    for (; i < t.size(); ++i) {
        const char ch = t[i];
        if (ch == '.' && !point) {
            point = true;
            continue;
        }
        if (ch < '0' || ch > '9') break;
        digits.push_back(ch);
        if (point) ++scale;
    }
    if (digits.empty()) return false;
    if (i < t.size() && (t[i] == 'e' || t[i] == 'E')) {
        ++i;
        bool exponentNegative = false;
        if (i < t.size() && (t[i] == '+' || t[i] == '-')) {
            exponentNegative = t[i] == '-';
            ++i;
        }
        if (i >= t.size()) return false;
        long long exponent = 0;
        for (; i < t.size(); ++i) {
            const char ch = t[i];
            if (ch < '0' || ch > '9') return false;
            if (exponent > 1000) return false;
            exponent = exponent * 10 + (ch - '0');
        }
        scale += static_cast<int>(exponentNegative ? exponent : -exponent);
    } else if (i != t.size()) {
        return false;
    }
    if (scale < 0) {
        for (int k = 0; k < -scale; ++k) digits.push_back('0');
        scale = 0;
    }
    if (scale > 18) return false;
    const std::size_t first = digits.find_first_not_of('0');
    if (first == std::string::npos) {
        *out = Rational(0);
        return true;
    }
    digits.erase(0, first);
    long long numerator = 0;
    for (const char ch : digits) {
        const int digit = ch - '0';
        if (numerator > (std::numeric_limits<long long>::max() - digit) / 10)
            return false;
        numerator = numerator * 10 + digit;
    }
    long long denominator = 1;
    for (int k = 0; k < scale; ++k) denominator *= 10;
    *out = Rational(negative ? -numerator : numerator, denominator);
    return true;
}

bool parseRationalList(const std::string& text, std::vector<Rational>* out) {
    const auto tokens = splitOn(text, ',', ';');
    if (tokens.empty()) return false;
    out->clear();
    for (const auto& token : tokens) {
        Rational value;
        if (!parseRationalToken(token, &value)) return false;
        out->push_back(value);
    }
    return true;
}

bool parseDoubleList(const std::string& text, std::vector<double>* out) {
    // The statistics workbenches accept a column pasted from a spreadsheet:
    // commas, semicolons, tabs, spaces and newlines all separate values.
    std::vector<std::string> tokens;
    std::string current;
    for (const char ch : text) {
        if (ch == ',' || ch == ';' ||
            std::isspace(static_cast<unsigned char>(ch))) {
            if (!current.empty()) {
                tokens.push_back(current);
                current.clear();
            }
        } else {
            current.push_back(ch);
        }
    }
    if (!current.empty()) tokens.push_back(current);
    if (tokens.empty()) return false;
    out->clear();
    for (const auto& token : tokens) {
        char* end = nullptr;
        const double value = std::strtod(token.c_str(), &end);
        if (end == token.c_str() || *end != '\0' || !std::isfinite(value))
            return false;
        out->push_back(value);
    }
    return true;
}

bool parseIntList(const std::string& text, std::vector<long long>* out) {
    const auto tokens = splitOn(text, ',', ';');
    if (tokens.empty()) return false;
    out->clear();
    for (const auto& token : tokens) {
        char* end = nullptr;
        const long long value = std::strtoll(token.c_str(), &end, 10);
        if (end == token.c_str() || *end != '\0') return false;
        out->push_back(value);
    }
    return true;
}

bool parse01Matrix(const std::string& text, std::vector<std::vector<int>>* out) {
    const auto rows = splitOn(text, ';', '\n');
    if (rows.empty()) return false;
    out->clear();
    for (const auto& row : rows) {
        std::vector<double> cells;
        if (!parseDoubleList(row, &cells) || cells.empty()) return false;
        std::vector<int> values;
        values.reserve(cells.size());
        for (double cell : cells) {
            if (cell != 0.0 && cell != 1.0) return false;
            values.push_back(cell == 1.0 ? 1 : 0);
        }
        out->push_back(std::move(values));
        if (out->size() > 64) return false;
    }
    const std::size_t n = out->size();
    for (const auto& row : *out)
        if (row.size() != n) return false;
    return true;
}

bool parseTable(const std::string& text, std::vector<std::vector<double>>* out) {
    const auto rows = splitOn(text, ';', '\n');
    if (rows.size() < 2) return false;
    out->clear();
    for (const auto& row : rows) {
        std::vector<double> values;
        if (!parseDoubleList(row, &values) || values.empty()) return false;
        for (double value : values)
            if (!(value >= 0.0)) return false;
        if (!out->empty() && values.size() != out->front().size()) return false;
        out->push_back(std::move(values));
    }
    return out->front().size() >= 2;
}

struct EdgeSpec {
    int from{0};
    int to{0};
    long long weight{1};
};


bool parseEdges(const std::string& text, std::vector<EdgeSpec>* out) {
    const auto tokens = splitOn(text, ',', ';');
    if (tokens.empty()) return false;
    out->clear();
    for (const auto& token : tokens) {
        const std::size_t dash = token.find('-');
        if (dash == std::string::npos) return false;
        const std::size_t colon = token.find(':', dash + 1);
        const std::string fromText = trimCopy(token.substr(0, dash));
        const std::string toText = trimCopy(token.substr(
            dash + 1, colon == std::string::npos ? std::string::npos
                                                 : colon - dash - 1));
        char* end = nullptr;
        const long long from = std::strtoll(fromText.c_str(), &end, 10);
        if (end == fromText.c_str() || *end != '\0') return false;
        const long long to = std::strtoll(toText.c_str(), &end, 10);
        if (end == toText.c_str() || *end != '\0') return false;
        long long weight = 1;
        if (colon != std::string::npos) {
            const std::string weightText = trimCopy(token.substr(colon + 1));
            weight = std::strtoll(weightText.c_str(), &end, 10);
            if (end == weightText.c_str() || *end != '\0') return false;
        }
        // Vertex labels are stored as int; a wider literal would be truncated
        // into a different vertex instead of being rejected.
        if (from > std::numeric_limits<int>::max() ||
            to > std::numeric_limits<int>::max()) {
            return false;
        }
        out->push_back(EdgeSpec{static_cast<int>(from), static_cast<int>(to),
                                weight});
    }
    return true;
}

/// Reads an integer parameter and refuses a value that does not round-trip.
bool intParam(const TopicRequest& req, const std::string& key, long long fallback,
              long long* out) {
    // An integer typed into the workbench arrives as text and keeps its full
    // 64-bit value here; routing it through a double would round anything
    // above 2^53 (large moduli in the number-theory topics).
    long long exact = 0;
    if (parseExactInteger(trimCopy(req.text(key, "")), &exact)) {
        *out = exact;
        return true;
    }
    const double v = req.number(key, static_cast<double>(fallback));
    if (!std::isfinite(v)) return false;
    const double rounded = std::round(v);
    if (std::fabs(v - rounded) > 1e-9) return false;
    if (rounded < -9.0e18 || rounded > 9.0e18) return false;
    *out = static_cast<long long>(rounded);
    return true;
}

// Hyndman–Fan quantile definitions 1–9.  The names match the methods NumPy
// exposes, so the oracle can compare them one-to-one.
enum class QuantileMethod {
    InvertedCdf,
    AveragedInvertedCdf,
    ClosestObservation,
    InterpolatedInvertedCdf,
    Hazen,
    Weibull,
    Linear,
    MedianUnbiased,
    NormalUnbiased,
};

bool parseQuantileMethod(const std::string& raw, QuantileMethod* out) {
    std::string name;
    for (const char c : trimCopy(raw))
        name.push_back(static_cast<char>(
            std::tolower(static_cast<unsigned char>(c))));
    if (name == "inverted_cdf" || name == "type1" || name == "1") {
        *out = QuantileMethod::InvertedCdf;
    } else if (name == "averaged_inverted_cdf" || name == "type2" ||
               name == "2") {
        *out = QuantileMethod::AveragedInvertedCdf;
    } else if (name == "closest_observation" || name == "type3" ||
               name == "3") {
        *out = QuantileMethod::ClosestObservation;
    } else if (name == "interpolated_inverted_cdf" || name == "type4" ||
               name == "4") {
        *out = QuantileMethod::InterpolatedInvertedCdf;
    } else if (name == "hazen" || name == "type5" || name == "5") {
        *out = QuantileMethod::Hazen;
    } else if (name == "weibull" || name == "type6" || name == "6") {
        *out = QuantileMethod::Weibull;
    } else if (name == "linear" || name == "type7" || name == "7") {
        *out = QuantileMethod::Linear;
    } else if (name == "median_unbiased" || name == "type8" || name == "8") {
        *out = QuantileMethod::MedianUnbiased;
    } else if (name == "normal_unbiased" || name == "type9" || name == "9") {
        *out = QuantileMethod::NormalUnbiased;
    } else {
        return false;
    }
    return true;
}

double quantileSorted(const std::vector<double>& sorted, double p,
                      QuantileMethod method) {
    if (sorted.empty()) return std::numeric_limits<double>::quiet_NaN();
    const std::size_t n = sorted.size();
    if (n == 1 || p <= 0.0) return sorted.front();
    if (p >= 1.0) return sorted.back();
    const double np = static_cast<double>(n) * p;

    // The two step-function definitions choose an order statistic rather than
    // interpolating.  `closest_observation` breaks a tie toward the even
    // one-based rank, exactly as Hyndman–Fan define type 3.
    if (method == QuantileMethod::InvertedCdf ||
        method == QuantileMethod::ClosestObservation) {
        const double index = method == QuantileMethod::InvertedCdf
                                 ? np - 1.0
                                 : np - 1.5;
        const double lower = std::floor(index);
        const double gamma = index - lower;
        const long long previous = static_cast<long long>(lower);
        const long long next = previous + 1;
        const bool choosePrevious =
            method == QuantileMethod::InvertedCdf
                ? gamma == 0.0
                : gamma == 0.0 && previous % 2 != 0;
        long long chosen = choosePrevious ? previous : next;
        if (chosen < 0) chosen = 0;
        if (chosen >= static_cast<long long>(n))
            chosen = static_cast<long long>(n) - 1;
        return sorted[static_cast<std::size_t>(chosen)];
    }

    double index = 0.0;
    switch (method) {
        case QuantileMethod::AveragedInvertedCdf: index = np - 1.0; break;
        case QuantileMethod::InterpolatedInvertedCdf: index = np - 1.0; break;
        case QuantileMethod::Hazen: index = np - 0.5; break;
        case QuantileMethod::Weibull: index = np + p - 1.0; break;
        case QuantileMethod::Linear: index = static_cast<double>(n - 1) * p; break;
        case QuantileMethod::MedianUnbiased:
            index = (static_cast<double>(n) + 1.0 / 3.0) * p - 2.0 / 3.0;
            break;
        case QuantileMethod::NormalUnbiased:
            index = (static_cast<double>(n) + 1.0 / 4.0) * p - 5.0 / 8.0;
            break;
        default: break;
    }
    if (index < 0.0) return sorted.front();
    if (index >= static_cast<double>(n - 1)) return sorted.back();
    const std::size_t lo = static_cast<std::size_t>(std::floor(index));
    const double gamma = index - static_cast<double>(lo);
    double weight = gamma;
    if (method == QuantileMethod::AveragedInvertedCdf)
        weight = gamma == 0.0 ? 0.5 : 1.0;
    return sorted[lo] + weight * (sorted[lo + 1] - sorted[lo]);
}

double quantileType7(const std::vector<double>& sorted, double p) {
    return quantileSorted(sorted, p, QuantileMethod::Linear);
}

std::string joinRationals(const std::vector<Rational>& values) {
    std::ostringstream out;
    for (std::size_t i = 0; i < values.size(); ++i) {
        if (i) out << ", ";
        out << toPlain(Num(values[i]));
    }
    return out.str();
}

