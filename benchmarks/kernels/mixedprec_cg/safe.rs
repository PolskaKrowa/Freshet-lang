// mixedprec_cg — safe Rust (TopOpt kernels). Same arithmetic in
// the same order; the narrowing stores are explicit `as f32` (the
// narrow_cast shape), no mul_add, bounds-checked indexing only.
use std::time::Instant;

const N: usize = 1048576;
const ITER: i64 = 40;

#[inline(never)]
fn hot() -> i64 {
    let mut x = vec![0.0f32; N];
    let mut p = vec![0.0f32; N];
    let mut s = vec![0.0f32; N];
    let mut b = vec![0.0f64; N];
    let mut r = vec![0.0f64; N];
    for k in 0..N {
        let bk = ((k & 31) as f64) * 0.125;
        b[k] = bk;
        p[k] = bk as f32;
        r[k] = bk;
    }
    let mut rr: f64 = 0.0;
    for k in 0..N { rr += r[k] * r[k]; }
    for _it in 0..ITER {
        for k in 0..N {
            let pk = p[k] as f64;
            let pm = if k > 0 { p[k - 1] as f64 } else { 0.0 };
            let pq = if k + 1 < N { p[k + 1] as f64 } else { 0.0 };
            s[k] = (0.25 * (pm + 2.0 * pk + pq)) as f32;
        }
        let mut pap: f64 = 0.0;
        for k in 0..N { pap += (p[k] as f64) * (s[k] as f64); }
        let alpha = rr / pap;
        for k in 0..N {
            x[k] = (x[k] as f64 + alpha * (p[k] as f64)) as f32;
        }
        for k in 0..N { r[k] -= alpha * (s[k] as f64); }
        let mut rr2: f64 = 0.0;
        for k in 0..N { rr2 += r[k] * r[k]; }
        let beta = rr2 / rr;
        for k in 0..N {
            p[k] = (r[k] + beta * (p[k] as f64)) as f32;
        }
        rr = rr2;
    }
    let mut acc: f64 = 0.0;
    for k in 0..N { acc += x[k] as f64; }
    (acc * 65536.0) as i64
}

fn main() {
    let t0 = Instant::now();
    let cs = hot();
    let t1 = Instant::now();
    println!("TIME {}", t1.duration_since(t0).as_nanos());
    println!("CS {}", cs);
}
