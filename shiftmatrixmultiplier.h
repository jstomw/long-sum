#ifndef SHIFTMATRIXMULTIPLIER_H
#define SHIFTMATRIXMULTIPLIER_H

#include <vector>
#include <string>
#include <istream>
#include <ostream>
#include <cstdint>
#include <cstddef>

using BitVec = std::vector<uint8_t>;

enum class InputTextFormat {
    HEX,
    DEC,
    BITS
};

enum class OutputFormat {
    RAW_BYTES, // Сырые байты unsigned char (little-endian)
    HEX,
    DEC,
    BITS
};

struct MultiplyResult {
    BitVec bits;
    size_t carry_ticks;
};

struct SliceResult {
    BitVec bits;          // Extracted bit slice from M1 to M2 (index 0 = bit M1)
    uint32_t carry_out;   // Carry propagated out of M2 into (M2 + 1)
    uint32_t raw_hits_m2; // Direct diagonal hits (i + j == M2)
    uint32_t carry_in_m2; // Incoming carry propagated from (M2 - 1) into M2
    size_t window_used;   // Total guard + slice window width evaluated
};

class ShiftMatrixMultiplier {
public:
    // Побайтовое чтение unsigned char снизу вверх (little-endian: byte 0 = bits 0..7)
    static BitVec from_raw_bytes(std::istream& in, size_t max_bits_needed = 0);

    // Чтение текстового потока/строки в формате HEX, DEC или BITS
    static BitVec from_text_stream(std::istream& in, InputTextFormat fmt, size_t max_bits_needed = 0);
    static BitVec from_string(const std::string& raw, InputTextFormat fmt, size_t max_bits_needed = 0);

    // Конвертация и запись результата
    static std::string to_decimal(const BitVec& bits);
    static std::string to_hex(const BitVec& bits);
    static std::string to_binary(const BitVec& bits);
    static void write_raw_bytes(std::ostream& out, const BitVec& bits);

    // 1. Полное матричное умножение через нормализацию чётности (2^0 + A_even * B_even)
    static MultiplyResult multiply(const BitVec& A, const BitVec& B);

    // 2. Локальный оракул диапазона [M1 .. M2] с адаптивным защитным окном
    static SliceResult peek_slice(const BitVec& A, const BitVec& B, size_t M1, size_t M2);
};

#endif // SHIFTMATRIXMULTIPLIER_H
