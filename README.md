# long-sum

Multiplier-free arbitrary-precision arithmetic library (`ShiftMatrixMultiplier`) and UNIX-style CLI utility written in C++17.

Instead of relying on hardware multiplication instructions (`MUL`) or global divide-and-conquer transforms (Karatsuba, FFT), `long-sum` computes integer products via geometric power-of-two alignment and parity normalization. This allows extracting any individual bit `M` or arbitrary bit range `[M1 .. M2]` directly from massive binary files without reading or computing the rest of the product.

## How It Works

1. **Zero Hardware Multiplications (`ShiftMatrixMultiplier`):**
   The arithmetic core operates strictly on active bit positions, shifts, and parallel carry-save resolution ticks.
2. **Parity Normalization (`2^0` Isolation):**
   Every operand `X` is decomposed into an isolated odd-parity bit `x0` (`0` or `1`) and a strictly even power-of-two vector `X_even` (bit indices `i >= 1`):

       A * B = (A_even * B_even) + (x0 * B_even) + (y0 * A_even) + (x0 * y0)

   The isolated `2^0` bit sits at index `0` without injecting zero-axis collisions into the main Toeplitz shift grid.
3. **Random-Access Bit-Slice Oracle (`peek_slice`):**
   Carry waves decay rapidly across bit distributions (the maximum sum of all bits below position `k` is `2^k - 1 < 2^k`). Any target bit slice `[M1 .. M2]` is evaluated with 100% certainty by scanning a narrow guard window below `M1` until a zero-carry barrier absorbs incoming carries. When reading binary files (`--bin`), only the required prefix bytes are read from disk.

### Geometric Matrix Layout

          A_even exponents (i >= 1)
            2^1     2^4     2^6     2^10
          +-------+-------+-------+-------+
     2^2  | k=3   | k=6   | k=8*  | k=12  |  <-- Diagonal k = i + j
B    2^3  | k=4   | k=7   | k=9   | k=13  |      Each cell lands directly
even 2^4  | k=5   | k=8*  | k=10  | k=14  |      in its target bit column.
     2^9  | k=10  | k=13  | k=15  | k=19  |
          +-------+-------+-------+-------+
   [2^0]  Isolated parity unit (no shift interference)

## Project Structure

* `shift_matrix.hpp` / `shift_matrix.cpp` — Standalone C++17 library class `ShiftMatrixMultiplier`.
* `main.cpp` — CLI frontend supporting raw binary byte streams, text encodings, file I/O, and bit-slice queries.
* `CMakeLists.txt` — Cross-platform CMake build configuration.

## Build

Using CMake:

    mkdir build && cd build
    cmake ..
    cmake --build .

Direct compilation with `g++` or `clang++`:

    g++ -O3 -march=native -std=c++17 main.cpp shift_matrix.cpp -o long-sum

## CLI Options Reference

Run `./long-sum --help` for the built-in manual page.

### Input Modes

* `--bin` (default) — Read files byte-by-byte as little-endian `unsigned char` streams (bottom-up: byte `0` = bits `0..7`). Direct CLI literals default to `HEX`.
* `--text` — Parse files and CLI strings as text encoded in `--HEX` (default), `--DEC`, or `--BITS`.

### Output Options

* `-O <FILE>`, `--output <FILE>` — Silently write the result to `<FILE>` (defaults to raw little-endian `unsigned char` bytes unless `-of` is specified).
* `-of=<FMT>`, `--output-format=<FMT>` — Output encoding: `BIN` (raw bytes), `HEX`, `DEC`, or `BITS`.
* `-v`, `--verbose` — Print operand bit-lengths, carry ticks, and execution time in microseconds.
* `-r`, `--raw` — Suppress all headers and diagnostics; output only the clean value to `stdout`.

## Usage Examples

### 1. Basic HEX and Decimal Calculations

By default, command-line string literals are parsed as `HEX` (with or without `0x` prefix):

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

### 2. Binary File Multiplication (unsigned char Byte Streams)

In default `--bin` mode, `long-sum` reads files byte-by-byte as raw `unsigned char` streams from LSB to MSB:

    # Generate two 256-byte (2048-bit) binary files
    head -c 256 /dev/urandom > fileA.bin
    head -c 256 /dev/urandom > fileB.bin

    # Silently multiply fileA.bin and fileB.bin and write 512 raw bytes to product.bin
    ./long-sum fileA.bin fileB.bin -O product.bin

    # Same operation with verbose execution metrics (-v)
    ./long-sum fileA.bin fileB.bin -O product.bin -v

    # Inspect the raw little-endian bytes written to product.bin
    hexdump -C product.bin | head -n 5

### 3. Single-Bit and Bit-Slice Oracle (M and M1 M2)

Extract specific bits or ranges from massive products without evaluating the entire number:

    # Query single bit M=12 (weight 2^12) and check upward carry propagation
    ./long-sum --text --DEC 123456 654321 12

    # Extract bit slice [20 .. 36] from the upper half of the product
    ./long-sum --text --DEC -of=DEC 123456 654321 20 36

    # Extract a 128-bit slice [1024 .. 1151] directly from two huge binary files
    # (Reads only the first 144 bytes of each file from disk)
    ./long-sum fileA.bin fileB.bin 1024 1151 -of=HEX -O slice_128bit.txt

### 4. Stress-Testing and Shell Scripting

Use built-in deterministic generators (`rand:<BITS>` and `sparse:<BITS>`) or pipe raw output into standard UNIX tools:

    # Extract a 64-bit word [45000 .. 45063] from the middle of a 100,000-bit product
    ./long-sum rand:50000 rand:50000 45000 45063 -of=HEX

    # Benchmark sparse power-of-two multiplication (100,000 bits)
    ./long-sum sparse:50000 sparse:50000 -O sparse_out.bin -v

    # Verify result against GNU bc in a shell one-liner
    [ "$(./long-sum --text --DEC -of=DEC -r 123456 654321)" = "$(echo '123456 * 654321' | bc)" ] && echo "EXACT MATCH"

## Using ShiftMatrixMultiplier in C++

Include `shift_matrix.hpp` in your own project to use the engine directly:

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

## License

MIT License
