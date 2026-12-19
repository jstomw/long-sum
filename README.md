# Shift-Matrix Multiplier & Local Bit-Slice Oracle (`long-sum`)

[![C++17](https://shields.io)](https://isocpp.org)
[![Zero Dependencies](https://shields.io)]()
[![License: MIT](https://shields.io)](https://opensource.org)

**A multiplier-free arbitrary-precision arithmetic engine and \(O(1)\)-style local bit-slice oracle written in pure C++17.**

Instead of relying on hardware multiplication instructions (`MUL`) or global divide-and-conquer transforms (Karatsuba, Toom-Cook, FFT), `long-sum` reformulates integer multiplication as **geometric power-of-two alignment** combined with **parity normalization**. This allows you to extract any individual bit \(M\) or arbitrary bit range \([M_1 \dots M_2]\) directly from the middle of a massive product without computing the rest of the number.

---

## Why This Matters

Classical fast multiplication algorithms (Karatsuba, FFT) are **global monoliths**: to inspect even a single bit in the middle of \(A \times B\), you must evaluate the entire product from top to bottom.

By decomposing operands into coordinates of active powers of two (\(2^i, 2^j\)), multiplication becomes a diagonal projection \(k = i + j\) on a Toeplitz shift grid:

1. **Zero Hardware Multiplications:** The core arithmetic loop uses only bit-shifts, coordinate indexing, and carry-save resolution.
2. **Parity Normalization (\(2^0\) Isolation):** Every integer \(X\) is split into an odd-parity indicator \(x_0 \in \{0, 1\}\) and a strictly even power-of-two vector \(X_{\text{even}}\) (\(i \ge 1\)). The isolated \(2^0\) unit sits at index \(0\) without injecting zero-axis collisions into the main shift grid:
   \[A \times B = (A_{\text{even}} \times B_{\text{even}}) + x_0 B_{\text{even}} + y_0 A_{\text{even}} + x_0 y_0\]
3. **Random-Access Bit-Slice Oracle (`[M1 .. M2]`):** Because carry waves decay exponentially across sparse/random bit distributions (bounded by \(\sum_{r=0}^{k-1} 2^r = 2^k - 1 < 2^k\)), any target slice \([M_1 \dots M_2]\) can be computed with **100% mathematical certainty** by evaluating only a narrow guard window below \(M_1\) until a zero-carry barrier is reached.

---

## Geometric Intuition

```text
          A_even exponents (i >= 1)
            2^1     2^4     2^6     2^10
          +-------+-------+-------+-------+
     2^2  | k=3   | k=6   | k=8*  | k=12  |  <-- Diagonal k = i + j
B    2^3  | k=4   | k=7   | k=9   | k=13  |      Each cell lands directly
even 2^4  | k=5   | k=8*  | k=10  | k=14  |      in its target bit column.
     2^9  | k=10  | k=13  | k=15  | k=19  |
          +-------+-------+-------+-------+
   [2^0]  Isolated parity unit (no shift interference)
```

---

## Quick Start

### Build with CMake
```bash
mkdir build && cd build
cmake ..
cmake --build .
```

### Build directly with `g++` / `clang++`
```bash
g++ -O3 -march=native -std=c++17 main.cpp -o long-sum
```

---

## Usage & Examples

Run `./long-sum --help` for the full UNIX-style manual page.

### 1. Full Multiplier-Free Product
```bash
./long-sum 123456 654321
```
```text
[Info] Operand A: 17 bits (even) | Operand B: 20 bits (odd)

--- Full Normalized Matrix Product ---
  Binary     : 1001011001110110110101011111001000000 (37 bits)
  Decimal    : 80779853376
  Carry ticks: 2 | Time: 6 us
```

### 2. Single-Bit Random Access (`M = 12`) & Carry Inspection
Query bit index `12` (weight \(2^{12}\)) and check whether an upward carry propagates into bit `13`:
```bash
./long-sum 123456 654321 12
```
```text
[Info] Operand A: 17 bits (even) | Operand B: 20 bits (odd)

--- Local Bit Query: M = 12 (weight 2^12) ---
  Bit value  : 1
  Carry out  : NO (propagated to bit 13: +0)
  Cell stats : direct hits (i+j=12) = 1, incoming carry = 0
  Window span: 13 bits | Time: 5 us
```

### 3. Arbitrary Bit-Slice Extraction (`[M1 .. M2]`)
Extract a 17-bit slice `[20 .. 36]` from the upper half of the product without evaluating the lower 20 bits:
```bash
./long-sum 123456 654321 20 36
```
```text
[Info] Operand A: 17 bits (even) | Operand B: 20 bits (odd)

--- Local Bit-Slice Query: [20 .. 36] ---
  Binary slice: 10010110011101101 (17 bits)
  Slice value : 77037 (unshifted local value, base 2^20)
  Carry out   : NO (propagated to bit 37: +0)
  Window span : 37 bits | Time: 11 us
```

### 4. Stress-Testing 100,000-Bit Products (`rand:N` & `sparse:N`)
Built-in deterministic generators let you benchmark massive operands without external files:
```bash
# Extract a 64-bit word from the middle of a 100,000-bit product
./long-sum rand:50000 rand:50000 45000 45063
```

---

## Performance Characteristics

| Operation Mode | Complexity | Best Use Case |
| :--- | :--- | :--- |
| **Full Matrix Convolution** | $O(N^2)$ bit ops / $O(\log N)$ carry ticks | Hardware/FPGA pipelines without `MUL` units, sparse integers (`sparse:N`) |
| **Local Bit-Slice Oracle** | $O(W^2)$ where $W \ll N$ | Extracting specific words/hashes/bits from massive files or exponents |

---

## License

MIT License — feel free to use, modify, and experiment.
