#include "tokenizer.hpp"

#include <array>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <sstream>
#include <unordered_map>

namespace infinit::scan {
namespace {

// GPT-2's byte alphabet: the printable bytes map to themselves and the
// remaining 68 bytes map into U+0100.. so every byte has a printable glyph.
struct ByteAlphabet {
    std::array<uint32_t, 256> byteToCode{};
    std::unordered_map<uint32_t, int> codeToByte;

    ByteAlphabet() {
        std::array<bool, 256> taken{};
        uint32_t next = 256;
        for (int b = 0; b < 256; ++b) {
            const bool printable = (b >= 33 && b <= 126) || (b >= 161 && b <= 172) ||
                                   (b >= 174 && b <= 255);
            if (printable) {
                byteToCode[static_cast<size_t>(b)] = static_cast<uint32_t>(b);
                taken[static_cast<size_t>(b)] = true;
            }
        }
        for (int b = 0; b < 256; ++b) {
            if (!taken[static_cast<size_t>(b)]) {
                byteToCode[static_cast<size_t>(b)] = next++;
            }
        }
        for (int b = 0; b < 256; ++b) {
            codeToByte[byteToCode[static_cast<size_t>(b)]] = b;
        }
    }
};

const ByteAlphabet& alphabet() {
    static const ByteAlphabet a;
    return a;
}

// Decodes one UTF-8 code point.  Invalid input is consumed byte by byte, which
// keeps the decoder total: a corrupted vocab entry never throws.
uint32_t nextCodePoint(const std::string& s, size_t& i) {
    const unsigned char c = static_cast<unsigned char>(s[i]);
    int extra = 0;
    uint32_t cp = 0;
    if (c < 0x80) {
        ++i;
        return c;
    }
    if ((c & 0xE0) == 0xC0) {
        extra = 1;
        cp = c & 0x1F;
    } else if ((c & 0xF0) == 0xE0) {
        extra = 2;
        cp = c & 0x0F;
    } else if ((c & 0xF8) == 0xF0) {
        extra = 3;
        cp = c & 0x07;
    } else {
        ++i;
        return 0xFFFD;
    }
    if (i + static_cast<size_t>(extra) >= s.size()) {
        ++i;
        return 0xFFFD;
    }
    for (int k = 1; k <= extra; ++k) {
        const unsigned char cc = static_cast<unsigned char>(s[i + static_cast<size_t>(k)]);
        if ((cc & 0xC0) != 0x80) {
            ++i;
            return 0xFFFD;
        }
        cp = (cp << 6) | (cc & 0x3F);
    }
    i += static_cast<size_t>(extra) + 1;
    return cp;
}

bool isSpecial(const std::string& token) {
    return token == "<pad>" || token == "<s>" || token == "</s>" ||
           token == "<unk>" || token == "<mask>";
}

}  // namespace

int Tokenizer::byteForCodePoint(uint32_t cp) {
    const auto& map = alphabet().codeToByte;
    auto it = map.find(cp);
    return it == map.end() ? -1 : it->second;
}

bool Tokenizer::load(const std::string& path, std::string& error) {
    std::ifstream in(path, std::ios::binary);
    if (!in) {
        error = "cannot open vocabulary: " + path;
        return false;
    }
    tokens_.clear();
    std::string line;
    int expected = 0;
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty()) continue;
        const size_t tab = line.find('\t');
        if (tab == std::string::npos) {
            error = "vocabulary line without a tab: " + line;
            return false;
        }
        const int id = std::atoi(line.substr(0, tab).c_str());
        if (id != expected) {
            error = "vocabulary ids are not contiguous at id " + std::to_string(expected);
            return false;
        }
        tokens_.push_back(line.substr(tab + 1));
        ++expected;
    }
    if (tokens_.empty()) {
        error = "vocabulary is empty: " + path;
        return false;
    }
    return true;
}

std::string Tokenizer::tokenBytes(int id) const {
    if (id < 0 || id >= static_cast<int>(tokens_.size())) return {};
    const std::string& token = tokens_[static_cast<size_t>(id)];
    if (isSpecial(token)) return {};
    std::string out;
    out.reserve(token.size());
    size_t i = 0;
    while (i < token.size()) {
        const uint32_t cp = nextCodePoint(token, i);
        const int b = byteForCodePoint(cp);
        if (b < 0) continue;  // not a byte-alphabet character; drop it
        out += static_cast<char>(static_cast<unsigned char>(b));
    }
    return out;
}

std::string Tokenizer::decode(const std::vector<int>& ids) const {
    std::string out;
    for (int id : ids) out += tokenBytes(id);
    return out;
}

}  // namespace infinit::scan
