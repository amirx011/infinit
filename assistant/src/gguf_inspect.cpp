#include "infinit_llm.h"

#include "gguf.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <string>

namespace {

std::string json_escape(const std::string& value) {
    std::string out;
    out.reserve(value.size() + 8);
    for (unsigned char c : value) {
        switch (c) {
            case '"': out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\b': out += "\\b"; break;
            case '\f': out += "\\f"; break;
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            case '\t': out += "\\t"; break;
            default:
                if (c < 0x20) {
                    char buf[7];
                    std::snprintf(buf, sizeof(buf), "\\u%04x", c);
                    out += buf;
                } else {
                    out.push_back(static_cast<char>(c));
                }
        }
    }
    return out;
}

std::string make_json(
    bool valid,
    const std::string& architecture,
    const std::string& quantization,
    long long context_length,
    const std::string& chat_template,
    bool is_split,
    int split_index,
    int split_count,
    long long file_size,
    const std::string& error
) {
    const bool has_template = !chat_template.empty();
    std::string out = "{";
    out += "\"valid\":" + std::string(valid ? "true" : "false");
    out += ",\"architecture\":\"" + json_escape(architecture) + "\"";
    out += ",\"quantization\":\"" + json_escape(quantization) + "\"";
    out += ",\"context_length\":" + std::to_string(context_length);
    out += ",\"has_chat_template\":" + std::string(has_template ? "true" : "false");
    out += ",\"chat_template\":\"" + json_escape(chat_template) + "\"";
    out += ",\"is_split\":" + std::string(is_split ? "true" : "false");
    out += ",\"split_index\":" + std::to_string(split_index);
    out += ",\"split_count\":" + std::to_string(split_count);
    out += ",\"file_size_bytes\":" + std::to_string(file_size);
    if (error.empty()) {
        out += ",\"error\":null";
    } else {
        out += ",\"error\":\"" + json_escape(error) + "\"";
    }
    out += "}";
    return out;
}

char* allocate_copy(const std::string& text) {
    char* out = static_cast<char*>(std::malloc(text.size() + 1));
    if (out == nullptr) return nullptr;
    std::memcpy(out, text.data(), text.size());
    out[text.size()] = '\0';
    return out;
}

bool is_digit_ascii(char c) { return c >= '0' && c <= '9'; }

bool ends_with_ci(const std::string& value, const std::string& suffix) {
    if (value.size() < suffix.size()) return false;
    const size_t offset = value.size() - suffix.size();
    for (size_t i = 0; i < suffix.size(); ++i) {
        const unsigned char a = static_cast<unsigned char>(value[offset + i]);
        const unsigned char b = static_cast<unsigned char>(suffix[i]);
        const unsigned char la = (a >= 'A' && a <= 'Z') ? (a + 32) : a;
        const unsigned char lb = (b >= 'A' && b <= 'Z') ? (b + 32) : b;
        if (la != lb) return false;
    }
    return true;
}

std::string five_digits(int value) {
    char buf[16];
    std::snprintf(buf, sizeof(buf), "%05d", value);
    return buf;
}

struct SplitName {
    bool matched = false;
    std::string base;
    int index = 1;
    int count = 1;
};

SplitName parse_split_name(const std::string& filename) {
    SplitName out;
    std::string candidate = filename;
    // The downloader and importer inspect files while they are still staged
    // as `<name>.gguf.part`, so treat the trailing `.part` as transparent.
    if (ends_with_ci(candidate, ".part")) {
        candidate = candidate.substr(0, candidate.size() - 5);
    }
    if (!ends_with_ci(candidate, ".gguf")) return out;
    const std::string stem = candidate.substr(0, candidate.size() - 5);
    const size_t marker = stem.rfind("-of-");
    if (marker == std::string::npos) return out;
    if (marker < 6 || marker + 4 + 5 != stem.size()) return out;
    if (stem[marker - 6] != '-') return out;
    const std::string idx = stem.substr(marker - 5, 5);
    const std::string count = stem.substr(marker + 4, 5);
    for (char c : idx) if (!is_digit_ascii(c)) return out;
    for (char c : count) if (!is_digit_ascii(c)) return out;
    const int index_value = std::atoi(idx.c_str());
    const int count_value = std::atoi(count.c_str());
    if (count_value < 1 || index_value < 1 || index_value > count_value) return out;
    out.matched = true;
    out.base = stem.substr(0, marker - 6);
    out.index = index_value;
    out.count = count_value;
    return out;
}

bool split_siblings_present(
    const std::filesystem::path& dir,
    const std::string& base,
    int index,
    int count
) {
    for (int i = 1; i <= count; ++i) {
        if (i == index) continue;
        const std::string sibling =
            base + "-" + five_digits(i) + "-of-" + five_digits(count) + ".gguf";
        std::error_code check_ec;
        const bool exists =
            std::filesystem::exists(dir / sibling, check_ec) &&
            !check_ec && std::filesystem::is_regular_file(dir / sibling, check_ec);
        if (!exists) return false;
    }
    return true;
}

std::string kv_string(const gguf_context* ctx, const char* key) {
    if (ctx == nullptr) return {};
    const int64_t id = gguf_find_key(ctx, key);
    if (id < 0 || gguf_get_kv_type(ctx, id) != GGUF_TYPE_STRING) return {};
    const char* raw = gguf_get_val_str(ctx, id);
    return raw == nullptr ? std::string() : std::string(raw);
}

bool kv_u64(const gguf_context* ctx, const char* key, uint64_t& out) {
    if (ctx == nullptr) return false;
    const int64_t id = gguf_find_key(ctx, key);
    if (id < 0) return false;
    switch (gguf_get_kv_type(ctx, id)) {
        case GGUF_TYPE_UINT8: out = gguf_get_val_u8(ctx, id); return true;
        case GGUF_TYPE_UINT16: out = gguf_get_val_u16(ctx, id); return true;
        case GGUF_TYPE_UINT32: out = gguf_get_val_u32(ctx, id); return true;
        case GGUF_TYPE_UINT64: out = gguf_get_val_u64(ctx, id); return true;
        case GGUF_TYPE_INT8:
            if (gguf_get_val_i8(ctx, id) < 0) return false;
            out = static_cast<uint64_t>(gguf_get_val_i8(ctx, id));
            return true;
        case GGUF_TYPE_INT16:
            if (gguf_get_val_i16(ctx, id) < 0) return false;
            out = static_cast<uint64_t>(gguf_get_val_i16(ctx, id));
            return true;
        case GGUF_TYPE_INT32:
            if (gguf_get_val_i32(ctx, id) < 0) return false;
            out = static_cast<uint64_t>(gguf_get_val_i32(ctx, id));
            return true;
        case GGUF_TYPE_INT64:
            if (gguf_get_val_i64(ctx, id) < 0) return false;
            out = static_cast<uint64_t>(gguf_get_val_i64(ctx, id));
            return true;
        default:
            return false;
    }
}

std::string quant_name(uint64_t file_type) {
    switch (file_type & ~uint64_t{1024}) {
        case 0: return "F32";
        case 1: return "F16";
        case 2: return "Q4_0";
        case 3: return "Q4_1";
        case 7: return "Q8_0";
        case 8: return "Q5_0";
        case 9: return "Q5_1";
        case 10: return "Q2_K";
        case 11: return "Q3_K_S";
        case 12: return "Q3_K_M";
        case 13: return "Q3_K_L";
        case 14: return "Q4_K_S";
        case 15: return "Q4_K_M";
        case 16: return "Q5_K_S";
        case 17: return "Q5_K_M";
        case 18: return "Q6_K";
        case 19: return "IQ2_XXS";
        case 20: return "IQ2_XS";
        case 21: return "Q2_K_S";
        case 22: return "IQ3_XS";
        case 23: return "IQ3_XXS";
        case 24: return "IQ1_S";
        case 25: return "IQ4_NL";
        case 26: return "IQ3_S";
        case 27: return "IQ3_M";
        case 28: return "IQ2_S";
        case 29: return "IQ2_M";
        case 30: return "IQ4_XS";
        case 31: return "IQ1_M";
        case 32: return "BF16";
        case 36: return "TQ1_0";
        case 37: return "TQ2_0";
        case 38: return "MXFP4_MOE";
        case 39: return "NVFP4";
        case 40: return "Q1_0";
        case 41: return "Q2_0";
        case 42: return "F8_E4M3";
        case 143: return "PTQ1_0";
        default: return "unknown";
    }
}

}  // namespace

