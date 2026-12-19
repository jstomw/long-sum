long-sum — Multiplier-Free Arbitrary-Precision Arithmetic & Local Bit-Slice Oracle



long-sum is a fast, zero-dependency C++17 library (ShiftMatrixMultiplier) and UNIX-style command-line utility for exact arbitrary-precision multiplication and random-access bit-slice extraction.
Instead of relying on hardware multiplication instructions (MUL) or global divide-and-conquer transforms (Karatsuba, Toom-Cook, FFT), long-sum treats integer multiplication as geometric power-of-two alignment combined with parity normalization. This allows you to extract any individual bit \(M\) or arbitrary bit range \([M_1 \dots M_2]\) directly from the middle of massive binary files without reading or computing the rest of the number.

Core Architecture & Math

1. Zero Hardware Multiplications (ShiftMatrixMultiplier):
The arithmetic core operates strictly on bit positions, shifts, and parallel carry-save resolution ticks.
2. Parity Normalization (\(2^{0}\) Isolation):
Every operand \(X\) is split into an isolated odd-parity indicator \(x_0 \in \{0, 1\}\) and a strictly even power-of-two vector \(X_{\text{even}}\) (\(i \ge 1\)):\(A\times B=(A_{\text{even}}\times B_{\text{even}})+x_{0}B_{\text{even}}+y_{0}A_{\text{even}}+x_{0}y_{0}\)The \(2^{0}\) unit enters at index \(0\) without injecting zero-axis collisions into the main Toeplitz shift grid.
3. Random-Access Bit-Slice Oracle (peek_slice):
Because carry waves decay rapidly across bit distributions (\(\sum_{r=0}^{k-1} 2^r = 2^k - 1 < 2^k\)), any target bit slice \([M_1 \dots M_2]\) is evaluated with 100% mathematical certainty by scanning only a narrow guard window below \(M_{1}\) until a zero-carry barrier absorbs incoming carries. When reading binary files (--bin), only the required prefix bytes are read from disk.

Geometric Matrix Intuition

Показать код
Скачать диаграмму в формате SVG

Project Structure

• shift_matrix.hpp / shift_matrix.cpp — Standalone C++17 library class ShiftMatrixMultiplier.
• main.cpp — CLI frontend supporting raw binary byte streams, text encodings, file I/O, and bit-slice queries.
• CMakeLists.txt — Cross-platform CMake build configuration.

Build


Using CMake

bash
mkdir build && cd build
cmake ..
cmake --build .
Используйте код с осторожностью.

Direct Compilation (g++ / clang++)

bash
g++ -O3 -march=native -std=c++17 main.cpp shift_matrix.cpp -o long-sum
Используйте код с осторожностью.

CLI Options Reference

Run ./long-sum --help for the built-in manual page.

Input Modes

• --bin (default) — Read files byte-by-byte as little-endian unsigned char streams (bottom-up: byte 0 = bits 0..7). Direct CLI literals default to HEX.
• --text — Parse files and CLI strings as text encoded in --HEX (default), --DEC, or --BITS.

Output Options

• -O <FILE>, --output <FILE> — Silently write the result to <FILE> (defaults to raw little-endian unsigned char bytes unless -of is specified).
• -of=<FMT>, --output-format=<FMT> — Output encoding: BIN (raw bytes), HEX, DEC, or BITS.
• -v, --verbose — Print operand bit-lengths, carry ticks, and execution time in microseconds.
• -r, --raw — Suppress all headers and diagnostics; output only the clean value to stdout.

Extensive Usage Examples


1. Basic HEX & Decimal Calculations

By default, command-line string literals are parsed as HEX (with or without 0x prefix):
bash
# Multiply two HEX numbers (0x2 * 0xff = 510) and save decimal result to file
./long-sum 0x2 0xff -of=DEC -O result.txt
cat result.txt
# Output: 510

# Multiply two decimal integers and print clean decimal output (-r)
./long-sum --text --DEC -of=DEC -r 12345678901234567890 98765432109876543210
# Output: 1219326311370217952237463801111263526900

