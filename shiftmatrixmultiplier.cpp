#include "shiftmatrixmultiplier.h"
#include <algorithm>
#include <cctype>

namespace {
std::string trim_str(const std::string& str) {
    size_t first = str.find_first_not_of(" \t\r\n");
    if (first == std::string::npos) return "";
    size_t last = str.find_last_not_of(" \t\r\n");
    return str.substr(first, (last - first + 1));
}
} // namespace

// Побайтовое чтение unsigned char снизу вверх (LSB first)
BitVec ShiftMatrixMultiplier::from_raw_bytes(std::istream& in, size_t max_bits_needed) {
    BitVec bits;
    char ch;
    while (in.get(ch)) {
        unsigned char byte = static_cast<unsigned char>(ch);
        for (int b = 0; b < 8; ++b) {
            bits.push_back((byte >> b) & 1);
            if (max_bits_needed > 0 && bits.size() >= max_bits_needed) {
                return bits; // Мгновенная остановка чтения файла на нужном разряде!
            }
        }
    }
    while (bits.size() > 1 && bits.back() == 0) bits.pop_back();
    return bits.empty() ? BitVec{0} : bits;
}

BitVec ShiftMatrixMultiplier::from_text_stream(std::istream& in, InputTextFormat fmt, size_t max_bits_needed) {
    std::string content;
    std::string line;
    while (std::getline(in, line)) {
        for (char c : line) {
            if (!std::isspace(static_cast<unsigned char>(c))) {
                content.push_back(c);
            }
        }
    }
    return from_string(content, fmt, max_bits_needed);
}

BitVec ShiftMatrixMultiplier::from_string(const std::string& raw, InputTextFormat fmt, size_t max_bits_needed) {
    std::string s = trim_str(raw);
    if (s.empty() || s == "0") return {0};

    // Синтетические генераторы: "rand:50000" или "sparse:50000"
    if (s.rfind("rand:", 0) == 0 || s.rfind("sparse:", 0) == 0) {
        bool is_sparse = (s[0] == 's');
        size_t len = std::stoull(s.substr(is_sparse ? 7 : 5));
        if (len == 0) return {0};
        if (max_bits_needed > 0 && len > max_bits_needed) {
            len = max_bits_needed;
        }
        BitVec bits(len, 0);
        uint32_t seed = is_sparse ? 1337u : 42u;
        for (size_t i = 0; i < len; ++i) {
            seed = seed * 1664525u + 1013904223u;
            if (is_sparse) {
                bits[i] = (i % 64 == 0) ? 1 : 0;
            } else {
                bits[i] = (seed >> 31) & 1;
            }
        }
        bits[0] = 1;
        if (len > 1) bits[len - 1] = 1;
        return bits;
    }

    // Разбор HEX (по умолчанию для --bin строковых литералов и --text --hex)
    if (fmt == InputTextFormat::HEX) {
        size_t start_idx = 0;
        if (s.size() >= 2 && s[0] == '0' && (s[1] == 'x' || s[1] == 'X')) {
            start_idx = 2;
        }
        BitVec bits;
        for (int i = static_cast<int>(s.size()) - 1; i >= static_cast<int>(start_idx); --i) {
            char c = static_cast<char>(std::tolower(static_cast<unsigned char>(s[i])));
            int val = -1;
            if (c >= '0' && c <= '9') val = c - '0';
            else if (c >= 'a' && c <= 'f') val = 10 + (c - 'a');
            if (val < 0) continue;

            for (int b = 0; b < 4; ++b) {
                bits.push_back((val >> b) & 1);
                if (max_bits_needed > 0 && bits.size() >= max_bits_needed) {
                    return bits;
                }
            }
        }
        while (bits.size() > 1 && bits.back() == 0) bits.pop_back();
        return bits.empty() ? BitVec{0} : bits;
    }

    // Разбор двоичной строки BITS (0 и 1)
    if (fmt == InputTextFormat::BITS) {
        size_t start_idx = 0;
        if (s.size() >= 2 && s[0] == '0' && (s[1] == 'b' || s[1] == 'B')) {
            start_idx = 2;
        }
        BitVec bits;
        for (int i = static_cast<int>(s.size()) - 1; i >= static_cast<int>(start_idx); --i) {
            if (s[i] == '0' || s[i] == '1') {
                bits.push_back(static_cast<uint8_t>(s[i] - '0'));
                if (max_bits_needed > 0 && bits.size() >= max_bits_needed) {
                    return bits;
                }
            }
        }
        while (bits.size() > 1 && bits.back() == 0) bits.pop_back();
        return bits.empty() ? BitVec{0} : bits;
    }

    // Разбор десятичной строки DEC произвольной длины
    BitVec bits;
    std::string dec = s;
    while (!dec.empty() && dec != "0") {
        int rem = 0;
        std::string next_dec;
        for (char c : dec) {
            if (!std::isdigit(static_cast<unsigned char>(c))) continue;
            int cur = rem * 10 + (c - '0');
            int q = cur / 2;
            rem = cur % 2;
            if (!next_dec.empty() || q > 0) {
                next_dec.push_back(static_cast<char>('0' + q));
            }
        }
        bits.push_back(static_cast<uint8_t>(rem));
        if (max_bits_needed > 0 && bits.size() >= max_bits_needed) {
            return bits;
        }
        dec = next_dec;
    }
    return bits.empty() ? BitVec{0} : bits;
}

std::string ShiftMatrixMultiplier::to_decimal(const BitVec& bits) {
    std::string dec = "0";
    for (int i = static_cast<int>(bits.size()) - 1; i >= 0; --i) {
        int carry = bits[i];
        for (int j = static_cast<int>(dec.size()) - 1; j >= 0; --j) {
            int val = (dec[j] - '0') * 2 + carry;
            dec[j] = static_cast<char>('0' + (val % 10));
            carry = val / 10;
        }
        if (carry > 0) {
            dec.insert(dec.begin(), static_cast<char>('0' + carry));
        }
    }
    return dec;
}

