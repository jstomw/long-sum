#include "shiftmatrixmultiplier.h"
#include <iostream>
#include <fstream>
#include <filesystem>
#include <sstream>
#include <chrono>
#include <algorithm>
#include <cctype>

namespace fs = std::filesystem;

namespace {
std::string trim(const std::string& str) {
    size_t first = str.find_first_not_of(" \t\r\n");
    if (first == std::string::npos) return "";
    size_t last = str.find_last_not_of(" \t\r\n");
    return str.substr(first, (last - first + 1));
}

std::string to_upper(std::string s) {
    for (char& c : s) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    return s;
}

OutputFormat parse_output_format(const std::string& val) {
    std::string u = to_upper(val);
    if (u == "BIN" || u == "RAW") return OutputFormat::RAW_BYTES;
    if (u == "HEX") return OutputFormat::HEX;
    if (u == "DEC") return OutputFormat::DEC;
    if (u == "BITS") return OutputFormat::BITS;
    std::cerr << "[Error] Unknown output format: " << val << " (expected BIN, HEX, DEC, or BITS)\n";
    std::exit(1);
}

BitVec load_operand(const std::string& raw, bool is_text_mode, InputTextFormat text_fmt, size_t max_bits_needed) {
    std::string s = trim(raw);
    std::error_code ec;
    bool is_file = (s.size() < 4096 && fs::is_regular_file(s, ec));

    if (is_file) {
        if (!is_text_mode) {
            std::ifstream file(s, std::ios::binary);
            if (!file) {
                std::cerr << "[Error] Cannot open binary file: " << s << "\n";
                std::exit(1);
            }
            return ShiftMatrixMultiplier::from_raw_bytes(file, max_bits_needed);
        } else {
            std::ifstream file(s);
            if (!file) {
                std::cerr << "[Error] Cannot open text file: " << s << "\n";
                std::exit(1);
            }
            return ShiftMatrixMultiplier::from_text_stream(file, text_fmt, max_bits_needed);
        }
    }

    InputTextFormat effective_fmt = is_text_mode ? text_fmt : InputTextFormat::HEX;
    return ShiftMatrixMultiplier::from_string(s, effective_fmt, max_bits_needed);
}

std::string format_bits_string(const BitVec& bits, OutputFormat fmt) {
    switch (fmt) {
    case OutputFormat::HEX:  return ShiftMatrixMultiplier::to_hex(bits);
    case OutputFormat::DEC:  return ShiftMatrixMultiplier::to_decimal(bits);
    case OutputFormat::BITS: return ShiftMatrixMultiplier::to_binary(bits);
    case OutputFormat::RAW_BYTES: return ShiftMatrixMultiplier::to_hex(bits);
    }
    return "";
}

void print_man_help(const char* prog_name) {
    std::cout
        << "NAME\n"
        << "    " << prog_name << " - multiplier-free arbitrary-precision arithmetic & local bit-slice oracle\n\n"
        << "SYNOPSIS\n"
        << "    " << prog_name << " [OPTIONS] <A> <B> [M | M1 M2]\n\n"
        << "DESCRIPTION\n"
        << "    Performs exact multiplication of arbitrary-length integers or files without hardware\n"
        << "    multiplication instructions using parity normalization (2^0 + even vectors) and\n"
        << "    diagonal Toeplitz shift convolution.\n\n"
        << "    By default (--bin), files are read byte-by-byte as little-endian unsigned char\n"
        << "    streams (bottom-up: byte 0 = bits 0..7), and command-line literals default to HEX.\n"
        << "    When querying a local range [M1 .. M2], only the required prefix bytes are read.\n\n"
        << "INPUT MODE OPTIONS\n"
        << "    --bin\n"
        << "        Read input files as raw little-endian unsigned char byte streams (default).\n"
        << "        Direct CLI strings default to HEX.\n\n"
        << "    --text\n"
        << "        Read input files and CLI strings as text encoded in HEX, DEC, or BITS.\n\n"
        << "    --HEX, --hex\n"
        << "        Set text input format to hexadecimal (default for --text and --bin literals).\n\n"
        << "    --DEC, --dec\n"
        << "        Set text input format to base-10 decimal.\n\n"
        << "    --BITS, --bits\n"
        << "        Set text input format to binary character string ('0' and '1').\n\n"
        << "OUTPUT OPTIONS\n"
        << "    -O <FILE>, --output <FILE>\n"
        << "        Write the product or extracted bit-slice silently to <FILE>. Defaults to raw\n"
        << "        binary unsigned char bytes (BIN) unless overridden by -of.\n\n"
        << "    -of=<FMT>, --output-format=<FMT>\n"
        << "        Set output encoding: BIN (raw unsigned char bytes), HEX, DEC, or BITS.\n"
        << "        Defaults to HEX for console output and BIN when -O is specified.\n\n"
        << "    -v, --verbose\n"
        << "        Print detailed diagnostic metrics (operand sizes, carry ticks, timing) even\n"
        << "        when writing output to a file with -O.\n\n"
        << "    -r, --raw\n"
        << "        Suppress all headers and diagnostics; output only the clean value to stdout.\n\n"
        << "    -h, --help\n"
        << "        Display this manual page and exit.\n\n"
        << "EXAMPLES\n"
        << "    " << prog_name << " fileA.bin fileB.bin -O product.bin\n"
        << "        Silently multiply two binary files and save raw bytes to product.bin.\n\n"
        << "    " << prog_name << " fileA.bin fileB.bin -O product.bin -v\n"
        << "        Multiply two binary files, save to product.bin, and display execution stats.\n\n"
        << "    " << prog_name << " --text --DEC -of=DEC -r 123456 654321\n"
        << "        Multiply two decimal integers and print clean decimal output.\n";
}
} // namespace

