// Recherche : approfondissement itératif, alpha-bêta PVS, quiescence,
// table de transposition, coups tueurs, historique, coup nul, réductions LMR.
use crate::board::*;
use crate::eval::*;
use std::time::Instant;

pub const INF: i32 = 32000;
pub const MATE: i32 = 31000;

#[derive(Clone, Copy, Default)]
struct TTEntry { key: u64, mv: Move, score: i16, depth: i8, flag: u8 }
const EXACT: u8 = 1;
const LOWER: u8 = 2;
const UPPER: u8 = 3;

pub struct Searcher {
    tt: Vec<TTEntry>,
    mask: usize,
    killers: [[Move; 2]; 128],
    history: Box<[[i32; 128]; 128]>,
    pub nodes: u64,
    start: Instant,
    pub soft_ms: u128,
    pub hard_ms: u128,
    pub max_depth: i32,
    pub node_limit: u64,
    stop: bool,
    pub silent: bool,
    pub contempt: i32,
    pub creative: i32,
    root_side: u8,
    seed: u64,
    pub last_creative: bool,
}

pub const MVV: [i32; 7] = [0, 100, 300, 310, 500, 900, 0];

impl Searcher {
    pub fn new(mb: usize) -> Searcher {
        let n = (mb * 1024 * 1024 / std::mem::size_of::<TTEntry>()).next_power_of_two() / 2;
        Searcher {
            tt: vec![TTEntry::default(); n], mask: n - 1,
            killers: [[0; 2]; 128], history: Box::new([[0; 128]; 128]),
            nodes: 0, start: Instant::now(), soft_ms: 1000, hard_ms: 2000, max_depth: 64, node_limit: u64::MAX, stop: false, silent: false, contempt: 0, creative: 0, root_side: 0, seed: 0x2545F4914F6CDD1D, last_creative: false,
        }
    }
    pub fn clear(&mut self) {
        for e in self.tt.iter_mut() { *e = TTEntry::default(); }
        self.killers = [[0; 2]; 128];
        for r in self.history.iter_mut() { for x in r.iter_mut() { *x = 0; } }
    }

    fn time_up(&mut self) -> bool {
        if self.nodes & 2047 == 0 {
            if self.start.elapsed().as_millis() >= self.hard_ms || self.nodes >= self.node_limit { self.stop = true; }
        }
        self.stop
    }

    fn score_move(&self, b: &Board, m: Move, tt_mv: Move, ply: usize) -> i32 {
        if m == tt_mv { return 1_000_000; }
        if mflags(m) & F_CAPTURE != 0 {
            let victim = if mflags(m) & F_EP != 0 { PAWN } else { ptype(b.sq[mto(m)]) };
            let attacker = ptype(b.sq[mfrom(m)]);
            return 500_000 + MVV[victim as usize] * 10 - attacker as i32;
        }
        if mpromo(m) == QUEEN { return 450_000; }
        if self.killers[ply][0] == m { return 400_000; }
        if self.killers[ply][1] == m { return 390_000; }
        self.history[mfrom(m)][mto(m)]
    }

    fn quiesce(&mut self, b: &mut Board, z: &Zobrist, w: &Weights, mut alpha: i32, beta: i32, ply: usize) -> i32 {
        self.nodes += 1;
        if self.time_up() { return 0; }
        let fast = evaluate_fast(b, w);
        const LAZY: i32 = 300;
        if fast - LAZY >= beta { return fast - LAZY; }
        let stand = if fast + LAZY <= alpha { fast + LAZY } else { evaluate(b, w) };
        if stand >= beta { return stand; }
        if stand > alpha { alpha = stand; }
        if ply >= 120 { return stand; }
        let mut moves = Vec::with_capacity(32);
        b.generate(&mut moves, true);
        let mut sc: Vec<(i32, Move)> = moves.iter().map(|&m| (self.score_move(b, m, 0, ply), m)).collect();
        sc.sort_unstable_by(|a, b| b.0.cmp(&a.0));
        for (_, m) in sc {
            if !b.make(m, z) { continue; }
            let v = -self.quiesce(b, z, w, -beta, -alpha, ply + 1);
            b.unmake();
            if self.stop { return 0; }
            if v >= beta { return v; }
            if v > alpha { alpha = v; }
        }
        alpha
    }

