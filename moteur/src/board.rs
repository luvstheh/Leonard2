// Plateau 0x88 : les cases valides vérifient (sq & 0x88) == 0.
// Pièce = type (1..6 : P N B R Q K) | couleur (0 = blanc, 8 = noir).

pub const EMPTY: u8 = 0;
pub const PAWN: u8 = 1;
pub const KNIGHT: u8 = 2;
pub const BISHOP: u8 = 3;
pub const ROOK: u8 = 4;
pub const QUEEN: u8 = 5;
pub const KING: u8 = 6;
pub const WHITE: u8 = 0;
pub const BLACK: u8 = 8;

pub const KNIGHT_D: [i32; 8] = [33, 31, 18, 14, -33, -31, -18, -14];
pub const KING_D: [i32; 8] = [1, -1, 16, -16, 17, 15, -17, -15];
pub const BISHOP_D: [i32; 4] = [17, 15, -17, -15];
pub const ROOK_D: [i32; 4] = [1, -1, 16, -16];

#[inline]
pub fn ptype(p: u8) -> u8 { p & 7 }
#[inline]
pub fn pcolor(p: u8) -> u8 { p & 8 }
#[inline]
pub fn on_board(sq: i32) -> bool { sq >= 0 && sq < 128 && (sq & 0x88) == 0 }
#[inline]
pub fn sq64(sq: usize) -> usize { (sq >> 4) * 8 + (sq & 7) }

// Coup compacté : from(7) | to(7) | promo(3) | flags(4)
pub type Move = u32;
pub const F_CAPTURE: u32 = 1;
pub const F_EP: u32 = 2;
pub const F_CASTLE: u32 = 4;
pub const F_DOUBLE: u32 = 8;
#[inline]
pub fn mk(from: usize, to: usize, promo: u8, flags: u32) -> Move {
    (from as u32) | ((to as u32) << 7) | ((promo as u32) << 14) | (flags << 17)
}
#[inline]
pub fn mfrom(m: Move) -> usize { (m & 127) as usize }
#[inline]
pub fn mto(m: Move) -> usize { ((m >> 7) & 127) as usize }
#[inline]
pub fn mpromo(m: Move) -> u8 { ((m >> 14) & 7) as u8 }
#[inline]
pub fn mflags(m: Move) -> u32 { m >> 17 }

pub fn sq_name(sq: usize) -> String {
    let f = (b'a' + (sq & 7) as u8) as char;
    let r = (b'1' + (sq >> 4) as u8) as char;
    format!("{}{}", f, r)
}
pub fn move_str(m: Move) -> String {
    let mut s = format!("{}{}", sq_name(mfrom(m)), sq_name(mto(m)));
    match mpromo(m) {
        KNIGHT => s.push('n'),
        BISHOP => s.push('b'),
        ROOK => s.push('r'),
        QUEEN => s.push('q'),
        _ => {}
    }
    s
}

struct Rng(u64);
impl Rng {
    fn next(&mut self) -> u64 {
        self.0 ^= self.0 << 13;
        self.0 ^= self.0 >> 7;
        self.0 ^= self.0 << 17;
        self.0
    }
}

pub struct Zobrist {
    pub piece: [[u64; 128]; 16],
    pub side: u64,
    pub castle: [u64; 16],
    pub ep: [u64; 8],
}
impl Zobrist {
    pub fn new() -> Zobrist {
        let mut r = Rng(0x9E3779B97F4A7C15);
        let mut z = Zobrist { piece: [[0; 128]; 16], side: 0, castle: [0; 16], ep: [0; 8] };
        for p in 0..16 { for s in 0..128 { z.piece[p][s] = r.next(); } }
        z.side = r.next();
        for c in 0..16 { z.castle[c] = r.next(); }
        for e in 0..8 { z.ep[e] = r.next(); }
        z
    }
}

#[derive(Clone, Copy)]
pub struct Undo {
    pub mv: Move,
    pub captured: u8,
    pub castle: u8,
    pub ep: i32,
    pub half: u32,
    pub hash: u64,
}

#[derive(Clone)]
pub struct Board {
    pub sq: [u8; 128],
    pub side: u8, // WHITE ou BLACK
    pub castle: u8, // 1 = K blanc, 2 = Q blanc, 4 = k noir, 8 = q noir
    pub ep: i32,
    pub half: u32,
    pub full: u32,
    pub king: [usize; 2],
    pub hash: u64,
    pub hist: Vec<Undo>,
}

// Droits de roque perdus quand une case est touchée
fn castle_mask(sq: usize) -> u8 {
    match sq {
        0x00 => !2, // a1
        0x07 => !1, // h1
        0x04 => !3, // e1
        0x70 => !8, // a8
        0x77 => !4, // h8
        0x74 => !12, // e8
        _ => 0xFF,
    }
}