# Multiply two binary strings and inspect binary output
./long-sum --text --BITS -of=BITS -r 101101 11011
# Output: 10010111111
Используйте код с осторожностью.

2. Binary File Multiplication (unsigned char Byte Streams)

In default --bin mode, long-sum reads files byte-by-byte as raw unsigned char streams from LSB to MSB:
bash
# Generate two 256-byte (2048-bit) binary files
head -c 256 /dev/urandom > fileA.bin
head -c 256 /dev/urandom > fileB.bin

# Silently multiply fileA.bin and fileB.bin and write 512 raw bytes to product.bin
./long-sum fileA.bin fileB.bin -O product.bin

# Same operation with verbose execution metrics (-v)
./long-sum fileA.bin fileB.bin -O product.bin -v
# [Info] Operand A: 2048 bits (even) | Operand B: 2047 bits (odd)
# [Saved] Output written to 'product.bin' (512 bytes, 4095 bits)
# --- Full Normalized Matrix Product ---
#   Length     : 4095 bits (512 bytes)
#   Carry ticks: 4 | Time: 1894 us

# Inspect the raw little-endian bytes written to product.bin
hexdump -C product.bin | head -n 5
Используйте код с осторожностью.

3. Single-Bit & Bit-Slice Oracle (M and M1 M2)

Extract specific bits or ranges from massive products without evaluating the entire number:
bash
# Query single bit M=12 (weight 2^12) and check upward carry propagation
./long-sum --text --DEC 123456 654321 12
# --- Local Bit Query: M = 12 (weight 2^12) ---
#   Bit value  : 1
#   Carry out  : NO (propagated to bit 13: +0)
#   Cell stats : direct hits (i+j=12) = 1, incoming carry = 0
#   Window span: 13 bits | Time: 5 us

# Extract bit slice [20 .. 36] from the upper half of the product
./long-sum --text --DEC -of=DEC 123456 654321 20 36
# --- Local Bit-Slice Query: [20 .. 36] ---
#   Slice value: 77037 (unshifted local value, base 2^20)
#   Carry out  : NO (propagated to bit 37: +0)
#   Window span: 37 bits | Time: 11 us

# Extract a 128-bit slice [1024 .. 1151] directly from two huge binary files
# (Reads only the first 144 bytes of each file from disk!)
./long-sum fileA.bin fileB.bin 1024 1151 -of=HEX -O slice_128bit.txt
Используйте код с осторожностью.

4. Stress-Testing & Shell Scripting

Use built-in deterministic generators (rand:<BITS> and sparse:<BITS>) or pipe raw output into standard UNIX tools:
bash
# Extract a 64-bit word [45000 .. 45063] from the middle of a 100,000-bit product
./long-sum rand:50000 rand:50000 45000 45063 -of=HEX

# Benchmark sparse power-of-two multiplication (100,000 bits)
./long-sum sparse:50000 sparse:50000 -O sparse_out.bin -v

# Verify result against GNU bc in a shell one-liner
[ "$(./long-sum --text --DEC -of=DEC -r 123456 654321)" = "$(echo '123456 * 654321' | bc)" ] && echo "EXACT MATCH"
Используйте код с осторожностью.

Using ShiftMatrixMultiplier in C++

Include shift_matrix.hpp in your own project to use the engine directly:
cpp
#include "shift_matrix.hpp"
#include <iostream>

int main() {
    BitVec A = ShiftMatrixMultiplier::from_string("123456", InputTextFormat::DEC);
    BitVec B = ShiftMatrixMultiplier::from_string("654321", InputTextFormat::DEC);

    // Full product
    MultiplyResult prod = ShiftMatrixMultiplier::multiply(A, B);
    std::cout << "Product: " << ShiftMatrixMultiplier::to_decimal(prod.bits) << "\n";

    // Localized slice [20 .. 36]
    SliceResult slice = ShiftMatrixMultiplier::peek_slice(A, B, 20, 36);
    std::cout << "Slice [20..36]: " << ShiftMatrixMultiplier::to_decimal(slice.bits) << "\n";
}
Используйте код с осторожностью.

License

MIT License
