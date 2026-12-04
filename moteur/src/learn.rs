// Apprentissage seul : auto-jeu puis ajustement des poids (méthode Texel, descente de gradient Adam).
use crate::board::*;
use crate::eval::*;
use crate::search::*;
use std::io::{BufRead, Write};

struct Rng(u64);
impl Rng {
    fn next(&mut self) -> u64 { self.0 ^= self.0 << 13; self.0 ^= self.0 >> 7; self.0 ^= self.0 << 17; self.0 }
    fn below(&mut self, n: usize) -> usize { (self.next() % n as u64) as usize }
}

pub fn fen(b: &Board) -> String {
    let mut s = String::new();
    for r in (0..8).rev() {
        let mut e = 0;
        for f in 0..8 {
            let p = b.sq[r * 16 + f];
            if p == EMPTY { e += 1; continue; }
            if e > 0 { s.push_str(&e.to_string()); e = 0; }
            let c = match ptype(p) { PAWN => 'p', KNIGHT => 'n', BISHOP => 'b', ROOK => 'r', QUEEN => 'q', _ => 'k' };
            s.push(if pcolor(p) == WHITE { c.to_ascii_uppercase() } else { c });
        }
        if e > 0 { s.push_str(&e.to_string()); }
        if r > 0 { s.push('/'); }
    }
    s.push_str(if b.side == WHITE { " w " } else { " b " });
    let mut c = String::new();
    if b.castle & 1 != 0 { c.push('K'); } if b.castle & 2 != 0 { c.push('Q'); }
    if b.castle & 4 != 0 { c.push('k'); } if b.castle & 8 != 0 { c.push('q'); }
    if c.is_empty() { c.push('-'); }
    s.push_str(&c);
    s.push_str(" - 0 1");
    s
}

fn legal_moves(b: &mut Board, z: &Zobrist) -> Vec<Move> {
    let mut v = Vec::new();
    b.generate(&mut v, false);
    v.into_iter().filter(|&m| { let ok = b.make(m, z); if ok { b.unmake(); } ok }).collect()
}

fn insufficient(b: &Board) -> bool {
    let mut minor = 0;
    for s in 0..128usize {
        if s & 0x88 != 0 { continue; }
        match ptype(b.sq[s]) { PAWN | ROOK | QUEEN => return false, KNIGHT | BISHOP => minor += 1, _ => {} }
    }
    minor <= 1
}

// Joue n parties contre lui-même et écrit « fen|résultat » (résultat côté Blancs : 1, 0.5, 0)
pub fn selfplay(n: usize, nodes: u64, seed: u64, w: &Weights, z: &Zobrist, out_path: &str) {
    let mut rng = Rng(seed | 1);
    let mut s = Searcher::new(16);
    s.silent = true;
    let mut out = std::io::BufWriter::new(std::fs::File::create(out_path).unwrap());
    let start = "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1";
    let mut done = 0;
    let mut npos = 0;
    while done < n {
        let mut b = Board::from_fen(start, z).unwrap();
        // ouverture au hasard : 8 demi-coups aléatoires
        let mut ok = true;
        for _ in 0..8 {
            let ms = legal_moves(&mut b, z);
            if ms.is_empty() { ok = false; break; }
            let m = ms[rng.below(ms.len())];
            b.make(m, z);
        }
        if !ok { continue; }
        s.clear();
        s.soft_ms = u128::MAX; s.hard_ms = u128::MAX; s.max_depth = 64; s.node_limit = nodes;
        let (_, sc0) = s.think(&mut b, z, w);
        if sc0.abs() > 250 { continue; }
        let mut positions: Vec<String> = Vec::new();
        let mut counts: std::collections::HashMap<u64, u32> = std::collections::HashMap::new();
        let mut result = 0.5f32;
        let mut win_streak = 0;
        let mut ply = 0;
        loop {
            let ms = legal_moves(&mut b, z);
            if ms.is_empty() {
                result = if b.in_check(b.side) { if b.side == WHITE { 0.0 } else { 1.0 } } else { 0.5 };
                break;
            }
            if b.half >= 100 || insufficient(&b) || ply > 400 { result = 0.5; break; }
            let c = counts.entry(b.hash).or_insert(0); *c += 1;
            if *c >= 3 { result = 0.5; break; }
            s.node_limit = nodes;
            let (m, sc) = s.think(&mut b, z, w);
            // score côté Blancs
            let wsc = if b.side == WHITE { sc } else { -sc };
            if wsc.abs() > 1200 { win_streak += 1; } else { win_streak = 0; }
            if win_streak >= 8 { result = if wsc > 0 { 1.0 } else { 0.0 }; break; }
            // position calme : pas d'échec et coup choisi qui n'est pas une prise
            let quiet = !b.in_check(b.side) && mflags(m) & F_CAPTURE == 0 && mpromo(m) == 0 && sc.abs() < 2000;
            if quiet && ply >= 4 { positions.push(fen(&b)); }
            b.make(m, z);
            ply += 1;
        }
        for p in &positions { writeln!(out, "{}|{}", p, result).unwrap(); npos += 1; }
        done += 1;
        if done % 50 == 0 { eprintln!("parties {} positions {}", done, npos); }
    }
}

