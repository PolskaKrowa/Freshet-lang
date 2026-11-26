// colour8_gs — hand-tuned C++.  Same arithmetic in the same
// per-cell order; the tuning is the sweep structure: each colour's cell
// list is materialised once (row-major, the same order the idiomatic
// filter visits) so the sweep walks pure memory with hoisted row
// pointers and no per-cell colour test.
#include <cstdint>
#include <cstdio>
#include <chrono>
#include <vector>

static const int NY = 512, NX = 512, R = 8;

__attribute__((noinline)) int64_t hot() {
    std::vector<double> u(NY * NX), b(NY * NX);
    for (int j = 0; j < NY; ++j)
        for (int i = 0; i < NX; ++i) {
            u[j * NX + i] = ((i & 7) * 0.25);
            b[j * NX + i] = (((i + j) & 15) * 0.125);
        }
    // per-colour cell lists, row-major (identical visit order)
    std::vector<int> cls[8];
    for (int c = 0; c < 8; ++c) cls[c].reserve(NY * NX / 8);
    for (int j = 0; j < NY; ++j)
        for (int i = 0; i < NX; ++i) {
            int colour = ((j & 1) << 2) | ((i & 1) << 1) |
                         (((j >> 1) + (i >> 1)) & 1);
            cls[colour].push_back(j * NX + i);
        }
    for (int r = 0; r < R; ++r) {
        for (int c = 0; c < 8; ++c) {
            const int* cells = cls[c].data();
            const size_t n = cls[c].size();
            for (size_t k = 0; k < n; ++k) {
                const int idx = cells[k];
                const int j = idx / NX, i = idx % NX;
                double* rowu = &u[j * NX];
                const double up = j > 0 ? u[(j - 1) * NX + i] : 0.0;
                const double dn = j + 1 < NY ? u[(j + 1) * NX + i] : 0.0;
                const double lf = i > 0 ? rowu[i - 1] : 0.0;
                const double rt = i + 1 < NX ? rowu[i + 1] : 0.0;
                rowu[i] = 0.25 * (b[idx] + up + dn + lf + rt);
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
