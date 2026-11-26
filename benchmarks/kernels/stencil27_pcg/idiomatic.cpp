// stencil27_pcg — idiomatic C++ (TopOpt kernels). PCG with a
// constant-coefficient symmetrised 27-point stencil operator (the
// HPCG-like MGPCG shape the TopOpt driver needs). The stencil weights
// and all updates are exact dyadic; the CG scalars (dots, alpha/beta)
// are NOT dyadic but every operation is performed in a fixed order in
// all four implementations, which the suite's rule 3 covers. No
// fast-math, -ffp-contract=off.
#include <cstdint>
#include <cstdio>
#include <chrono>
#include <cstdlib>
#include <vector>

static const int NZ = 48, NY = 64, NX = 64;
static const int N = NZ * NY * NX;
static const int ITER = 12;

__attribute__((noinline)) int64_t hot() {
    std::vector<double> x(N), b(N), r(N), p(N), ap(N), z(N);
    for (int k = 0; k < N; ++k) {
        x[k] = ((k & 15) * 0.125) - 1.0;                  // dyadic
        b[k] = (((k >> 4) & 7) * 0.25);                   // dyadic
        r[k] = 0.0; p[k] = 0.0; ap[k] = 0.0; z[k] = 0.0;
    }
    // symmetrised 27-point weights (dyadic): centre 0.5, face 0.125,
    // edge 0.0625, corner 0.03125
    const double wc = 0.5, wf = 0.125, we = 0.0625, wn = 0.03125;
    // r = b - A*x  (A applied once, serial, fixed order)
    for (int kk = 0; kk < NZ; ++kk)
        for (int jj = 0; jj < NY; ++jj)
            for (int ii = 0; ii < NX; ++ii) {
                double acc = 0.0;
                for (int dk = -1; dk <= 1; ++dk)
                    for (int dj = -1; dj <= 1; ++dj)
                        for (int di = -1; di <= 1; ++di) {
                            if (di == 0 && dj == 0 && dk == 0) continue;
                            int qk = kk + dk, qj = jj + dj, qi = ii + di;
                            if (qk < 0 || qk >= NZ || qj < 0 || qj >= NY ||
                                qi < 0 || qi >= NX) continue;
                            double w = (abs(di) + abs(dj) + abs(dk) == 1)
                                       ? wf
                                       : (abs(di) + abs(dj) + abs(dk) == 2
                                          ? we : wn);
                            acc += w * x[qk * NY * NX + qj * NX + qi];
                        }
                const int c = kk * NY * NX + jj * NX + ii;
                r[c] = b[c] - (wc * x[c] + acc);
                p[c] = r[c];
            }
    double rr = 0.0;
    for (int k = 0; k < N; ++k) rr += r[k] * r[k];
    for (int it = 0; it < ITER; ++it) {
        // ap = A*p
        for (int kk = 0; kk < NZ; ++kk)
            for (int jj = 0; jj < NY; ++jj)
                for (int ii = 0; ii < NX; ++ii) {
                    double acc = 0.0;
                    for (int dk = -1; dk <= 1; ++dk)
                        for (int dj = -1; dj <= 1; ++dj)
                            for (int di = -1; di <= 1; ++di) {
                                if (di == 0 && dj == 0 && dk == 0) continue;
                                int qk = kk + dk, qj = jj + dj, qi = ii + di;
                                if (qk < 0 || qk >= NZ || qj < 0 || qj >= NY ||
                                    qi < 0 || qi >= NX) continue;
                                double w = (abs(di) + abs(dj) + abs(dk) == 1)
                                           ? wf
                                           : (abs(di) + abs(dj) + abs(dk) == 2
                                              ? we : wn);
                                acc += w * p[qk * NY * NX + qj * NX + qi];
                            }
                    const int c = kk * NY * NX + jj * NX + ii;
                    ap[c] = wc * p[c] + acc;
                }
        double pap = 0.0;
        for (int k = 0; k < N; ++k) pap += p[k] * ap[k];
        double alpha = rr / pap;
        for (int k = 0; k < N; ++k) x[k] += alpha * p[k];
        for (int k = 0; k < N; ++k) r[k] -= alpha * ap[k];
        double rr2 = 0.0;
        for (int k = 0; k < N; ++k) rr2 += r[k] * r[k];
        double beta = rr2 / rr;
        for (int k = 0; k < N; ++k) p[k] = r[k] + beta * p[k];
        rr = rr2;
    }
    double s = 0.0;
    for (int k = 0; k < N; ++k) s += x[k];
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