    fn negamax(&mut self, b: &mut Board, z: &Zobrist, w: &Weights, mut depth: i32, mut alpha: i32, beta: i32, ply: usize, null_ok: bool) -> i32 {
        if ply > 0 && (b.half >= 100 || b.is_repetition()) { return self.draw(b); }
        let in_check = b.in_check(b.side);
        if in_check { depth += 1; }
        if depth <= 0 { return self.quiesce(b, z, w, alpha, beta, ply); }
        self.nodes += 1;
        if self.time_up() { return 0; }
        if ply >= 120 { return evaluate(b, w); }
        let pv_node = beta - alpha > 1;

        // Table de transposition
        let idx = (b.hash as usize) & self.mask;
        let e = self.tt[idx];
        let mut tt_mv = 0;
        if e.key == b.hash {
            tt_mv = e.mv;
            if !pv_node && e.depth as i32 >= depth && ply > 0 {
                let mut s = e.score as i32;
                if s > MATE - 200 { s -= ply as i32; } else if s < -MATE + 200 { s += ply as i32; }
                match e.flag {
                    EXACT => return s,
                    LOWER if s >= beta => return s,
                    UPPER if s <= alpha => return s,
                    _ => {}
                }
            }
        }

        // Coup nul
        if null_ok && !in_check && !pv_node && depth >= 3 && self.has_pieces(b) && evaluate_fast(b, w) >= beta {
            let r = if depth > 6 { 3 } else { 2 };
            b.make_null(z);
            let v = -self.negamax(b, z, w, depth - 1 - r, -beta, -beta + 1, ply + 1, false);
            b.unmake_null();
            if self.stop { return 0; }
            if v >= beta { return beta; }
        }

        let mut moves = Vec::with_capacity(64);
        b.generate(&mut moves, false);
        let mut sc: Vec<(i32, Move)> = moves.iter().map(|&m| (self.score_move(b, m, tt_mv, ply), m)).collect();
        sc.sort_unstable_by(|a, b| b.0.cmp(&a.0));

        let orig_alpha = alpha;
        let mut best = -INF;
        let mut best_mv = 0;
        let mut legal = 0;
        for (i, &(_, m)) in sc.iter().enumerate() {
            if !b.make(m, z) { continue; }
            legal += 1;
            let quiet = mflags(m) & F_CAPTURE == 0 && mpromo(m) == 0;
            let gives_check = b.in_check(b.side);
            let mut v;
            if legal == 1 {
                v = -self.negamax(b, z, w, depth - 1, -beta, -alpha, ply + 1, true);
            } else {
                let mut red = 0;
                if depth >= 3 && quiet && !in_check && !gives_check && i >= 3 {
                    red = 1 + (i as i32 >= 8) as i32 + (depth >= 6) as i32;
                    if pv_node { red -= 1; }
                    red = red.max(0).min(depth - 2);
                }
                v = -self.negamax(b, z, w, depth - 1 - red, -alpha - 1, -alpha, ply + 1, true);
                if v > alpha && red > 0 {
                    v = -self.negamax(b, z, w, depth - 1, -alpha - 1, -alpha, ply + 1, true);
                }
                if v > alpha && v < beta {
                    v = -self.negamax(b, z, w, depth - 1, -beta, -alpha, ply + 1, true);
                }
            }
            b.unmake();
            if self.stop { return 0; }
            if v > best {
                best = v;
                best_mv = m;
                if v > alpha {
                    alpha = v;
                    if v >= beta {
                        if quiet {
                            if self.killers[ply][0] != m { self.killers[ply][1] = self.killers[ply][0]; self.killers[ply][0] = m; }
                            let hh = &mut self.history[mfrom(m)][mto(m)];
                            *hh += depth * depth;
                            if *hh > 300_000 { for r in self.history.iter_mut() { for x in r.iter_mut() { *x /= 2; } } }
                        }
                        break;
                    }
                }
            }
        }
        if legal == 0 { return if in_check { -MATE + ply as i32 } else { self.draw(b) }; }

        let flag = if best >= beta { LOWER } else if best > orig_alpha { EXACT } else { UPPER };
        let mut store = best;
        if store > MATE - 200 { store += ply as i32; } else if store < -MATE + 200 { store -= ply as i32; }
        self.tt[idx] = TTEntry { key: b.hash, mv: best_mv, score: store as i16, depth: depth as i8, flag };
        best
    }

    #[inline]
    fn draw(&self, b: &Board) -> i32 { if b.side == self.root_side { -self.contempt } else { self.contempt } }

    fn has_pieces(&self, b: &Board) -> bool {
        for s in 0..128usize {
            if s & 0x88 != 0 { continue; }
            let p = b.sq[s];
            if p != EMPTY && pcolor(p) == b.side { let t = ptype(p); if t != PAWN && t != KING { return true; } }
        }
        false
    }

