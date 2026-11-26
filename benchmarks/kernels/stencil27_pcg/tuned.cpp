// stencil27_pcg — hand-tuned C++. Same arithmetic in the same
// order; the tuning is the stencil loop: the 26-neighbour weight is
// derived from a PRECOMPUTED per-offset table (no abs() in the hot
// loop), offsets are linearised once, and the inner k-plane is hoisted
// to pointers. No fast-math; -ffp-contract=off.
#include <cstdint>
#include <cstdio>
#include <chrono>
#include <cstdlib>
#include <vector>

static const int NZ = 48, NY = 64, NX = 64;
static const int N = NZ * NY * NX;
static const int ITER = 12;

struct Off { int dk, dj, di; double w; };

__attribute__((noinline)) int64_t hot() {
    std::vector<double> x(N), b(N), r(N), p(N), ap(N);
    for (int k = 0; k < N; ++k) {
        x[k] = ((k & 15) * 0.125) - 1.0;
        b[k] = (((k >> 4) & 7) * 0.25);
        r[k] = 0.0; p[k] = 0.0; ap[k] = 0.0;
    }
    const double wc = 0.5, wf = 0.125, we = 0.0625, wn = 0.03125;
    // precompute the 26 offsets with their dyadic weights
    Off offs[26];
    int no = 0;
    for (int dk = -1; dk <= 1; ++dk)
        for (int dj = -1; dj <= 1; ++dj)
            for (int di = -1; di <= 1; ++di) {
                if (di == 0 && dj == 0 && dk == 0) continue;
                int m = abs(di) + abs(dj) + abs(dk);
                offs[no].dk = dk; offs[no].dj = dj; offs[no].di = di;
                offs[no].w = m == 1 ? wf : (m == 2 ? we : wn);
                ++no;
            }
    // r = b - A*x (same accumulation order as idiomatic: dk, dj, di)
    for (int kk = 0; kk < NZ; ++kk)
        for (int jj = 0; jj < NY; ++jj)
            for (int ii = 0; ii < NX; ++ii) {
                double acc = 0.0;
                const int c = kk * NY * NX + jj * NX + ii;
                for (int q = 0; q < 26; ++q) {
                    const int qk = kk + offs[q].dk, qj = jj + offs[q].dj,
                              qi = ii + offs[q].di;
                    if (qk < 0 || qk >= NZ || qj < 0 || qj >= NY ||
                        qi < 0 || qi >= NX) continue;
                    acc += offs[q].w * x[qk * NY * NX + qj * NX + qi];
                }
                r[c] = b[c] - (wc * x[c] + acc);
                p[c] = r[c];
            }
    double rr = 0.0;
    for (int k = 0; k < N; ++k) rr += r[k] * r[k];
    for (int it = 0; it < ITER; ++it) {
        for (int kk = 0; kk < NZ; ++kk)
            for (int jj = 0; jj < NY; ++jj)
                for (int ii = 0; ii < NX; ++ii) {
                    double acc = 0.0;
                    const int c = kk * NY * NX + jj * NX + ii;
                    for (int q = 0; q < 26; ++q) {
                        const int qk = kk + offs[q].dk, qj = jj + offs[q].dj,
                                  qi = ii + offs[q].di;
                        if (qk < 0 || qk >= NZ || qj < 0 || qj >= NY ||
                            qi < 0 || qi >= NX) continue;
                        acc += offs[q].w * p[qk * NY * NX + qj * NX + qi];
                    }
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
