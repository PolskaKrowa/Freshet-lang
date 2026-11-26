// colour8_gs — safe Rust (TopOpt kernels). Same arithmetic in the
// same per-cell order; no mul_add, bounds-checked indexing only.
use std::time::Instant;

const NY: usize = 512;
const NX: usize = 512;
const R: i64 = 8;

#[inline(never)]
fn hot() -> i64 {
    let mut u = vec![0.0f64; NY * NX];
    let mut b = vec![0.0f64; NY * NX];
    for j in 0..NY {
        for i in 0..NX {
            u[j * NX + i] = ((i & 7) as f64) * 0.25;
            b[j * NX + i] = (((i + j) & 15) as f64) * 0.125;
        }
    }
    for _r in 0..R {
        for c in 0..8 {
            for j in 0..NY {
                for i in 0..NX {
                    let colour = ((j & 1) << 2) | ((i & 1) << 1) |
                                 (((j >> 1) + (i >> 1)) & 1);
                    if colour != c { continue; }
                    let up = if j > 0 { u[(j - 1) * NX + i] } else { 0.0 };
                    let dn = if j + 1 < NY { u[(j + 1) * NX + i] } else { 0.0 };
                    let lf = if i > 0 { u[j * NX + i - 1] } else { 0.0 };
                    let rt = if i + 1 < NX { u[j * NX + i + 1] } else { 0.0 };
                    u[j * NX + i] = 0.25 * (b[j * NX + i] + up + dn + lf + rt);
                }
            }
        }
    }
    let mut s: f64 = 0.0;
    for k in 0..(NY * NX) { s += u[k]; }
    (s * 65536.0) as i64
}

fn main() {
    let t0 = Instant::now();
    let cs = hot();
    let t1 = Instant::now();
    println!("TIME {}", t1.duration_since(t0).as_nanos());
    println!("CS {}", cs);
}
