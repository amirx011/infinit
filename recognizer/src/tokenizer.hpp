// Byte-level BPE detokenizer for the formula recognizer.
//
// Inference only needs the id -> text direction: the model emits token ids and
// we turn them back into UTF-8.  The vocabulary file is one line per token,
// "<id>\t<byte-level token>", where every character of the token stands for one
// byte through the GPT-2 byte alphabet.  Special tokens are dropped, exactly
// like HuggingFace's ByteLevel decoder.
#ifndef INFINIT_RECOG_TOKENIZER_HPP
#define INFINIT_RECOG_TOKENIZER_HPP

#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

namespace recog {

class Tokenizer {
public:
    // Loads a vocab file.  Returns false and fills `error` when the file is
    // missing or malformed; a partially loaded tokenizer is never usable.
    bool load(const std::string& path, std::string& error);

    // Token id -> raw bytes for that token, or empty when the id is unknown.
    std::string tokenBytes(int id) const;

    // Ids -> UTF-8 text with special tokens removed.
    std::string decode(const std::vector<int>& ids) const;

    int size() const { return static_cast<int>(tokens_.size()); }

    // Byte value for a byte-alphabet code point, or -1.
    static int byteForCodePoint(uint32_t cp);

private:
    std::vector<std::string> tokens_;  // byte-level token text per id
};

}  // namespace recog

#endif  // INFINIT_RECOG_TOKENIZER_HPP
