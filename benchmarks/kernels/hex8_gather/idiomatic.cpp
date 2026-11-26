// hex8_gather — idiomatic C++ (spec: ../KERNELS.md, TopOpt kernels).
// y[e] = sum_{a,b} Ke[a][b] * x[node[e][a]]: the gather-multiply shape of
// the matrix-free Hex8 elasticity operator. All arithmetic is exact
// dyadic (halves/quarters below 2^53), so the checksum is machine- and
// optimisation-independent. No fast-math: -O2 -ffp-contract=off.
#include <cstdint>
#include <cstdio>
#include <chrono>
#include <vector>

static const int N = 262144;
static const int R = 8;

__attribute__((noinline)) int64_t hot() {
    std::vector<double> x(8 * N);
    std::vector<double> y(N);
    std::vector<int> nodes(8 * N);
    for (int e = 0; e < N; ++e)
        for (int a = 0; a < 8; ++a)
            nodes[8 * e + a] = (8 * e + a) % (8 * N - 8);
    for (int i = 0; i < 8 * N; ++i)
        x[i] = ((i & 63) * 0.25) - 8.0;         // dyadic, [-8, 7.75]
    double ke[8][8];
    for (int a = 0; a < 8; ++a)
        for (int b = 0; b < 8; ++b)
            ke[a][b] = ((a == b) ? 0.5 : ((a + b) & 3) * 0.25);   // dyadic
    for (int r = 0; r < R; ++r) {
        for (int e = 0; e < N; ++e) {
            double acc = 0.0;
            for (int a = 0; a < 8; ++a) {
                const double* krow = ke[a];
                const int base = 8 * e;
                acc += krow[0] * x[nodes[base + 0]];
                acc += krow[1] * x[nodes[base + 1]];
                acc += krow[2] * x[nodes[base + 2]];
                acc += krow[3] * x[nodes[base + 3]];
                acc += krow[4] * x[nodes[base + 4]];
                acc += krow[5] * x[nodes[base + 5]];
                acc += krow[6] * x[nodes[base + 6]];
                acc += krow[7] * x[nodes[base + 7]];
            }
            y[e] = acc;
        }
    }
    double s = 0.0;
    for (int e = 0; e < N; ++e) s += y[e];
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
