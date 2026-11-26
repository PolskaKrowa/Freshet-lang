// hex8_gather — safe Rust (spec: ../KERNELS.md, TopOpt kernels).
// Same arithmetic in the same order; no mul_add (bit-identity rule),
// no unsafe, Vec-checked indexing.
use std::time::Instant;

const N: usize = 262144;
const R: i64 = 8;

#[inline(never)]
fn hot() -> i64 {
    let mut x = vec![0.0f64; 8 * N];
    let mut y = vec![0.0f64; N];
    let mut nodes = vec![0usize; 8 * N];
    for e in 0..N {
        for a in 0..8usize {
            nodes[8 * e + a] = (8 * e + a) % (8 * N - 8);
        }
    }
    for i in 0..(8 * N) {
        x[i] = ((i & 63) as f64) * 0.25 - 8.0;
    }
    let mut ke = [[0.0f64; 8]; 8];
    for a in 0..8usize {
        for b in 0..8usize {
            ke[a][b] = if a == b { 0.5 } else { ((a + b) & 3) as f64 * 0.25 };
        }
    }
    for _r in 0..R {
        for e in 0..N {
            let mut acc: f64 = 0.0;
            for a in 0..8usize {
                let k = ke[a];
                let base = 8 * e;
                acc += k[0] * x[nodes[base + 0]];
                acc += k[1] * x[nodes[base + 1]];
                acc += k[2] * x[nodes[base + 2]];
                acc += k[3] * x[nodes[base + 3]];
                acc += k[4] * x[nodes[base + 4]];
                acc += k[5] * x[nodes[base + 5]];
                acc += k[6] * x[nodes[base + 6]];
                acc += k[7] * x[nodes[base + 7]];
            }
            y[e] = acc;
        }
    }
    let mut s: f64 = 0.0;
    for e in 0..N {
        s += y[e];
    }
    (s * 65536.0) as i64
}

fn main() {
    let t0 = Instant::now();
    let cs = hot();
    let t1 = Instant::now();
    println!("TIME {}", t1.duration_since(t0).as_nanos());
    println!("CS {}", cs);
}
