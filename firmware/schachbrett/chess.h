// Kompakte Schach-Logik: Zuggenerator, FEN, UCI, Besetzungs-Vergleich.
// Feldindex: 0 = a1, 1 = b1 ... 7 = h1, 8 = a2 ... 63 = h8
#pragma once
#include <stdint.h>
#include <string.h>
#include <stdlib.h>

namespace chess {

struct Move {
  uint8_t from, to;
  char promo;  // 0 oder 'q','r','b','n'
};

struct Position {
  char sq[64];         // ' ' = leer, Grossbuchstabe = Weiss, klein = Schwarz
  bool whiteToMove;
  uint8_t castle;      // 1 = K, 2 = Q, 4 = k, 8 = q
  int8_t ep;           // En-passant-Zielfeld oder -1
};

inline bool isWhitePiece(char c) { return c >= 'A' && c <= 'Z'; }
inline bool isBlackPiece(char c) { return c >= 'a' && c <= 'z'; }
inline char lower(char c) { return (c >= 'A' && c <= 'Z') ? c + 32 : c; }
inline char upper(char c) { return (c >= 'a' && c <= 'z') ? c - 32 : c; }

inline void setStart(Position& p) {
  const char* back = "RNBQKBNR";
  for (int i = 0; i < 64; i++) p.sq[i] = ' ';
  for (int f = 0; f < 8; f++) {
    p.sq[f] = back[f];
    p.sq[8 + f] = 'P';
    p.sq[48 + f] = 'p';
    p.sq[56 + f] = lower(back[f]);
  }
  p.whiteToMove = true;
  p.castle = 15;
  p.ep = -1;
}

// FEN lesen. Gibt false bei Fehler.
inline bool fromFen(Position& p, const char* fen) {
  for (int i = 0; i < 64; i++) p.sq[i] = ' ';
  int rank = 7, file = 0;
  const char* c = fen;
  for (; *c && *c != ' '; c++) {
    if (*c == '/') { rank--; file = 0; }
    else if (*c >= '1' && *c <= '8') file += *c - '0';
    else {
      if (rank < 0 || file > 7) return false;
      p.sq[rank * 8 + file] = *c;
      file++;
    }
  }
  if (rank != 0) return false;
  if (*c == ' ') c++;
  p.whiteToMove = (*c != 'b');
  while (*c && *c != ' ') c++;
  if (*c == ' ') c++;
  p.castle = 0;
  for (; *c && *c != ' '; c++) {
    if (*c == 'K') p.castle |= 1;
    else if (*c == 'Q') p.castle |= 2;
    else if (*c == 'k') p.castle |= 4;
    else if (*c == 'q') p.castle |= 8;
  }
  if (*c == ' ') c++;
  p.ep = -1;
  if (*c >= 'a' && *c <= 'h' && c[1] >= '1' && c[1] <= '8')
    p.ep = (c[1] - '1') * 8 + (c[0] - 'a');
  return true;
}

inline bool attacked(const Position& p, int s, bool byWhite) {
  int f = s & 7, r = s >> 3;
  int pr = byWhite ? r - 1 : r + 1;
  if (pr >= 0 && pr < 8) {
    for (int df = -1; df <= 1; df += 2) {
      int pf = f + df;
      if (pf >= 0 && pf < 8 && p.sq[pr * 8 + pf] == (byWhite ? 'P' : 'p')) return true;
    }
  }
  static const int8_t kn[8][2] = {{1,2},{2,1},{2,-1},{1,-2},{-1,-2},{-2,-1},{-2,1},{-1,2}};
  for (int i = 0; i < 8; i++) {
    int nf = f + kn[i][0], nr = r + kn[i][1];
    if (nf < 0 || nf > 7 || nr < 0 || nr > 7) continue;
    if (p.sq[nr * 8 + nf] == (byWhite ? 'N' : 'n')) return true;
  }
  static const int8_t dir[8][2] = {{1,0},{-1,0},{0,1},{0,-1},{1,1},{1,-1},{-1,1},{-1,-1}};
  for (int i = 0; i < 8; i++) {
    int nf = f + dir[i][0], nr = r + dir[i][1];
    if (nf >= 0 && nf < 8 && nr >= 0 && nr < 8 && p.sq[nr * 8 + nf] == (byWhite ? 'K' : 'k')) return true;
    bool diag = i >= 4;
    while (nf >= 0 && nf < 8 && nr >= 0 && nr < 8) {
      char c = p.sq[nr * 8 + nf];
      if (c != ' ') {
        char cl = byWhite ? upper(c) : lower(c);
        if (c == cl) {  // Figur der angreifenden Farbe
          char t = upper(c);
          if (t == 'Q' || (diag ? t == 'B' : t == 'R')) return true;
        }
        break;
      }
      nf += dir[i][0];
      nr += dir[i][1];
    }
  }
  return false;
}

inline int kingSquare(const Position& p, bool white) {
  char k = white ? 'K' : 'k';
  for (int i = 0; i < 64; i++) if (p.sq[i] == k) return i;
  return -1;
}

inline Position apply(const Position& p, const Move& m) {
  Position n = p;
  char pc = n.sq[m.from];
  bool white = isWhitePiece(pc);
  char target = n.sq[m.to];
  n.sq[m.from] = ' ';
  if ((pc == 'P' || pc == 'p') && target == ' ' && (m.from & 7) != (m.to & 7))
    n.sq[(m.from & ~7) | (m.to & 7)] = ' ';  // en passant
  n.sq[m.to] = m.promo ? (white ? upper(m.promo) : lower(m.promo)) : pc;
  if ((pc == 'K' || pc == 'k') && abs((m.to & 7) - (m.from & 7)) == 2) {
    int r = m.from & ~7;
    if ((m.to & 7) == 6) { n.sq[r + 5] = n.sq[r + 7]; n.sq[r + 7] = ' '; }
    else { n.sq[r + 3] = n.sq[r]; n.sq[r] = ' '; }
  }
  if (pc == 'K') n.castle &= ~3;
  if (pc == 'k') n.castle &= ~12;
  int t[2] = {m.from, m.to};
  for (int i = 0; i < 2; i++) {
    if (t[i] == 0) n.castle &= ~2;
    else if (t[i] == 7) n.castle &= ~1;
    else if (t[i] == 56) n.castle &= ~8;
    else if (t[i] == 63) n.castle &= ~4;
  }
  n.ep = -1;
  if (pc == 'P' && m.to - m.from == 16) n.ep = m.from + 8;
  if (pc == 'p' && m.from - m.to == 16) n.ep = m.from - 8;
  n.whiteToMove = !p.whiteToMove;
  return n;
}

inline int genPseudo(const Position& p, Move* out) {
  int n = 0;
  bool w = p.whiteToMove;
  auto add = [&](int a, int b, char promo = 0) { out[n++] = Move{(uint8_t)a, (uint8_t)b, promo}; };
  for (int s = 0; s < 64; s++) {
    char c = p.sq[s];
    if (c == ' ' || isWhitePiece(c) != w) continue;
    int f = s & 7, r = s >> 3;
    char t = upper(c);
    if (t == 'P') {
      int d = w ? 1 : -1, startRank = w ? 1 : 6, lastRank = w ? 7 : 0;
      int nr = r + d;
      if (nr < 0 || nr > 7) continue;
      if (p.sq[nr * 8 + f] == ' ') {
        if (nr == lastRank) { add(s, nr * 8 + f, 'q'); add(s, nr * 8 + f, 'r'); add(s, nr * 8 + f, 'b'); add(s, nr * 8 + f, 'n'); }
        else {
          add(s, nr * 8 + f);
          if (r == startRank && p.sq[(r + 2 * d) * 8 + f] == ' ') add(s, (r + 2 * d) * 8 + f);
        }
      }
      for (int df = -1; df <= 1; df += 2) {
        int nf = f + df;
        if (nf < 0 || nf > 7) continue;
        int to = nr * 8 + nf;
        char tc = p.sq[to];
        bool cap = (tc != ' ' && isWhitePiece(tc) != w) || (to == p.ep && tc == ' ');
        if (!cap) continue;
        if (nr == lastRank) { add(s, to, 'q'); add(s, to, 'r'); add(s, to, 'b'); add(s, to, 'n'); }
        else add(s, to);
      }
    } else if (t == 'N' || t == 'K') {
      static const int8_t kn[8][2] = {{1,2},{2,1},{2,-1},{1,-2},{-1,-2},{-2,-1},{-2,1},{-1,2}};
      static const int8_t kg[8][2] = {{1,0},{1,1},{0,1},{-1,1},{-1,0},{-1,-1},{0,-1},{1,-1}};
      for (int i = 0; i < 8; i++) {
        int nf = f + (t == 'N' ? kn[i][0] : kg[i][0]);
        int nr = r + (t == 'N' ? kn[i][1] : kg[i][1]);
        if (nf < 0 || nf > 7 || nr < 0 || nr > 7) continue;
        char tc = p.sq[nr * 8 + nf];
        if (tc == ' ' || isWhitePiece(tc) != w) add(s, nr * 8 + nf);
      }
      if (t == 'K') {
        if (w && s == 4) {
          if ((p.castle & 1) && p.sq[5] == ' ' && p.sq[6] == ' ' && p.sq[7] == 'R' &&
              !attacked(p, 4, false) && !attacked(p, 5, false)) add(4, 6);
          if ((p.castle & 2) && p.sq[3] == ' ' && p.sq[2] == ' ' && p.sq[1] == ' ' && p.sq[0] == 'R' &&
              !attacked(p, 4, false) && !attacked(p, 3, false)) add(4, 2);
        }
        if (!w && s == 60) {
          if ((p.castle & 4) && p.sq[61] == ' ' && p.sq[62] == ' ' && p.sq[63] == 'r' &&
              !attacked(p, 60, true) && !attacked(p, 61, true)) add(60, 62);
          if ((p.castle & 8) && p.sq[59] == ' ' && p.sq[58] == ' ' && p.sq[57] == ' ' && p.sq[56] == 'r' &&
              !attacked(p, 60, true) && !attacked(p, 59, true)) add(60, 58);
        }
      }
    } else {
      static const int8_t dir[8][2] = {{1,0},{-1,0},{0,1},{0,-1},{1,1},{1,-1},{-1,1},{-1,-1}};
      int from = (t == 'B') ? 4 : 0, to = (t == 'R') ? 4 : 8;
      for (int i = from; i < to; i++) {
        int nf = f + dir[i][0], nr = r + dir[i][1];
        while (nf >= 0 && nf < 8 && nr >= 0 && nr < 8) {
          char tc = p.sq[nr * 8 + nf];
          if (tc == ' ') add(s, nr * 8 + nf);
          else { if (isWhitePiece(tc) != w) add(s, nr * 8 + nf); break; }
          nf += dir[i][0];
          nr += dir[i][1];
        }
      }
    }
  }
  return n;
}

// Alle legalen Zuege. out muss Platz fuer 256 Eintraege haben.
inline int genLegal(const Position& p, Move* out) {
  Move tmp[256];
  int n = genPseudo(p, tmp), k = 0;
  for (int i = 0; i < n; i++) {
    Position q = apply(p, tmp[i]);
    int ks = kingSquare(q, p.whiteToMove);
    if (ks >= 0 && attacked(q, ks, !p.whiteToMove)) continue;
    out[k++] = tmp[i];
  }
  return k;
}

inline bool inCheck(const Position& p) {
  int ks = kingSquare(p, p.whiteToMove);
  return ks >= 0 && attacked(p, ks, !p.whiteToMove);
}

inline uint64_t occupancy(const Position& p) {
  uint64_t o = 0;
  for (int i = 0; i < 64; i++) if (p.sq[i] != ' ') o |= (1ULL << i);
  return o;
}

inline bool parseUci(const char* s, Move& m) {
  if (!s || strlen(s) < 4) return false;
  if (s[0] < 'a' || s[0] > 'h' || s[2] < 'a' || s[2] > 'h') return false;
  if (s[1] < '1' || s[1] > '8' || s[3] < '1' || s[3] > '8') return false;
  m.from = (s[1] - '1') * 8 + (s[0] - 'a');
  m.to = (s[3] - '1') * 8 + (s[2] - 'a');
  m.promo = (strlen(s) >= 5 && s[4] >= 'a' && s[4] <= 'z') ? s[4] : 0;
  return true;
}

inline void toUci(const Move& m, char* out) {  // out: mind. 6 Zeichen
  out[0] = 'a' + (m.from & 7); out[1] = '1' + (m.from >> 3);
  out[2] = 'a' + (m.to & 7);   out[3] = '1' + (m.to >> 3);
  if (m.promo) { out[4] = m.promo; out[5] = 0; } else out[4] = 0;
}

// Wendet einen UCI-Zug an, wenn er legal ist.
inline bool playUci(Position& p, const char* uci) {
  Move m;
  if (!parseUci(uci, m)) return false;
  Move list[256];
  int n = genLegal(p, list);
  for (int i = 0; i < n; i++) {
    if (list[i].from == m.from && list[i].to == m.to && list[i].promo == m.promo) {
      p = apply(p, list[i]);
      return true;
    }
  }
  return false;
}

// Findet den legalen Zug, der genau die gemessene Belegung ergibt.
// Bei Umwandlung gewinnt die Dame (steht in der Liste zuerst).
inline bool matchOccupancy(const Position& p, uint64_t occ, Move& found) {
  Move list[256];
  int n = genLegal(p, list);
  for (int i = 0; i < n; i++) {
    if (occupancy(apply(p, list[i])) == occ) { found = list[i]; return true; }
  }
  return false;
}

// Wie matchOccupancy, beachtet aber, welche Felder zwischendurch leer waren (lifted).
// Beim Schlagen bleibt das Zielfeld am Ende besetzt: nur wenn es kurz leer war, ist der Zug eindeutig.
// sure = false: passt nur zur Belegung (z. B. Figur erst angehoben) und darf nicht automatisch raus.
inline bool matchMove(const Position& p, uint64_t occ, uint64_t lifted, Move& found, bool& sure) {
  Move list[256];
  int n = genLegal(p, list);
  bool any = false;
  sure = false;
  for (int i = 0; i < n; i++) {
    if (occupancy(apply(p, list[i])) != occ) continue;
    bool capture = p.sq[list[i].to] != ' ';
    if (!capture || ((lifted >> list[i].to) & 1)) { found = list[i]; sure = true; return true; }
    if (!any) { found = list[i]; any = true; }
  }
  return any;
}

}  // namespace chess
