// Évaluation « apprenable » : valeurs des pièces + tables par case (milieu/finale)
// + concepts : mobilité, attaque du roi, pions passés, structure, paire de fous, tours ouvertes.
use crate::board::*;

pub const NBASE: usize = 12 + 2 * 6 * 64; // 780
// index des concepts
pub const MOB_MG: usize = NBASE;        // 4 (C, F, T, D)
pub const MOB_EG: usize = NBASE + 4;    // 4
pub const KATT: usize = NBASE + 8;      // 4 (milieu)
pub const PASS_MG: usize = NBASE + 12;  // 8 (rangée relative)
pub const PASS_EG: usize = NBASE + 20;  // 8
pub const DOUBLED: usize = NBASE + 28;  // mg, eg
pub const ISOLATED: usize = NBASE + 30; // mg, eg
pub const BPAIR: usize = NBASE + 32;    // mg, eg
pub const ROOK_OPEN: usize = NBASE + 34;  // mg
pub const ROOK_SEMI: usize = NBASE + 35;  // mg
pub const NPARAM: usize = NBASE + 36;

pub struct Weights {
    pub w: Vec<i32>,
}

impl Weights {
    pub fn initial() -> Weights {
        let mut w = vec![0; NPARAM];
        let vals = [100, 320, 330, 500, 900, 0];
        for i in 0..6 { w[i] = vals[i]; w[6 + i] = vals[i]; }
        Weights { w }
    }
    pub fn load(path: &str) -> Option<Weights> {
        let s = std::fs::read_to_string(path).ok()?;
        Weights::load_str(&s)
    }
    pub fn load_str(s: &str) -> Option<Weights> {
        let mut w: Vec<i32> = s.split_whitespace().filter_map(|x| x.parse().ok()).collect();
        if w.len() == NBASE { w.resize(NPARAM, 0); }
        if w.len() != NPARAM { return None; }
        Some(Weights { w })
    }
    pub fn clone_w(&self) -> Weights { Weights { w: self.w.clone() } }
    #[inline] pub fn mat_mg(&self, t: usize) -> i32 { self.w[t] }
    #[inline] pub fn mat_eg(&self, t: usize) -> i32 { self.w[6 + t] }
    #[inline] pub fn pst_mg(&self, t: usize, s: usize) -> i32 { self.w[12 + t * 64 + s] }
    #[inline] pub fn pst_eg(&self, t: usize, s: usize) -> i32 { self.w[12 + 384 + t * 64 + s] }
}

pub const PHASE_W: [i32; 7] = [0, 0, 1, 1, 2, 4, 0];

pub fn phase_of(b: &Board) -> i32 {
    let mut phase = 0;
    for s in 0..128usize { if s & 0x88 == 0 && b.sq[s] != EMPTY { phase += PHASE_W[ptype(b.sq[s]) as usize]; } }
    phase.min(24)
}

