// Moteur d'échecs « apprenti » : protocole UCI.
mod board;
mod eval;
mod search;
mod learn;

use board::*;
use eval::*;
use search::*;
use std::io::{self, BufRead, Write};

fn style_weights(base: &Weights, audace: i32) -> Weights {
    let mut st = base.clone_w();
    let a = audace as f32 / 100.0;
    for i in 0..4 { st.w[KATT + i] = (base.w[KATT + i].max(0) as f32 * (1.0 + a) + 3.0 * a) as i32; st.w[MOB_MG + i] = (base.w[MOB_MG + i] as f32 * (1.0 + 0.3 * a)) as i32; }
    for r in 0..8 { st.w[PASS_MG + r] = (base.w[PASS_MG + r] as f32 * (1.0 + 0.5 * a)) as i32; }
    st
}

const START: &str = "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1";

fn main() {
    let z = Zobrist::new();
    let mut weights = Weights::load_str(include_str!("../../data/poids_g4.txt")).unwrap_or_else(Weights::initial);
    let mut audace: i32 = std::env::var("AUDACE").ok().and_then(|x| x.parse().ok()).unwrap_or(70);
    let mut base = weights.clone_w();
    weights = style_weights(&base, audace);
    if let Ok(p) = std::env::var("WEIGHTS") { if let Some(w) = Weights::load(&p) { weights = w; } }
    let mut board = Board::from_fen(START, &z).unwrap();
    let mut s = Searcher::new(64);
    s.contempt = audace / 4; s.creative = audace / 3;
    let stdin = io::stdin();
    for line in stdin.lock().lines() {
        let line = match line { Ok(l) => l, Err(_) => break };
        let t: Vec<&str> = line.split_whitespace().collect();
        if t.is_empty() { continue; }
        match t[0] {
            "uci" => { println!("id name Apprenti 0.1"); println!("id author chinowa et Claude"); println!("option name Weights type string default <empty>"); println!("option name Audace type spin default 70 min 0 max 100"); println!("uciok"); }
            "isready" => println!("readyok"),
            "ucinewgame" => { s.clear(); }
            "setoption" => {
                // setoption name Weights value chemin
                if let (Some(n), Some(v)) = (t.iter().position(|&x| x == "name"), t.iter().position(|&x| x == "value")) {
                    if t.get(n + 1) == Some(&"Weights") && v + 1 < t.len() { if let Some(w) = Weights::load(t[v + 1]) { base = w; weights = style_weights(&base, audace); } }
                    if t.get(n + 1) == Some(&"Audace") && v + 1 < t.len() {
                        audace = t[v + 1].parse().unwrap_or(0).max(0).min(100);
                        weights = style_weights(&base, audace);
                        s.contempt = audace / 4; s.creative = audace / 3;
                    }
                }
            }
            "position" => {
                let mut i = 1;
                if t.get(1) == Some(&"startpos") { board = Board::from_fen(START, &z).unwrap(); i = 2; }
                else if t.get(1) == Some(&"fen") {
                    let end = t.iter().position(|&x| x == "moves").unwrap_or(t.len());
                    let fen = t[2..end].join(" ");
                    if let Some(b) = Board::from_fen(&fen, &z) { board = b; }
                    i = end;
                }
                if t.get(i) == Some(&"moves") {
                    for mv in &t[i + 1..] {
                        if let Some(m) = board.parse_move(mv, &z) { board.make(m, &z); }
                    }
                }
            }
            "go" => {
                let get = |k: &str| t.iter().position(|&x| x == k).and_then(|i| t.get(i + 1)).and_then(|v| v.parse::<i64>().ok());
                s.max_depth = 64; s.node_limit = u64::MAX;
                let (mytime, myinc) = if board.side == WHITE { (get("wtime"), get("winc")) } else { (get("btime"), get("binc")) };
                if let Some(mt) = get("movetime") { s.soft_ms = mt as u128; s.hard_ms = mt as u128; }
                else if let Some(tm) = mytime {
                    let inc = myinc.unwrap_or(0);
                    let alloc = (tm / 30 + inc * 3 / 4).max(10);
                    s.soft_ms = (alloc * 6 / 10) as u128;
                    s.hard_ms = (alloc * 2).min(tm / 3).max(10) as u128;
                } else { s.soft_ms = u128::MAX; s.hard_ms = u128::MAX; }
                if let Some(d) = get("depth") { s.max_depth = d as i32; }
                if let Some(n) = get("nodes") { s.node_limit = n as u64; }
                let (m, _) = s.think(&mut board, &z, &weights);
                println!("bestmove {}", move_str(m));
            }
            "perft" => {
                let d: u32 = t.get(1).and_then(|x| x.parse().ok()).unwrap_or(1);
                let st = std::time::Instant::now();
                let n = board.perft(d, &z);
                println!("perft {} = {} ({} ms)", d, n, st.elapsed().as_millis());
            }
            "selfplay" => {
                // selfplay N NOEUDS GRAINE FICHIER
                let n: usize = t.get(1).and_then(|x| x.parse().ok()).unwrap_or(10);
                let nodes: u64 = t.get(2).and_then(|x| x.parse().ok()).unwrap_or(5000);
                let seed: u64 = t.get(3).and_then(|x| x.parse().ok()).unwrap_or(1);
                let out = t.get(4).copied().unwrap_or("selfplay.txt");
                learn::selfplay(n, nodes, seed, &base, &z, out);
                println!("selfplay fini");
            }
            "tune" => {
                // tune EPOQUES SORTIE FICHIER1 FICHIER2 ...
                let ep: usize = t.get(1).and_then(|x| x.parse().ok()).unwrap_or(200);
                let out = t.get(2).copied().unwrap_or("poids.txt");
                let files: Vec<String> = t[3..].iter().map(|x| x.to_string()).collect();
                learn::tune(&files, &base, &z, ep, out);
                println!("tune fini");
            }
            "eval" => println!("eval {}", evaluate(&board, &weights)),
            "style" => println!("audace {} creatif {}", audace, s.last_creative),
            "quit" => break,
            _ => {}
        }
        io::stdout().flush().unwrap();
    }
}
