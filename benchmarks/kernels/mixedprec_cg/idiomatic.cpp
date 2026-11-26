// mixedprec_cg — idiomatic C++ (TopOpt kernels). The mixed-
// precision CG idiom: the SEARCH vectors live in f32 (half the memory
// traffic — the memory-bound regime TopOpt sits in), the dot products
// and the scalar updates accumulate in f64. The narrowing stores are
// explicit (float(...) / static_cast<float>) — the narrow_cast shape.
// All input values dyadic; the CG scalars follow fixed operation order
// (rule 3). No fast-math, -ffp-contract=off.
#include <cstdint>
#include <cstdio>
#include <chrono>
#include <vector>

static const int N = 1048576;
static const int ITER = 40;

__attribute__((noinline)) int64_t hot() {
    std::vector<float> x(N), p(N), s(N);
    std::vector<double> b(N), r(N);
    for (int k = 0; k < N; ++k) {
        const double bk = ((k & 31) * 0.125);            // dyadic
        b[k] = bk;
        x[k] = 0.0f;
        p[k] = static_cast<float>(bk);                    // p = r = b
        s[k] = 0.0f;
        r[k] = bk;                                        // r = b
    }
    double rr = 0.0;
    for (int k = 0; k < N; ++k) rr += r[k] * r[k];
    for (int it = 0; it < ITER; ++it) {
        // s = A p with the 1D Laplacian stencil (p[k-1] + 2p[k] +
        // p[k+1]) * 0.25 — a LINEAR operator on p (CG consistency);
        // the matvec widens f32 -> f64, accumulates, narrows back
        for (int k = 0; k < N; ++k) {
            const double pk = static_cast<double>(p[k]);
            const double pm = k > 0 ? static_cast<double>(p[k - 1]) : 0.0;
            const double pp = k + 1 < N ? static_cast<double>(p[k + 1]) : 0.0;
            s[k] = static_cast<float>(0.25 * (pm + 2.0 * pk + pp));
        }
        double pap = 0.0;
        for (int k = 0; k < N; ++k)
            pap += static_cast<double>(p[k]) * static_cast<double>(s[k]);
        double alpha = rr / pap;
        for (int k = 0; k < N; ++k)
            x[k] = static_cast<float>(static_cast<double>(x[k]) +
                                      alpha * static_cast<double>(p[k]));
        for (int k = 0; k < N; ++k)
            r[k] -= alpha * static_cast<double>(s[k]);
        double rr2 = 0.0;
        for (int k = 0; k < N; ++k) rr2 += r[k] * r[k];
        double beta = rr2 / rr;
        for (int k = 0; k < N; ++k)
            p[k] = static_cast<float>(r[k] + beta * static_cast<double>(p[k]));
        rr = rr2;
    }
    double acc = 0.0;
    for (int k = 0; k < N; ++k) acc += static_cast<double>(x[k]);
    return static_cast<int64_t>(acc * 65536.0);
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