impl Board {
    pub fn from_fen(fen: &str, z: &Zobrist) -> Option<Board> {
        let parts: Vec<&str> = fen.split_whitespace().collect();
        if parts.len() < 4 { return None; }
        let mut b = Board { sq: [EMPTY; 128], side: WHITE, castle: 0, ep: -1, half: 0, full: 1, king: [0; 2], hash: 0, hist: Vec::with_capacity(512) };
        let mut rank: i32 = 7;
        let mut file: i32 = 0;
        for c in parts[0].chars() {
            match c {
                '/' => { rank -= 1; file = 0; }
                '1'..='8' => file += c as i32 - '0' as i32,
                _ => {
                    let color = if c.is_ascii_uppercase() { WHITE } else { BLACK };
                    let t = match c.to_ascii_lowercase() { 'p' => PAWN, 'n' => KNIGHT, 'b' => BISHOP, 'r' => ROOK, 'q' => QUEEN, 'k' => KING, _ => return None };
                    if rank < 0 || file > 7 { return None; }
                    let s = (rank * 16 + file) as usize;
                    b.sq[s] = t | color;
                    if t == KING { b.king[(color >> 3) as usize] = s; }
                    file += 1;
                }
            }
        }
        b.side = if parts[1] == "b" { BLACK } else { WHITE };
        for c in parts[2].chars() {
            match c { 'K' => b.castle |= 1, 'Q' => b.castle |= 2, 'k' => b.castle |= 4, 'q' => b.castle |= 8, _ => {} }
        }
        if parts[3] != "-" {
            let bs = parts[3].as_bytes();
            if bs.len() == 2 { b.ep = ((bs[1] - b'1') as i32) * 16 + (bs[0] - b'a') as i32; }
        }
        if parts.len() > 4 { b.half = parts[4].parse().unwrap_or(0); }
        if parts.len() > 5 { b.full = parts[5].parse().unwrap_or(1); }
        b.hash = b.compute_hash(z);
        Some(b)
    }

    pub fn compute_hash(&self, z: &Zobrist) -> u64 {
        let mut h = 0u64;
        for s in 0..128 { if on_board(s as i32) && self.sq[s] != EMPTY { h ^= z.piece[self.sq[s] as usize][s]; } }
        if self.side == BLACK { h ^= z.side; }
        h ^= z.castle[self.castle as usize];
        if self.ep >= 0 { h ^= z.ep[(self.ep & 7) as usize]; }
        h
    }

    pub fn attacked(&self, s: usize, by: u8) -> bool {
        let s = s as i32;
        // pions
        let (d1, d2) = if by == WHITE { (-15, -17) } else { (15, 17) };
        for d in [d1, d2] {
            let t = s + d;
            if on_board(t) && self.sq[t as usize] == PAWN | by { return true; }
        }
        for d in KNIGHT_D { let t = s + d; if on_board(t) && self.sq[t as usize] == KNIGHT | by { return true; } }
        for d in KING_D { let t = s + d; if on_board(t) && self.sq[t as usize] == KING | by { return true; } }
        for d in BISHOP_D {
            let mut t = s + d;
            while on_board(t) {
                let p = self.sq[t as usize];
                if p != EMPTY { if p == BISHOP | by || p == QUEEN | by { return true; } break; }
                t += d;
            }
        }
        for d in ROOK_D {
            let mut t = s + d;
            while on_board(t) {
                let p = self.sq[t as usize];
                if p != EMPTY { if p == ROOK | by || p == QUEEN | by { return true; } break; }
                t += d;
            }
        }
        false
    }

    pub fn in_check(&self, color: u8) -> bool {
        self.attacked(self.king[(color >> 3) as usize], color ^ 8)
    }

