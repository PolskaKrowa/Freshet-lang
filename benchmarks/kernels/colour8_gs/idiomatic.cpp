// colour8_gs — idiomatic C++ (TopOpt kernels). One 8-colour
// Gauss-Seidel sweep per repetition: cells are partitioned into 8
// colour classes (2x2 blocks refined by the block-row parity), every
// class updated in a fixed colour order, each cell reading only cells
// of OTHER colours — a legal GS ordering whose arithmetic is exact
// dyadic (halves/quarters; divide by 4), so the checksum is machine- and
// order-independent within the fixed colour sequence.
#include <cstdint>
#include <cstdio>
#include <chrono>
#include <vector>

static const int NY = 512, NX = 512, R = 8;

__attribute__((noinline)) int64_t hot() {
    std::vector<double> u(NY * NX), b(NY * NX);
    for (int j = 0; j < NY; ++j)
        for (int i = 0; i < NX; ++i) {
            u[j * NX + i] = ((i & 7) * 0.25);            // dyadic
            b[j * NX + i] = (((i + j) & 15) * 0.125);    // dyadic
        }
    for (int r = 0; r < R; ++r) {
        for (int c = 0; c < 8; ++c) {
            for (int j = 0; j < NY; ++j) {
                for (int i = 0; i < NX; ++i) {
                    int colour = ((j & 1) << 2) | ((i & 1) << 1) |
                                 (((j >> 1) + (i >> 1)) & 1);
                    if (colour != c) continue;
                    double up = j > 0 ? u[(j - 1) * NX + i] : 0.0;
                    double dn = j + 1 < NY ? u[(j + 1) * NX + i] : 0.0;
                    double lf = i > 0 ? u[j * NX + i - 1] : 0.0;
                    double rt = i + 1 < NX ? u[j * NX + i + 1] : 0.0;
                    u[j * NX + i] = 0.25 * (b[j * NX + i] + up + dn + lf + rt);
                }
            }
        }
    }
    double s = 0.0;
    for (int k = 0; k < NY * NX; ++k) s += u[k];
    return static_cast<int64_t>(s * 65536.0);
}

int main() {
    auto t0 = std::chrono::steady_clock::now();
    int64_t cs = hot();
    auto t1 = std::chrono::steady_clock::now();
    printf("TIME %llu\n", (unsigned long long)
           std::chrono::duration_cast<std::chrono::nanoseconds>(t1 - t0).count());
    printf("CS %lld\n", (long long)cs);
    return 0;
}
