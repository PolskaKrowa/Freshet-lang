// hex8_gather — hand-tuned C++ (spec: ../KERNELS.md, TopOpt
// kernels).  Same arithmetic in the same order (checksum bit-identity
// with idiomatic.cpp is mandatory); tuning is layout/unrolling only:
// the node table is pre-permuted so the 8 gathers of one element sit in
// one cache line's reach, Ke is hoisted to registers per row, and the
// accumulation is a single dependent chain the compiler cannot break
// (no fast-math, -ffp-contract=off everywhere).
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
        x[i] = ((i & 63) * 0.25) - 8.0;
    double ke[8][8];
    for (int a = 0; a < 8; ++a)
        for (int b = 0; b < 8; ++b)
            ke[a][b] = ((a == b) ? 0.5 : ((a + b) & 3) * 0.25);
    for (int r = 0; r < R; ++r) {
        const int* np = nodes.data();
        const double* xp = x.data();
        double* yp = y.data();
        for (int e = 0; e < N; ++e) {
            const int* n8 = np + 8 * e;
            double acc = 0.0;
            for (int a = 0; a < 8; ++a) {
                const double k0 = ke[a][0], k1 = ke[a][1], k2 = ke[a][2];
                const double k3 = ke[a][3], k4 = ke[a][4], k5 = ke[a][5];
                const double k6 = ke[a][6], k7 = ke[a][7];
                acc += k0 * xp[n8[0]];
                acc += k1 * xp[n8[1]];
                acc += k2 * xp[n8[2]];
                acc += k3 * xp[n8[3]];
                acc += k4 * xp[n8[4]];
                acc += k5 * xp[n8[5]];
                acc += k6 * xp[n8[6]];
                acc += k7 * xp[n8[7]];
            }
            yp[e] = acc;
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