int main(int argc, char* argv[]) {
    bool raw_mode = false;
    bool verbose_mode = false;
    bool verbose_explicit = false;
    bool is_text_mode = false;
    InputTextFormat text_fmt = InputTextFormat::HEX;
    bool output_fmt_explicit = false;
    OutputFormat out_fmt = OutputFormat::HEX;
    std::string out_file_path;

    std::vector<std::string> pos_args;

    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        std::string uarg = to_upper(arg);

        if (arg == "-h" || arg == "--help") {
            print_man_help(argv[0]);
            return 0;
        } else if (arg == "-r" || arg == "--raw") {
            raw_mode = true;
        } else if (arg == "-v" || arg == "--verbose") {
            verbose_mode = true;
            verbose_explicit = true;
        } else if (uarg == "--BIN") {
            is_text_mode = false;
        } else if (uarg == "--TEXT") {
            is_text_mode = true;
        } else if (uarg == "--HEX") {
            text_fmt = InputTextFormat::HEX;
        } else if (uarg == "--DEC") {
            text_fmt = InputTextFormat::DEC;
        } else if (uarg == "--BITS" || uarg == "--BIN-STR") {
            text_fmt = InputTextFormat::BITS;
        } else if (arg == "-O" || arg == "--output") {
            if (i + 1 >= argc) {
                std::cerr << "[Error] Option " << arg << " requires a file path.\n";
                return 1;
            }
            out_file_path = argv[++i];
        } else if (arg.rfind("-O", 0) == 0 && arg.size() > 2 && arg[2] != 'f') {
            out_file_path = arg.substr(2);
        } else if (arg.rfind("-of=", 0) == 0) {
            out_fmt = parse_output_format(arg.substr(4));
            output_fmt_explicit = true;
        } else if (arg.rfind("--output-format=", 0) == 0) {
            out_fmt = parse_output_format(arg.substr(16));
            output_fmt_explicit = true;
        } else {
            pos_args.push_back(arg);
        }
    }

    // Если указан -O и формат не задан явно — пишем сырые байты (BIN)
    if (!out_file_path.empty() && !output_fmt_explicit) {
        out_fmt = OutputFormat::RAW_BYTES;
    }

    // По умолчанию: тихий режим при записи в файл (-O), подробный при выводе в консоль (если не -r)
    if (!verbose_explicit) {
        verbose_mode = out_file_path.empty() && !raw_mode;
    }
    if (raw_mode) {
        verbose_mode = false;
    }

    std::string inA, inB, range_str;

    if (pos_args.size() >= 2) {
        inA = pos_args[0];
        inB = pos_args[1];
        if (pos_args.size() == 3) {
            range_str = pos_args[2];
        } else if (pos_args.size() >= 4) {
            range_str = pos_args[2] + " " + pos_args[3];
        } else {
            range_str = "-1";
        }
    } else if (pos_args.empty()) {
        if (!raw_mode) {
            std::cout << "=== Shift-Matrix Multiplier & Local Bit-Slice Oracle ===\n";
            std::cout << "Enter operand A: ";
        }
        if (!std::getline(std::cin, inA) || trim(inA).empty()) return 0;

        if (!raw_mode) std::cout << "Enter operand B: ";
        if (!std::getline(std::cin, inB) || trim(inB).empty()) return 0;

        if (!raw_mode) std::cout << "Target bit M or range M1 M2 (0 = LSB, Enter/-1 = full product): ";
        if (!std::getline(std::cin, range_str)) return 0;
    } else {
        std::cerr << "Error: Invalid arguments. Run '" << argv[0] << " --help' for usage.\n";
        return 1;
    }

    std::istringstream iss(trim(range_str));
    std::vector<std::string> tokens;
    std::string tok;
    while (iss >> tok) tokens.push_back(tok);

    size_t max_bits_needed = 0;
    if (!tokens.empty() && tokens[0] != "-1") {
        try {
            size_t m1 = std::stoull(tokens[0]);
            size_t m2 = (tokens.size() >= 2) ? std::stoull(tokens[1]) : m1;
            max_bits_needed = std::max(m1, m2) + 1;
        } catch (...) {
            std::cerr << "[Error] Invalid bit index or range.\n";
            return 1;
        }
    }

    auto t1 = std::chrono::high_resolution_clock::now();

    BitVec A = load_operand(inA, is_text_mode, text_fmt, max_bits_needed);
    BitVec B = load_operand(inB, is_text_mode, text_fmt, max_bits_needed);

    BitVec result_bits;
    size_t carry_ticks = 0;
    SliceResult slice_info{};
    bool is_slice_query = !(tokens.empty() || tokens[0] == "-1");
    size_t M1 = 0, M2 = 0;

    if (!is_slice_query) {
        MultiplyResult prod = ShiftMatrixMultiplier::multiply(A, B);
        result_bits = std::move(prod.bits);
        carry_ticks = prod.carry_ticks;
    } else {
        M1 = std::stoull(tokens[0]);
        M2 = (tokens.size() >= 2) ? std::stoull(tokens[1]) : M1;
        if (M1 > M2) std::swap(M1, M2);
        slice_info = ShiftMatrixMultiplier::peek_slice(A, B, M1, M2);
        result_bits = slice_info.bits;
    }
    auto t2 = std::chrono::high_resolution_clock::now();
    auto us = std::chrono::duration_cast<std::chrono::microseconds>(t2 - t1).count();
    // 1. Запись результата в файл (-O), если указан
    if (!out_file_path.empty()) {
        if (out_fmt == OutputFormat::RAW_BYTES) {
            std::ofstream out_f(out_file_path, std::ios::binary);
            if (!out_f) {
                std::cerr << "[Error] Cannot open output file: " << out_file_path << "\n";
                return 1;
            }
            ShiftMatrixMultiplier::write_raw_bytes(out_f, result_bits);
        } else {
            std::ofstream out_f(out_file_path);
            if (!out_f) {
                std::cerr << "[Error] Cannot open output file: " << out_file_path << "\n";
                return 1;
            }
            out_f << format_bits_string(result_bits, out_fmt) << "\n";
        }
    }
    // 2. Вывод в консоль (если файл не указан, либо если включён --verbose)
    if (out_file_path.empty()) {
        if (raw_mode) {
            if (out_fmt == OutputFormat::RAW_BYTES) {
                ShiftMatrixMultiplier::write_raw_bytes(std::cout, result_bits);
            } else if (is_slice_query && M1 == M2) {
                std::cout << (int)result_bits[0] << "\n";
            } else {
                std::cout << format_bits_string(result_bits, out_fmt) << "\n";
            }
        } else if (!verbose_mode) {
            std::cout << format_bits_string(result_bits, out_fmt) << "\n";
        }
    }
    // 3. Подробная сводка ПОСЛЕ операции (если включён --verbose или обычный консольный вывод)
    if (verbose_mode) {
        std::cout << "[Info] Operand A: " << A.size() << " bits (" << (A[0] ? "odd" : "even") << ")"
                  << " | Operand B: " << B.size() << " bits (" << (B[0] ? "odd" : "even") << ")\n";
        if (!out_file_path.empty()) {
            std::cout << "[Saved] Output written to '" << out_file_path << "' ("
                      << (result_bits.size() + 7) / 8 << " bytes, " << result_bits.size() << " bits)\n";
        }
        if (!is_slice_query) {
            std::cout << "\n--- Full Normalized Matrix Product ---\n";
            if (out_file_path.empty()) {
                if (result_bits.size() <= 4096) {
                    std::cout << "  Result (" << (out_fmt == OutputFormat::DEC ? "DEC" : (out_fmt == OutputFormat::BITS ? "BITS" : "HEX")) << "): "
                              << format_bits_string(result_bits, out_fmt) << "\n";
                } else {
                    std::cout << "  Result     : [" << result_bits.size() << " bits, use -O  or -r to output]\n";
                }
            }
            std::cout << "  Length     : " << result_bits.size() << " bits (" << (result_bits.size() + 7) / 8 << " bytes)\n";
            std::cout << "  Carry ticks: " << carry_ticks << " | Time: " << us << " us\n";
        } else if (M1 == M2) {
            std::cout << "\n--- Local Bit Query: M = " << M1 << " (weight 2^" << M1 << ") ---\n";
            std::cout << "  Bit value  : " << (int)result_bits[0] << "\n";
            std::cout << "  Carry out  : " << (slice_info.carry_out > 0 ? "YES" : "NO")
                      << " (propagated to bit " << (M1 + 1) << ": +" << slice_info.carry_out << ")\n";
            std::cout << "  Cell stats : direct hits (i+j=" << M1 << ") = " << slice_info.raw_hits_m2
                      << ", incoming carry = " << slice_info.carry_in_m2 << "\n";
            std::cout << "  Window span: " << slice_info.window_used << " bits | Time: " << us << " us\n";
        } else {
            std::cout << "\n--- Local Bit-Slice Query: [" << M1 << " .. " << M2 << "] ---\n";
            if (out_file_path.empty() && result_bits.size() <= 4096) {
                std::cout << "  Slice value: " << format_bits_string(result_bits, out_fmt)
                << " (" << result_bits.size() << " bits)\n";
            }
            std::cout << "  Carry out  : " << (slice_info.carry_out > 0 ? "YES" : "NO")
                      << " (propagated to bit " << (M2 + 1) << ": +" << slice_info.carry_out << ")\n";
            std::cout << "  Window span: " << slice_info.window_used << " bits | Time: " << us << " us\n";
        }
    }
    return 0;
}