    // Coups pseudo-légaux (on vérifie l'échec après avoir joué)
    pub fn generate(&self, out: &mut Vec<Move>, captures_only: bool) {
        let us = self.side;
        let them = us ^ 8;
        for s in 0..128usize {
            if s & 0x88 != 0 { continue; }
            let p = self.sq[s];
            if p == EMPTY || pcolor(p) != us { continue; }
            match ptype(p) {
                PAWN => {
                    let fwd: i32 = if us == WHITE { 16 } else { -16 };
                    let start_rank = if us == WHITE { 1 } else { 6 };
                    let promo_rank = if us == WHITE { 7 } else { 0 };
                    let t = s as i32 + fwd;
                    if on_board(t) && self.sq[t as usize] == EMPTY {
                        if (t >> 4) == promo_rank {
                            for pr in [QUEEN, ROOK, BISHOP, KNIGHT] { out.push(mk(s, t as usize, pr, 0)); }
                        } else if !captures_only {
                            out.push(mk(s, t as usize, 0, 0));
                            let t2 = t + fwd;
                            if (s >> 4) as i32 == start_rank && self.sq[t2 as usize] == EMPTY {
                                out.push(mk(s, t2 as usize, 0, F_DOUBLE));
                            }
                        }
                    }
                    for dc in [-1, 1] {
                        let t = s as i32 + fwd + dc;
                        if !on_board(t) { continue; }
                        let q = self.sq[t as usize];
                        if q != EMPTY && pcolor(q) == them {
                            if (t >> 4) == promo_rank {
                                for pr in [QUEEN, ROOK, BISHOP, KNIGHT] { out.push(mk(s, t as usize, pr, F_CAPTURE)); }
                            } else { out.push(mk(s, t as usize, 0, F_CAPTURE)); }
                        } else if t == self.ep {
                            out.push(mk(s, t as usize, 0, F_CAPTURE | F_EP));
                        }
                    }
                }
                KNIGHT | KING => {
                    let ds: &[i32] = if ptype(p) == KNIGHT { &KNIGHT_D } else { &KING_D };
                    for &d in ds {
                        let t = s as i32 + d;
                        if !on_board(t) { continue; }
                        let q = self.sq[t as usize];
                        if q == EMPTY { if !captures_only { out.push(mk(s, t as usize, 0, 0)); } }
                        else if pcolor(q) == them { out.push(mk(s, t as usize, 0, F_CAPTURE)); }
                    }
                    if ptype(p) == KING && !captures_only { self.gen_castles(s, out); }
                }
                _ => {
                    let t0 = ptype(p);
                    let mut dirs: Vec<i32> = Vec::with_capacity(8);
                    if t0 == BISHOP || t0 == QUEEN { dirs.extend_from_slice(&BISHOP_D); }
                    if t0 == ROOK || t0 == QUEEN { dirs.extend_from_slice(&ROOK_D); }
                    for d in dirs {
                        let mut t = s as i32 + d;
                        while on_board(t) {
                            let q = self.sq[t as usize];
                            if q == EMPTY { if !captures_only { out.push(mk(s, t as usize, 0, 0)); } }
                            else { if pcolor(q) == them { out.push(mk(s, t as usize, 0, F_CAPTURE)); } break; }
                            t += d;
                        }
                    }
                }
            }
        }
    }

    fn gen_castles(&self, s: usize, out: &mut Vec<Move>) {
        let us = self.side;
        let them = us ^ 8;
        if us == WHITE && s == 0x04 {
            if self.castle & 1 != 0 && self.sq[0x05] == EMPTY && self.sq[0x06] == EMPTY && self.sq[0x07] == ROOK | WHITE
                && !self.attacked(0x04, them) && !self.attacked(0x05, them) && !self.attacked(0x06, them) {
                out.push(mk(0x04, 0x06, 0, F_CASTLE));
            }
            if self.castle & 2 != 0 && self.sq[0x03] == EMPTY && self.sq[0x02] == EMPTY && self.sq[0x01] == EMPTY && self.sq[0x00] == ROOK | WHITE
                && !self.attacked(0x04, them) && !self.attacked(0x03, them) && !self.attacked(0x02, them) {
                out.push(mk(0x04, 0x02, 0, F_CASTLE));
            }
        } else if us == BLACK && s == 0x74 {
            if self.castle & 4 != 0 && self.sq[0x75] == EMPTY && self.sq[0x76] == EMPTY && self.sq[0x77] == ROOK | BLACK
                && !self.attacked(0x74, them) && !self.attacked(0x75, them) && !self.attacked(0x76, them) {
                out.push(mk(0x74, 0x76, 0, F_CASTLE));
            }
            if self.castle & 8 != 0 && self.sq[0x73] == EMPTY && self.sq[0x72] == EMPTY && self.sq[0x71] == EMPTY && self.sq[0x70] == ROOK | BLACK
                && !self.attacked(0x74, them) && !self.attacked(0x73, them) && !self.attacked(0x72, them) {
                out.push(mk(0x74, 0x72, 0, F_CASTLE));
            }
        }
    }