extern "C" char* infinit_llm_inspect_gguf_json(const char* file_path_utf8) {
    try {
        if (file_path_utf8 == nullptr || file_path_utf8[0] == '\0') {
            return allocate_copy(make_json(
                false, {}, {}, 0, {}, false, 0, 1, 0, "invalid_argument"));
        }
        const std::string path(file_path_utf8);
        std::error_code ec;
        const std::filesystem::path fs_path(path);
        const uint64_t file_size = std::filesystem::exists(fs_path, ec) && !ec
            ? static_cast<uint64_t>(std::filesystem::file_size(fs_path, ec))
            : 0;
        if (ec || !std::filesystem::is_regular_file(fs_path, ec)) {
            return allocate_copy(make_json(
                false, {}, {}, 0, {}, false, 0, 1, 0, "file_not_found"));
        }

        std::FILE* file = std::fopen(path.c_str(), "rb");
        if (file == nullptr) {
            return allocate_copy(make_json(
                false, {}, {}, 0, {}, false, 0, 1, file_size, "open_failed"));
        }
        unsigned char header[8] = {};
        const size_t got = std::fread(header, 1, sizeof(header), file);
        std::fclose(file);
        if (got < 4 || std::memcmp(header, "GGUF", 4) != 0) {
            return allocate_copy(make_json(
                false, {}, {}, 0, {}, false, 0, 1, file_size, "invalid_magic"));
        }
        if (got < 8) {
            return allocate_copy(make_json(
                false, {}, {}, 0, {}, false, 0, 1, file_size, "truncated_header"));
        }
        const uint32_t version =
            static_cast<uint32_t>(header[4]) |
            (static_cast<uint32_t>(header[5]) << 8) |
            (static_cast<uint32_t>(header[6]) << 16) |
            (static_cast<uint32_t>(header[7]) << 24);
        if (version < 2 || version > 3) {
            return allocate_copy(make_json(
                false, {}, {}, 0, {}, false, 0, 1, file_size, "unsupported_version"));
        }

        const std::string filename = fs_path.filename().string();
        const SplitName split_name = parse_split_name(filename);
        bool is_split = split_name.matched && split_name.count > 1;
        int split_index = split_name.matched ? split_name.index - 1 : 0;
        int split_count = split_name.matched ? split_name.count : 1;
        bool missing_siblings = false;
        const std::filesystem::path dir = fs_path.parent_path();
        if (split_name.matched && split_name.count > 1) {
            missing_siblings = !split_siblings_present(
                dir, split_name.base, split_name.index, split_name.count);
        }

        gguf_init_params params{};
        params.no_alloc = true;
        params.ctx = nullptr;
        gguf_context* ctx = gguf_init_from_file(path.c_str(), params);
        if (ctx == nullptr) {
            return allocate_copy(make_json(
                false, {}, {}, 0, {}, is_split, split_index, split_count,
                file_size, "invalid_gguf"));
        }

        const std::string architecture = kv_string(ctx, "general.architecture");
        const std::string chat_template = kv_string(ctx, "tokenizer.chat_template");
        uint64_t file_type = 0;
        const bool has_file_type = kv_u64(ctx, "general.file_type", file_type);
        const std::string quantization =
            has_file_type ? quant_name(file_type) : std::string();
        uint64_t context_length = 0;
        if (!architecture.empty()) {
            const std::string key = architecture + ".context_length";
            kv_u64(ctx, key.c_str(), context_length);
        }
        uint64_t meta_split_count = 0;
        uint64_t meta_split_no = 0;
        if (kv_u64(ctx, "split.count", meta_split_count) && meta_split_count > 1) {
            is_split = true;
            split_count = static_cast<int>(meta_split_count);
            int shard_index = split_index + 1;
            if (kv_u64(ctx, "split.no", meta_split_no) &&
                meta_split_no < meta_split_count) {
                split_index = static_cast<int>(meta_split_no);
                shard_index = split_index + 1;
            }
            if (!split_name.matched) {
                std::string stem = filename;
                if (ends_with_ci(stem, ".part")) {
                    stem = stem.substr(0, stem.size() - 5);
                }
                if (ends_with_ci(stem, ".gguf")) {
                    stem = stem.substr(0, stem.size() - 5);
                }
                missing_siblings = !split_siblings_present(
                    dir, stem, shard_index, split_count);
            }
        }
        gguf_free(ctx);

        std::string error;
        if (missing_siblings) {
            error = "missing_split_shards";
        }
        return allocate_copy(make_json(
            error.empty(),
            architecture,
            quantization,
            static_cast<long long>(context_length),
            chat_template,
            is_split,
            split_index,
            split_count,
            static_cast<long long>(file_size),
            error));
    } catch (...) {
        return allocate_copy(make_json(
            false, {}, {}, 0, {}, false, 0, 1, 0, "internal_error"));
    }
}
