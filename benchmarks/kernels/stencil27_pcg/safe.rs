// stencil27_pcg — safe Rust (TopOpt kernels). Same arithmetic in
// the same order (rule 3); no mul_add, bounds-checked indexing only.
use std::time::Instant;

const NZ: usize = 48;
const NY: usize = 64;
const NX: usize = 64;
const N: usize = NZ * NY * NX;
const ITER: i64 = 12;

#[inline(never)]
fn stencil(v: &[f64], out: &mut f64, kk: usize, jj: usize, ii: usize) {
    const WC: f64 = 0.5;
    const WF: f64 = 0.125;
    const WE: f64 = 0.0625;
    const WN: f64 = 0.03125;
    let mut acc: f64 = 0.0;
    for dk in -1i64..=1 {
        for dj in -1i64..=1 {
            for di in -1i64..=1 {
                if di == 0 && dj == 0 && dk == 0 { continue; }
                let qk = kk as i64 + dk;
                let qj = jj as i64 + dj;
                let qi = ii as i64 + di;
                if qk < 0 || qj < 0 || qi < 0 { continue; }
                let (qk, qj, qi) = (qk as usize, qj as usize, qi as usize);
                if qk >= NZ || qj >= NY || qi >= NX { continue; }
                let m = (di.abs() + dj.abs() + dk.abs()) as usize;
                let w = if m == 1 { WF } else if m == 2 { WE } else { WN };
                acc += w * v[qk * NY * NX + qj * NX + qi];
            }
        }
    }
    let c = kk * NY * NX + jj * NX + ii;
    *out = WC * v[c] + acc;
}

#[inline(never)]
fn hot() -> i64 {
    let mut x = vec![0.0f64; N];
    let mut b = vec![0.0f64; N];
    let mut r = vec![0.0f64; N];
    let mut p = vec![0.0f64; N];
    let mut ap = vec![0.0f64; N];
    for k in 0..N {
        x[k] = ((k & 15) as f64) * 0.125 - 1.0;
        b[k] = (((k >> 4) & 7) as f64) * 0.25;
    }
    let mut av: f64;
    for kk in 0..NZ {
        for jj in 0..NY {
            for ii in 0..NX {
                stencil(&x, &mut av, kk, jj, ii);
                let c = kk * NY * NX + jj * NX + ii;
                r[c] = b[c] - av;
                p[c] = r[c];
            }
        }
    }
    let mut rr: f64 = 0.0;
    for k in 0..N { rr += r[k] * r[k]; }
    for _it in 0..ITER {
        for kk in 0..NZ {
            for jj in 0..NY {
                for ii in 0..NX {
                    stencil(&p, &mut av, kk, jj, ii);
                    ap[kk * NY * NX + jj * NX + ii] = av;
                }
            }
        }
        let mut pap: f64 = 0.0;
        for k in 0..N { pap += p[k] * ap[k]; }
        let alpha = rr / pap;
        for k in 0..N { x[k] += alpha * p[k]; }
        for k in 0..N { r[k] -= alpha * ap[k]; }
        let mut rr2: f64 = 0.0;
        for k in 0..N { rr2 += r[k] * r[k]; }
        let beta = rr2 / rr;
        for k in 0..N { p[k] = r[k] + beta * p[k]; }
        rr = rr2;
    }
    let mut s: f64 = 0.0;
    for k in 0..N { s += x[k]; }
    (s * 65536.0) as i64
}

fn main() {
    let t0 = Instant::now();
    let cs = hot();
    let t1 = Instant::now();
    println!("TIME {}", t1.duration_since(t0).as_nanos());
    println!("CS {}", cs);
}