    // Joue un coup ; renvoie false (et annule) s'il laisse le roi en échec.
    pub fn make(&mut self, m: Move, z: &Zobrist) -> bool {
        let from = mfrom(m);
        let to = mto(m);
        let fl = mflags(m);
        let p = self.sq[from];
        let us = self.side;
        let mut captured = self.sq[to];
        let mut cap_sq = to;
        if fl & F_EP != 0 {
            cap_sq = if us == WHITE { to - 16 } else { to + 16 };
            captured = self.sq[cap_sq];
        }
        self.hist.push(Undo { mv: m, captured, castle: self.castle, ep: self.ep, half: self.half, hash: self.hash });
        let mut h = self.hash;
        if captured != EMPTY { h ^= z.piece[captured as usize][cap_sq]; self.sq[cap_sq] = EMPTY; }
        h ^= z.piece[p as usize][from];
        self.sq[from] = EMPTY;
        let placed = if mpromo(m) != 0 { mpromo(m) | us } else { p };
        self.sq[to] = placed;
        h ^= z.piece[placed as usize][to];
        if ptype(p) == KING {
            self.king[(us >> 3) as usize] = to;
            if fl & F_CASTLE != 0 {
                let (rf, rt) = match to { 0x06 => (0x07, 0x05), 0x02 => (0x00, 0x03), 0x76 => (0x77, 0x75), _ => (0x70, 0x73) };
                let r = self.sq[rf];
                self.sq[rf] = EMPTY; self.sq[rt] = r;
                h ^= z.piece[r as usize][rf] ^ z.piece[r as usize][rt];
            }
        }
        if self.ep >= 0 { h ^= z.ep[(self.ep & 7) as usize]; }
        self.ep = -1;
        if fl & F_DOUBLE != 0 {
            self.ep = if us == WHITE { from as i32 + 16 } else { from as i32 - 16 };
            h ^= z.ep[(self.ep & 7) as usize];
        }
        h ^= z.castle[self.castle as usize];
        self.castle &= castle_mask(from) & castle_mask(to);
        h ^= z.castle[self.castle as usize];
        self.half = if ptype(p) == PAWN || captured != EMPTY { 0 } else { self.half + 1 };
        if us == BLACK { self.full += 1; }
        self.side ^= 8;
        h ^= z.side;
        self.hash = h;
        if self.in_check(us) { self.unmake(); return false; }
        true
    }

    pub fn unmake(&mut self) {
        let u = self.hist.pop().unwrap();
        let m = u.mv;
        let from = mfrom(m);
        let to = mto(m);
        let fl = mflags(m);
        self.side ^= 8;
        let us = self.side;
        if us == BLACK { self.full -= 1; }
        let moved = self.sq[to];
        let orig = if mpromo(m) != 0 { PAWN | us } else { moved };
        self.sq[from] = orig;
        self.sq[to] = EMPTY;
        if fl & F_EP != 0 {
            let cs = if us == WHITE { to - 16 } else { to + 16 };
            self.sq[cs] = u.captured;
        } else {
            self.sq[to] = u.captured;
        }
        if ptype(orig) == KING {
            self.king[(us >> 3) as usize] = from;
            if fl & F_CASTLE != 0 {
                let (rf, rt) = match to { 0x06 => (0x07, 0x05), 0x02 => (0x00, 0x03), 0x76 => (0x77, 0x75), _ => (0x70, 0x73) };
                let r = self.sq[rt];
                self.sq[rt] = EMPTY; self.sq[rf] = r;
            }
        }
        self.castle = u.castle;
        self.ep = u.ep;
        self.half = u.half;
        self.hash = u.hash;
    }

    pub fn make_null(&mut self, z: &Zobrist) {
        self.hist.push(Undo { mv: 0, captured: EMPTY, castle: self.castle, ep: self.ep, half: self.half, hash: self.hash });
        let mut h = self.hash;
        if self.ep >= 0 { h ^= z.ep[(self.ep & 7) as usize]; }
        self.ep = -1;
        self.side ^= 8;
        h ^= z.side;
        self.hash = h;
        self.half += 1;
    }
    pub fn unmake_null(&mut self) {
        let u = self.hist.pop().unwrap();
        self.side ^= 8;
        self.ep = u.ep;
        self.half = u.half;
        self.hash = u.hash;
    }

    pub fn is_repetition(&self) -> bool {
        let n = self.hist.len();
        let lim = (self.half as usize).min(n);
        let mut i = 2;
        while i <= lim {
            if self.hist[n - i].hash == self.hash { return true; }
            i += 2;
        }
        false
    }

    pub fn parse_move(&mut self, s: &str, z: &Zobrist) -> Option<Move> {
        let mut v = Vec::new();
        self.generate(&mut v, false);
        for m in v {
            if move_str(m) == s {
                if self.make(m, z) { self.unmake(); return Some(m); }
            }
        }
        None
    }

    pub fn perft(&mut self, depth: u32, z: &Zobrist) -> u64 {
        if depth == 0 { return 1; }
        let mut v = Vec::with_capacity(64);
        self.generate(&mut v, false);
        let mut n = 0;
        for m in v {
            if self.make(m, z) { n += self.perft(depth - 1, z); self.unmake(); }
        }
        n
    }
}