// Caractéristiques linéaires d'une position : eval_blanc = somme coef * poids
fn features(b: &Board) -> Vec<(u32, f32)> {
    let ph = phase_of(b) as f32 / 24.0;
    let mut f: Vec<(u32, f32)> = Vec::with_capacity(64);
    for s in 0..128usize {
        if s & 0x88 != 0 { continue; }
        let p = b.sq[s];
        if p == EMPTY { continue; }
        let t = (ptype(p) - 1) as usize;
        let s64 = sq64(s);
        let (idx, sign) = if pcolor(p) == WHITE { (s64, 1.0) } else { (s64 ^ 56, -1.0) };
        f.push((t as u32, sign * ph));
        f.push(((6 + t) as u32, sign * (1.0 - ph)));
        f.push(((12 + t * 64 + idx) as u32, sign * ph));
        f.push(((12 + 384 + t * 64 + idx) as u32, sign * (1.0 - ph)));
    }
    concepts(b, &mut |i, c, is_mg| { if c != 0 { f.push((i as u32, c as f32 * if is_mg { ph } else { 1.0 - ph })); } });
    f
}

pub fn tune(files: &[String], w0: &Weights, z: &Zobrist, epochs: usize, out_path: &str) {
    let mut data: Vec<(Vec<(u32, f32)>, f32)> = Vec::new();
    for fp in files {
        let f = std::fs::File::open(fp).unwrap();
        for line in std::io::BufReader::new(f).lines() {
            let line = line.unwrap();
            let mut it = line.split('|');
            let (Some(fe), Some(r)) = (it.next(), it.next()) else { continue };
            if let Some(b) = Board::from_fen(fe, z) { data.push((features(&b), r.parse().unwrap_or(0.5))); }
        }
    }
    let n = data.len() as f32;
    eprintln!("positions : {}", data.len());
    let mut w: Vec<f32> = w0.w.iter().map(|&x| x as f32).collect();
    let evalf = |w: &Vec<f32>, f: &Vec<(u32, f32)>| -> f32 { f.iter().map(|&(i, c)| w[i as usize] * c).sum() };
    let err = |w: &Vec<f32>, k: f32| -> f32 {
        data.iter().map(|(f, r)| { let s = 1.0 / (1.0 + 10f32.powf(-k * evalf(w, f) / 400.0)); (r - s) * (r - s) }).sum::<f32>() / n
    };
    // constante K qui colle le mieux aux poids de départ
    let mut k = 1.0f32; let mut best = f32::MAX;
    for i in 1..=30 { let kk = i as f32 * 0.1; let e = err(&w, kk); if e < best { best = e; k = kk; } }
    eprintln!("K = {:.1}, erreur de départ {:.5}", k, best);
    let np = w.len();
    let (mut m, mut v) = (vec![0f32; np], vec![0f32; np]);
    let lr = 2.0f32; let (b1, b2) = (0.9f32, 0.999f32);
    let ln10 = std::f32::consts::LN_10;
    for ep in 1..=epochs {
        let mut g = vec![0f32; np];
        for (f, r) in &data {
            let e = evalf(&w, f);
            let s = 1.0 / (1.0 + 10f32.powf(-k * e / 400.0));
            let d = -2.0 * (r - s) * s * (1.0 - s) * k * ln10 / 400.0;
            for &(i, c) in f { g[i as usize] += d * c; }
        }
        for i in 0..np {
            if i == 5 || i == 11 { continue; } // valeur du roi figée à 0
            let gi = g[i] / n + 1e-9 * w[i] * if i >= 12 { 1.0 } else { 0.0 };
            m[i] = b1 * m[i] + (1.0 - b1) * gi;
            v[i] = b2 * v[i] + (1.0 - b2) * gi * gi;
            let mh = m[i] / (1.0 - b1.powi(ep as i32));
            let vh = v[i] / (1.0 - b2.powi(ep as i32));
            w[i] -= lr * mh / (vh.sqrt() + 1e-8);
        }
        if ep % 50 == 0 || ep == epochs { eprintln!("époque {} erreur {:.5}", ep, err(&w, k)); }
    }
    let mut o = std::fs::File::create(out_path).unwrap();
    let s: Vec<String> = w.iter().map(|x| (x.round() as i32).to_string()).collect();
    writeln!(o, "{}", s.join(" ")).unwrap();
}