    // Renvoie (meilleur coup, score)
    pub fn think(&mut self, b: &mut Board, z: &Zobrist, w: &Weights) -> (Move, i32) {
        self.start = Instant::now();
        self.nodes = 0;
        self.stop = false;
        self.killers = [[0; 2]; 128];
        self.root_side = b.side;
        self.last_creative = false;
        let mut best_mv = 0;
        let mut best_score = 0;
        // repli : premier coup légal
        let mut v = Vec::new();
        b.generate(&mut v, false);
        for m in v { if b.make(m, z) { b.unmake(); best_mv = m; break; } }
        let mut score = 0;
        let mut done_depth = 0;
        for depth in 1..=self.max_depth {
            let (mut a, mut bt) = if depth >= 4 { (score - 40, score + 40) } else { (-INF, INF) };
            loop {
                score = self.negamax(b, z, w, depth, a, bt, 0, false);
                if self.stop { break; }
                if score <= a { a = -INF; } else if score >= bt { bt = INF; } else { break; }
            }
            if self.stop { break; }
            let e = self.tt[(b.hash as usize) & self.mask];
            if e.key == b.hash && e.mv != 0 { best_mv = e.mv; }
            best_score = score;
            done_depth = depth;
            if !self.silent {
                let ms = self.start.elapsed().as_millis().max(1);
                let sc = if score > MATE - 200 { format!("mate {}", (MATE - score + 1) / 2) } else if score < -MATE + 200 { format!("mate -{}", (MATE + score) / 2) } else { format!("cp {}", score) };
                println!("info depth {} score {} nodes {} nps {} time {} pv {}", depth, sc, self.nodes, self.nodes as u128 * 1000 / ms, ms, move_str(best_mv));
            }
            if self.start.elapsed().as_millis() >= self.soft_ms { break; }
            if score.abs() > MATE - 200 && depth > 6 { break; }
        }
        if self.creative > 0 && done_depth >= 4 && best_score.abs() < 400 {
            if let Some((m, sc)) = self.creative_pick(b, z, w, best_mv, best_score, done_depth) { self.last_creative = m != best_mv; return (m, sc); }
        }
        (best_mv, best_score)
    }

    fn rnd(&mut self) -> u64 { self.seed ^= self.seed << 13; self.seed ^= self.seed >> 7; self.seed ^= self.seed << 17; self.seed }

    // Audace vérifiée : un coup audacieux est testé à la même profondeur que le meilleur coup
    // (recherche à fenêtre nulle) et retenu seulement s'il vaut au moins meilleur - marge.
    fn creative_pick(&mut self, b: &mut Board, z: &Zobrist, w: &Weights, best_mv: Move, best_score: i32, depth: i32) -> Option<(Move, i32)> {
        let us = b.side;
        let opening = b.full <= 10;
        let mut moves = Vec::new();
        b.generate(&mut moves, false);
        let mut cand: Vec<(f64, Move)> = Vec::new();
        for &m in &moves {
            if m == best_mv { continue; }
            let from = mfrom(m); let to = mto(m);
            let piece = ptype(b.sq[from]);
            let victim = if mflags(m) & F_CAPTURE != 0 { if mflags(m) & F_EP != 0 { PAWN } else { ptype(b.sq[to]) } } else { 0 };
            if !b.make(m, z) { continue; }
            let check = b.in_check(b.side);
            b.unmake();
            let mut bold = 0.0f64;
            if check { bold += 1.5; }
            if piece != PAWN && piece != KING && b.attacked(to, us ^ 8) && MVV[piece as usize] > MVV[victim as usize] + 100 { bold += 3.0; }
            if piece == PAWN && victim == 0 { let rel = if us == WHITE { to >> 4 } else { 7 - (to >> 4) }; if rel >= 4 { bold += 1.0; } }
            // vers le roi adverse
            let ek = b.king[((us ^ 8) >> 3) as usize];
            let dist = |s: usize| ((s & 7) as i32 - (ek & 7) as i32).abs().max(((s >> 4) as i32 - (ek >> 4) as i32).abs());
            if piece != KING && dist(to) < dist(from) && dist(to) <= 2 { bold += 1.0; }
            if opening && bold == 0.0 { bold = 0.6; }
            if bold > 0.0 { cand.push((bold, m)); }
        }
        if cand.is_empty() { return None; }
        cand.sort_by(|a, b| b.0.partial_cmp(&a.0).unwrap());
        cand.truncate(if opening { 8 } else { 5 });
        let extra = (self.soft_ms * 2 / 5).max(5);
        self.hard_ms = self.start.elapsed().as_millis() + extra;
        let target = best_score - self.creative;
        let mut pool: Vec<(f64, Move, i32)> = vec![(2.0, best_mv, best_score)];
        for &(bold, m) in &cand {
            if !b.make(m, z) { continue; }
            let v = -self.negamax(b, z, w, depth - 1, -target, -target + 1, 1, true);
            b.unmake();
            if self.stop { break; }
            if v >= target { pool.push((bold, m, target)); }
        }
        if pool.len() == 1 { return None; }
        let total: f64 = pool.iter().map(|p| p.0).sum();
        let mut r = (self.rnd() % 1_000_000) as f64 / 1_000_000.0 * total;
        for &(wt, m, v) in &pool { if r < wt { return Some((m, v)); } r -= wt; }
        None
    }
}