std::string ShiftMatrixMultiplier::to_hex(const BitVec& bits) {
    if (bits.empty()) return "0";
    const char* hex_chars = "0123456789abcdef";
    std::string res;
    size_t num_nibbles = (bits.size() + 3) / 4;
    res.reserve(num_nibbles);

    for (int n = static_cast<int>(num_nibbles) - 1; n >= 0; --n) {
        uint8_t val = 0;
        for (int b = 0; b < 4; ++b) {
            size_t idx = static_cast<size_t>(n) * 4 + b;
            if (idx < bits.size() && bits[idx]) {
                val |= (1u << b);
            }
        }
        res.push_back(hex_chars[val]);
    }
    while (res.size() > 1 && res.front() == '0') res.erase(res.begin());
    return res;
}

std::string ShiftMatrixMultiplier::to_binary(const BitVec& bits) {
    std::string res;
    res.reserve(bits.size());
    for (int i = static_cast<int>(bits.size()) - 1; i >= 0; --i) {
        res.push_back(static_cast<char>('0' + bits[i]));
    }
    return res;
}

void ShiftMatrixMultiplier::write_raw_bytes(std::ostream& out, const BitVec& bits) {
    size_t num_bytes = (bits.size() + 7) / 8;
    if (num_bytes == 0) {
        unsigned char zero = 0;
        out.write(reinterpret_cast<const char*>(&zero), 1);
        return;
    }
    for (size_t byte_idx = 0; byte_idx < num_bytes; ++byte_idx) {
        unsigned char byte = 0;
        for (int b = 0; b < 8; ++b) {
            size_t bit_idx = byte_idx * 8 + b;
            if (bit_idx < bits.size() && bits[bit_idx]) {
                byte |= static_cast<unsigned char>(1u << b);
            }
        }
        out.write(reinterpret_cast<const char*>(&byte), 1);
    }
}

MultiplyResult ShiftMatrixMultiplier::multiply(const BitVec& A, const BitVec& B) {
    size_t nA = A.size();
    size_t nB = B.size();
    size_t total_len = nA + nB;

    uint8_t a0 = A[0];
    uint8_t b0 = B[0];

    std::vector<uint32_t> s(total_len, 0);

    for (size_t i = 1; i < nA; ++i) {
        if (A[i] == 0) continue;
        for (size_t j = 1; j < nB; ++j) {
            if (B[j] == 1) {
                s[i + j] += 1;
            }
        }
    }

    if (a0 == 1) {
        for (size_t j = 1; j < nB; ++j) s[j] += B[j];
    }
    if (b0 == 1) {
        for (size_t i = 1; i < nA; ++i) s[i] += A[i];
    }
    if (a0 == 1 && b0 == 1) {
        s[0] += 1;
    }

    size_t ticks = 0;
    bool has_carry = true;
    while (has_carry) {
        has_carry = false;
        ticks++;
        for (size_t k = 0; k + 1 < total_len; ++k) {
            if (s[k] >= 2) {
                uint32_t carry = s[k] >> 1;
                s[k] &= 1;
                s[k + 1] += carry;
                if (s[k + 1] >= 2) has_carry = true;
            }
        }
    }

    BitVec res(total_len);
    for (size_t k = 0; k < total_len; ++k) {
        res[k] = static_cast<uint8_t>(s[k] & 1);
    }
    while (res.size() > 1 && res.back() == 0) res.pop_back();

    return {res, ticks};
}

SliceResult ShiftMatrixMultiplier::peek_slice(const BitVec& A, const BitVec& B, size_t M1, size_t M2) {
    if (M1 > M2) std::swap(M1, M2);
    size_t slice_len = M2 - M1 + 1;
    size_t pad_left = 32;

    while (true) {
        size_t start_k = (M1 > pad_left) ? (M1 - pad_left) : 0;
        size_t span = M2 - start_k + 1;

        std::vector<uint32_t> local_s(span + 2, 0);
        uint32_t direct_M2_hits = 0;

        for (size_t k = start_k; k <= M2; ++k) {
            size_t i_min = (k >= B.size()) ? (k - B.size() + 1) : 0;
            size_t i_max = std::min(k, A.size() - 1);

            uint32_t hits = 0;
            for (size_t i = i_min; i <= i_max; ++i) {
                if (A[i] && B[k - i]) hits++;
            }
            local_s[k - start_k] = hits;
            if (k == M2) direct_M2_hits = hits;
        }

        uint32_t carry_into_M2 = 0;
        for (size_t idx = 0; idx < span; ++idx) {
            if (idx == span - 1) {
                carry_into_M2 = local_s[idx] - direct_M2_hits;
            }
            if (local_s[idx] >= 2) {
                uint32_t carry = local_s[idx] >> 1;
                local_s[idx] &= 1;
                local_s[idx + 1] += carry;
            }
        }

        bool is_safe = (start_k == 0);
        if (!is_safe) {
            size_t guard_len = M1 - start_k;
            for (size_t idx = 0; idx < guard_len / 2; ++idx) {
                if (local_s[idx] == 0) {
                    is_safe = true;
                    break;
                }
            }
        }

        if (!is_safe && start_k > 0) {
            pad_left *= 2;
            continue;
        }
        BitVec res_bits(slice_len);
        size_t offset = M1 - start_k;
        for (size_t i = 0; i < slice_len; ++i) {
            res_bits[i] = static_cast<uint8_t>(local_s[offset + i] & 1);
        }
        return {res_bits, local_s[span], direct_M2_hits, carry_into_M2, span};
    }
}