// Concepts : appelle f(index, compte_blanc_moins_noir, est_milieu)
pub fn concepts(b: &Board, f: &mut dyn FnMut(usize, i32, bool)) {
    // fichiers de pions
    let mut pf = [[0i32; 8]; 2];
    let mut wmin = [8i32; 8]; // rangée du pion blanc le plus bas par colonne
    let mut bmax = [-1i32; 8]; // rangée du pion noir le plus haut par colonne
    for s in 0..128usize {
        if s & 0x88 != 0 { continue; }
        if ptype(b.sq[s]) == PAWN {
            let c = (pcolor(b.sq[s]) >> 3) as usize; let f = s & 7; let r = (s >> 4) as i32;
            pf[c][f] += 1;
            if c == 0 { wmin[f] = wmin[f].min(r); } else { bmax[f] = bmax[f].max(r); }
        }
    }
    let mut mob = [0i32; 4];
    let mut katt = [0i32; 4];
    let mut pass_r = [0i32; 8];
    let mut doubled = 0; let mut isolated = 0; let mut bishops = [0; 2];
    let mut ropen = 0; let mut rsemi = 0;
    let kzone = |c: usize, t: i32| -> bool {
        let k = b.king[c] as i32;
        let d = t - k;
        let (df, dr) = ((t & 7) - (k & 7), (t >> 4) - (k >> 4));
        let _ = d;
        df.abs() <= 1 && dr.abs() <= 1
    };
    for s in 0..128usize {
        if s & 0x88 != 0 { continue; }
        let p = b.sq[s];
        if p == EMPTY { continue; }
        let c = (pcolor(p) >> 3) as usize; // 0 blanc, 1 noir
        let sign = if c == 0 { 1 } else { -1 };
        let enemy = 1 - c;
        let t = ptype(p);
        match t {
            PAWN => {
                let file = s & 7; let rank = s >> 4;
                let rel = if c == 0 { rank } else { 7 - rank };
                if pf[c][file] > 1 { doubled += sign; }
                let l = if file > 0 { pf[c][file - 1] } else { 0 };
                let r = if file < 7 { pf[c][file + 1] } else { 0 };
                if l + r == 0 { isolated += sign; }
                // passé : aucun pion adverse devant sur sa colonne et les voisines
                let mut passed = true;
                for ff in file.saturating_sub(1)..=(file + 1).min(7) {
                    if c == 0 { if bmax[ff] > rank as i32 { passed = false; } }
                    else if wmin[ff] < rank as i32 { passed = false; }
                }
                if passed { pass_r[rel] += sign; }
            }
            KNIGHT | BISHOP | ROOK | QUEEN => {
                let idx = (t - 2) as usize;
                if t == BISHOP { bishops[c] += 1; }
                if t == ROOK {
                    let file = s & 7;
                    if pf[c][file] == 0 { if pf[enemy][file] == 0 { ropen += sign; } else { rsemi += sign; } }
                }
                let mut m = 0; let mut a = 0;
                let mut visit = |tt: i32| { m += 1; if kzone(enemy, tt) { a += 1; } };
                if t == KNIGHT {
                    for d in KNIGHT_D { let tt = s as i32 + d; if on_board(tt) { let q = b.sq[tt as usize]; if q == EMPTY || (pcolor(q) >> 3) as usize != c { visit(tt); } } }
                } else {
                    let dirs: &[i32] = match t { BISHOP => &KING_D[4..8], ROOK => &KING_D[0..4], _ => &KING_D };
                    for &d in dirs {
                        let mut tt = s as i32 + d;
                        while on_board(tt) {
                            let q = b.sq[tt as usize];
                            if q == EMPTY { visit(tt); } else { if (pcolor(q) >> 3) as usize != c { visit(tt); } break; }
                            tt += d;
                        }
                    }
                }
                mob[idx] += sign * m;
                katt[idx] += sign * a;
            }
            _ => {}
        }
    }
    for i in 0..4 { f(MOB_MG + i, mob[i], true); f(MOB_EG + i, mob[i], false); f(KATT + i, katt[i], true); }
    for r in 1..7 { f(PASS_MG + r, pass_r[r], true); f(PASS_EG + r, pass_r[r], false); }
    f(DOUBLED, doubled, true); f(DOUBLED + 1, doubled, false);
    f(ISOLATED, isolated, true); f(ISOLATED + 1, isolated, false);
    let bp = (bishops[0] >= 2) as i32 - (bishops[1] >= 2) as i32;
    f(BPAIR, bp, true); f(BPAIR + 1, bp, false);
    f(ROOK_OPEN, ropen, true); f(ROOK_SEMI, rsemi, true);
}

// Partie rapide : matériel + cases, point de vue du camp au trait
pub fn evaluate_fast(b: &Board, w: &Weights) -> i32 {
    let mut mg = 0; let mut eg = 0; let mut phase = 0;
    for s in 0..128usize {
        if s & 0x88 != 0 { continue; }
        let p = b.sq[s];
        if p == EMPTY { continue; }
        let t = (ptype(p) - 1) as usize;
        let s64 = sq64(s);
        let (idx, sign) = if pcolor(p) == WHITE { (s64, 1) } else { (s64 ^ 56, -1) };
        mg += sign * (w.mat_mg(t) + w.pst_mg(t, idx));
        eg += sign * (w.mat_eg(t) + w.pst_eg(t, idx));
        phase += PHASE_W[ptype(p) as usize];
    }
    let phase = phase.min(24);
    let score = (mg * phase + eg * (24 - phase)) / 24;
    if b.side == WHITE { score } else { -score }
}

// Score du point de vue du camp au trait
pub fn evaluate(b: &Board, w: &Weights) -> i32 {
    let mut mg = 0;
    let mut eg = 0;
    let mut phase = 0;
    for s in 0..128usize {
        if s & 0x88 != 0 { continue; }
        let p = b.sq[s];
        if p == EMPTY { continue; }
        let t = (ptype(p) - 1) as usize;
        let s64 = sq64(s);
        let (idx, sign) = if pcolor(p) == WHITE { (s64, 1) } else { (s64 ^ 56, -1) };
        mg += sign * (w.mat_mg(t) + w.pst_mg(t, idx));
        eg += sign * (w.mat_eg(t) + w.pst_eg(t, idx));
        phase += PHASE_W[ptype(p) as usize];
    }
    concepts(b, &mut |i, c, is_mg| { if is_mg { mg += w.w[i] * c; } else { eg += w.w[i] * c; } });
    let phase = phase.min(24);
    let score = (mg * phase + eg * (24 - phase)) / 24;
    if b.side == WHITE { score } else { -score }
}
