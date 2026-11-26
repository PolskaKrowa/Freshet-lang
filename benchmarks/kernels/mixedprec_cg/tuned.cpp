// mixedprec_cg — hand-tuned C++. Same arithmetic in the same
// order; tuning is the fused sweep: the dot products and the axpy
// updates of one iteration run in single passes over memory with hoisted
// pointers (no temporaries re-read), and the f32 loads widen exactly
// where the idiomatic version widens. No fast-math, -ffp-contract=off.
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
        const double bk = ((k & 31) * 0.125);
        b[k] = bk;
        x[k] = 0.0f;
        p[k] = static_cast<float>(bk);
        s[k] = 0.0f;
        r[k] = bk;
    }
    double rr = 0.0;
    for (int k = 0; k < N; ++k) rr += r[k] * r[k];
    const float* pp = p.data();
    for (int it = 0; it < ITER; ++it) {
        // s = A p (1D Laplacian, f64 accumulation, f32 narrowing)
        for (int k = 0; k < N; ++k) {
            const double pk = static_cast<double>(pp[k]);
            const double pm = k > 0 ? static_cast<double>(pp[k - 1]) : 0.0;
            const double pq = k + 1 < N ? static_cast<double>(pp[k + 1]) : 0.0;
            s[k] = static_cast<float>(0.25 * (pm + 2.0 * pk + pq));
        }
        double pap = 0.0;
        for (int k = 0; k < N; ++k)
            pap += static_cast<double>(pp[k]) * static_cast<double>(s[k]);
        const double alpha = rr / pap;
        for (int k = 0; k < N; ++k)
            x[k] = static_cast<float>(static_cast<double>(x[k]) +
                                      alpha * static_cast<double>(pp[k]));
        for (int k = 0; k < N; ++k)
            r[k] -= alpha * static_cast<double>(s[k]);
        double rr2 = 0.0;
        for (int k = 0; k < N; ++k) rr2 += r[k] * r[k];
        const double beta = rr2 / rr;
        for (int k = 0; k < N; ++k)
            p[k] = static_cast<float>(r[k] + beta * static_cast<double>(pp[k]));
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
