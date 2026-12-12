(() => {
  const PIECE_SVGS = {
    wp: `<g fill="#f3f6fa" stroke="#18212b" stroke-width="1.8" stroke-linecap="round" stroke-linejoin="round"><path d="M22.5 9c-2.21 0-4 1.79-4 4 0 .89.29 1.71.78 2.38C17.33 16.5 16 18.59 16 21c0 2.03.94 3.84 2.41 5.03-3 1.06-7.41 5.55-7.41 13.47h23c0-7.92-4.41-12.41-7.41-13.47 1.47-1.19 2.41-3 2.41-5.03 0-2.41-1.33-4.5-3.28-5.62.49-.67.78-1.49.78-2.38 0-2.21-1.79-4-4-4z"/></g>`,
    bp: `<g fill="#1c242e" stroke="#dbe5f0" stroke-width="1.4" stroke-linecap="round" stroke-linejoin="round"><path d="M22.5 9c-2.21 0-4 1.79-4 4 0 .89.29 1.71.78 2.38C17.33 16.5 16 18.59 16 21c0 2.03.94 3.84 2.41 5.03-3 1.06-7.41 5.55-7.41 13.47h23c0-7.92-4.41-12.41-7.41-13.47 1.47-1.19 2.41-3 2.41-5.03 0-2.41-1.33-4.5-3.28-5.62.49-.67.78-1.49.78-2.38 0-2.21-1.79-4-4-4z"/></g>`,
    wn: `<g fill="#f3f6fa" stroke="#18212b" stroke-width="1.7" stroke-linecap="round" stroke-linejoin="round"><path d="M22 10c10.5 1 16.5 8 16 29H15c0-9 10-6.5 8-21"/><path d="M24 18c.38 2.91-5.55 7.37-8 9-3 2-2.82 4.34-5 4-1.04-.94 1.41-3.04 0-3-1 0 .19 1.23-1 2-1 0-4.003 1-4-4 0-2 6-12 6-12s1.89-1.9 2-3.5c-.73-.994-.5-2-.5-3 1-1 3 2.5 3 2.5h2s.78-1.992 2.5-3c1 0 1 3 1 3"/><circle cx="15" cy="15.5" r="1" fill="#18212b"/></g>`,
    bn: `<g fill="#1c242e" stroke="#dbe5f0" stroke-width="1.4" stroke-linecap="round" stroke-linejoin="round"><path d="M22 10c10.5 1 16.5 8 16 29H15c0-9 10-6.5 8-21"/><path d="M24 18c.38 2.91-5.55 7.37-8 9-3 2-2.82 4.34-5 4-1.04-.94 1.41-3.04 0-3-1 0 .19 1.23-1 2-1 0-4.003 1-4-4 0-2 6-12 6-12s1.89-1.9 2-3.5c-.73-.994-.5-2-.5-3 1-1 3 2.5 3 2.5h2s.78-1.992 2.5-3c1 0 1 3 1 3"/><circle cx="15" cy="15.5" r="1" fill="#dbe5f0"/></g>`,
    wb: `<g fill="#f3f6fa" stroke="#18212b" stroke-width="1.7" stroke-linecap="round" stroke-linejoin="round"><path d="M9 36c3.39-.97 10.11.43 13.5-2 3.39 2.43 10.11 1.03 13.5 2 0 0 1.65.54 3 2-.68.97-1.65.99-3 .5-3.39-.97-10.11.46-13.5-1-3.39 1.46-10.11.03-13.5 1-1.354.49-2.323.47-3-.5 1.354-1.94 3-2 3-2z"/><path d="M15 32c2.5 2.5 12.5 2.5 15 0 .5-1.5 0-2 0-2 0-2.5-2.5-4-2.5-4 5.5-1.5 6-11.5-5-15.5-11 4-10.5 14-5 15.5 0 0-2.5 1.5-2.5 4 0 0-.5.5 0 2z"/><circle cx="22.5" cy="8" r="2.5"/><path d="M17.5 26h10M15 30h15M22.5 15.5v5M20 18h5"/></g>`,
    bb: `<g fill="#1c242e" stroke="#dbe5f0" stroke-width="1.4" stroke-linecap="round" stroke-linejoin="round"><path d="M9 36c3.39-.97 10.11.43 13.5-2 3.39 2.43 10.11 1.03 13.5 2 0 0 1.65.54 3 2-.68.97-1.65.99-3 .5-3.39-.97-10.11.46-13.5-1-3.39 1.46-10.11.03-13.5 1-1.354.49-2.323.47-3-.5 1.354-1.94 3-2 3-2z"/><path d="M15 32c2.5 2.5 12.5 2.5 15 0 .5-1.5 0-2 0-2 0-2.5-2.5-4-2.5-4 5.5-1.5 6-11.5-5-15.5-11 4-10.5 14-5 15.5 0 0-2.5 1.5-2.5 4 0 0-.5.5 0 2z"/><circle cx="22.5" cy="8" r="2.5"/><path d="M17.5 26h10M15 30h15M22.5 15.5v5M20 18h5"/></g>`,
    wr: `<g fill="#f3f6fa" stroke="#18212b" stroke-width="1.7" stroke-linecap="round" stroke-linejoin="round"><path d="M9 39h27v-3H9v3zM12 36v-4h21v4H12zM11 14V9h4v2h5V9h5v2h5V9h4v5"/><path d="M34 14l-3 3H14l-3-3"/><path d="M31 17v12.5H14V17"/><path d="M31 29.5l1.5 2.5h-20l1.5-2.5"/><path d="M11 14h23"/></g>`,
    br: `<g fill="#1c242e" stroke="#dbe5f0" stroke-width="1.4" stroke-linecap="round" stroke-linejoin="round"><path d="M9 39h27v-3H9v3zM12 36v-4h21v4H12zM11 14V9h4v2h5V9h5v2h5V9h4v5"/><path d="M34 14l-3 3H14l-3-3"/><path d="M31 17v12.5H14V17"/><path d="M31 29.5l1.5 2.5h-20l1.5-2.5"/><path d="M11 14h23"/></g>`,
    wq: `<g fill="#f3f6fa" stroke="#18212b" stroke-width="1.7" stroke-linecap="round" stroke-linejoin="round"><circle cx="6" cy="12" r="2.2"/><circle cx="14" cy="9" r="2.2"/><circle cx="22.5" cy="8" r="2.2"/><circle cx="31" cy="9" r="2.2"/><circle cx="39" cy="12" r="2.2"/><path d="M9 26c8.5-1.5 21-1.5 27 0l2-12-7 11V11l-5.5 13.5-3-15-3 15-5.5-13.5V25L7 14l2 12z"/><path d="M9 26c0 2 1.5 2 2.5 4 1 1.5 1 1 .5 3.5-1.5 1-1.5 2.5-1.5 2.5-1.5 1.5.5 2.5.5 2.5 6.5 1 16.5 1 23 0 0 0 1.5-1 0-2.5 0 0 .5-1.5-1-2.5-.5-2.5-.5-2 .5-3.5 1-2 2.5-2 2.5-4-8.5-1.5-18.5-1.5-27 0z"/></g>`,
    bq: `<g fill="#1c242e" stroke="#dbe5f0" stroke-width="1.4" stroke-linecap="round" stroke-linejoin="round"><circle cx="6" cy="12" r="2.2"/><circle cx="14" cy="9" r="2.2"/><circle cx="22.5" cy="8" r="2.2"/><circle cx="31" cy="9" r="2.2"/><circle cx="39" cy="12" r="2.2"/><path d="M9 26c8.5-1.5 21-1.5 27 0l2-12-7 11V11l-5.5 13.5-3-15-3 15-5.5-13.5V25L7 14l2 12z"/><path d="M9 26c0 2 1.5 2 2.5 4 1 1.5 1 1 .5 3.5-1.5 1-1.5 2.5-1.5 2.5-1.5 1.5.5 2.5.5 2.5 6.5 1 16.5 1 23 0 0 0 1.5-1 0-2.5 0 0 .5-1.5-1-2.5-.5-2.5-.5-2 .5-3.5 1-2 2.5-2 2.5-4-8.5-1.5-18.5-1.5-27 0z"/></g>`,
    wk: `<g fill="#f3f6fa" stroke="#18212b" stroke-width="1.7" stroke-linecap="round" stroke-linejoin="round"><path d="M22.5 11.63V6M20 8h5"/><path d="M22.5 25s4.5-7.5 3-10.5c0 0-1-2.5-3-2.5s-3 2.5-3 2.5c-1.5 3 3 10.5 3 10.5"/><path d="M11.5 37c5.5 3.5 15.5 3.5 21 0v-7s9-4.5 6-10.5c-4-6.5-13.5-3.5-16 4V27v-3.5c-3.5-7.5-13-10.5-16-4-3 6 5 10 5 10V37z"/><path d="M11.5 30c5.5-3 15.5-3 21 0M11.5 33.5c5.5-3 15.5-3 21 0M11.5 37c5.5-3 15.5-3 21 0"/></g>`,
    bk: `<g fill="#1c242e" stroke="#dbe5f0" stroke-width="1.4" stroke-linecap="round" stroke-linejoin="round"><path d="M22.5 11.63V6M20 8h5"/><path d="M22.5 25s4.5-7.5 3-10.5c0 0-1-2.5-3-2.5s-3 2.5-3 2.5c-1.5 3 3 10.5 3 10.5"/><path d="M11.5 37c5.5 3.5 15.5 3.5 21 0v-7s9-4.5 6-10.5c-4-6.5-13.5-3.5-16 4V27v-3.5c-3.5-7.5-13-10.5-16-4-3 6 5 10 5 10V37z"/><path d="M11.5 30c5.5-3 15.5-3 21 0M11.5 33.5c5.5-3 15.5-3 21 0M11.5 37c5.5-3 15.5-3 21 0"/></g>`
  };

  function pieceKeyFromChar(ch) {
    if (!ch) return null;
    return (ch === ch.toUpperCase() ? "w" : "b") + ch.toLowerCase();
  }

  function parseFenBoard(fen) {
    const placement = fen.split(" ")[0];
    const grid = {};
    const ranks = placement.split("/");
    for (let r = 0; r < 8; r++) {
      let f = 0;
      for (const ch of ranks[r]) {
        if (ch >= "1" && ch <= "8") {
          f += Number(ch);
        } else {
          grid["abcdefgh"[f] + String(8 - r)] = ch;
          f++;
        }
      }
    }
    return grid;
  }

  class SoundFX {
    constructor() {
      this.ctx = null;
      this._unlocked = false;
      try {
        this.muted = localStorage.getItem("cs_muted") === "1";
      } catch {
        this.muted = false;
      }
      this.installUnlock();
    }

    installUnlock() {
      const unlock = () => {
        if (this.muted) return;
        const ctx = this.ensureCtx(false);
        if (!ctx) return;
        const doWarm = () => {
          if (this._unlocked) return;
          this._unlocked = true;
          try {
            const buf = ctx.createBuffer(1, 1, ctx.sampleRate || 22050);
            const src = ctx.createBufferSource();
            const g = ctx.createGain();
            g.gain.value = 0;
            src.buffer = buf;
            src.connect(g);
            g.connect(ctx.destination);
            src.start(0);
          } catch {}
        };
        if (ctx.state === "running") {
          doWarm();
        } else if (ctx.state === "suspended") {
          ctx.resume().then(doWarm).catch(() => {});
        }
      };
      ["pointerdown", "touchstart", "click", "keydown"].forEach((evName) => {
        window.addEventListener(evName, unlock, { capture: true, passive: true });
      });
    }

    setMuted(m) {
      this.muted = !!m;
      try { localStorage.setItem("cs_muted", this.muted ? "1" : "0"); } catch {}
    }

    ensureCtx(tryResume = true) {
      if (this.muted) return null;
      const AC = window.AudioContext || window.webkitAudioContext;
      if (!AC) return null;
      if (!this.ctx) this.ctx = new AC();
      if (tryResume && this.ctx.state === "suspended") {
        this.ctx.resume().catch(() => {});
      }
      return this.ctx;
    }

    _withCtx(fn) {
      const ctx = this.ensureCtx();
      if (!ctx) return;
      if (ctx.state === "running") {
        fn(ctx);
      } else {
        ctx.resume().then(() => {
          if (!this.muted && ctx.state === "running") fn(ctx);
        }).catch(() => {});
      }
    }

    tone(freqStart, freqEnd, durSec, type = "triangle", gainPeak = 0.22, delay = 0) {
      this._withCtx((ctx) => {
        const t0 = ctx.currentTime + delay;
        const osc = ctx.createOscillator();
        const gain = ctx.createGain();
        osc.type = type;
        osc.frequency.setValueAtTime(freqStart, t0);
        osc.frequency.exponentialRampToValueAtTime(Math.max(40, freqEnd), t0 + durSec);
        gain.gain.setValueAtTime(0.0001, t0);
        gain.gain.linearRampToValueAtTime(gainPeak, t0 + 0.005);
        gain.gain.exponentialRampToValueAtTime(0.0001, t0 + durSec);
        osc.connect(gain);
        gain.connect(ctx.destination);
        osc.start(t0);
        osc.stop(t0 + durSec + 0.015);
      });
    }

    noiseClick(durSec, cutoffHz, gainPeak, delay = 0) {
      this._withCtx((ctx) => {
        const len = Math.max(1, Math.floor(ctx.sampleRate * durSec));
        const buf = ctx.createBuffer(1, len, ctx.sampleRate);
        const data = buf.getChannelData(0);
        for (let i = 0; i < len; i++) data[i] = (Math.random() * 2 - 1) * Math.exp(-i / (len * 0.38));
        const src = ctx.createBufferSource();
        src.buffer = buf;
        const filt = ctx.createBiquadFilter();
        filt.type = "bandpass";
        filt.frequency.value = cutoffHz;
        filt.Q.value = 1.2;
        const gain = ctx.createGain();
        gain.gain.value = gainPeak;
        src.connect(filt);
        filt.connect(gain);
        gain.connect(ctx.destination);
        src.start(ctx.currentTime + delay);
      });
    }

    play(kind) {
      if (this.muted) return;
      if (kind === "move") {
        this.tone(220, 92, 0.08, "triangle", 0.22);
        this.noiseClick(0.03, 1150, 0.22);
      } else if (kind === "capture") {
        this.tone(290, 74, 0.11, "triangle", 0.28);
        this.noiseClick(0.048, 1550, 0.30);
      } else if (kind === "castle") {
        this.tone(220, 96, 0.07, "triangle", 0.20, 0);
        this.noiseClick(0.025, 1100, 0.18, 0);
        this.tone(245, 104, 0.08, "triangle", 0.22, 0.07);
        this.noiseClick(0.03, 1250, 0.22, 0.07);
      } else if (kind === "check") {
        this.tone(660, 880, 0.095, "sine", 0.18, 0);
        this.tone(990, 1180, 0.125, "sine", 0.17, 0.055);
      } else if (kind === "promote") {
        [523, 659, 784, 1046].forEach((f, idx) => this.tone(f, f * 1.02, 0.11, "triangle", 0.16, idx * 0.045));
      } else if (kind === "gameover") {
        this.tone(523, 523, 0.18, "triangle", 0.16, 0);
        this.tone(392, 392, 0.26, "triangle", 0.16, 0.12);
      } else if (kind === "error") {
        this.tone(210, 145, 0.11, "sawtooth", 0.12, 0);
      } else if (kind === "premove") {
        this.tone(160, 110, 0.045, "triangle", 0.13);
      }
    }
  }

  const sounds = new SoundFX();
  window.ChessSounds = sounds;

  function badgeColor(cls) {
    switch (cls) {
      case "brilliant": return "#14b8a6";
      case "great": return "#3b82f6";
      case "best": return "#10b981";
      case "excellent": return "#059669";
      case "good": return "#475569";
      case "inaccuracy": return "#f59e0b";
      case "mistake": return "#f97316";
      case "blunder": return "#ef4444";
      case "book": return "#7c3aed";
      default: return "#475569";
    }
  }

  function arrowColorForEvent(ev) {
    if (ev.shiftKey) return "#74b542";
    if (ev.altKey) return "#52a5e0";
    if (ev.ctrlKey) return "#22d3ee";
    return "#f59e0b";
  }

  function highlightColorForEvent(ev) {
    if (ev.shiftKey) return "rgba(116, 181, 66, 0.52)";
    if (ev.altKey) return "rgba(82, 165, 224, 0.52)";
    if (ev.ctrlKey) return "rgba(34, 211, 238, 0.45)";
    return "rgba(235, 97, 80, 0.52)";
  }

  function detectMoveFx(prevFen, nextFen, lastMove) {
    if (!prevFen || !nextFen || !lastMove) return null;
    const prevGrid = parseFenBoard(prevFen);
    const nextGrid = parseFenBoard(nextFen);
    const movedChar = prevGrid[lastMove.from];
    if (!movedChar) return null;
    const pt = movedChar.toLowerCase();
    const fromFile = lastMove.from.charCodeAt(0) - 97;
    const toFile = lastMove.to.charCodeAt(0) - 97;
    const rankStr = lastMove.from[1];

    // Castling
    if (pt === "k" && Math.abs(toFile - fromFile) === 2) {
      const kingside = toFile > fromFile;
      return {
        type: "castle",
        pieceType: "k",
        from: lastMove.from,
        to: lastMove.to,
        rookFrom: (kingside ? "h" : "a") + rankStr,
        rookTo: (kingside ? "f" : "d") + rankStr
      };
    }

    // En passant: pawn moved diagonally onto an empty square in prevGrid
    if (pt === "p" && fromFile !== toFile && !prevGrid[lastMove.to]) {
      const epSq = lastMove.to[0] + lastMove.from[1];
      return {
        type: "ep",
        pieceType: "p",
        from: lastMove.from,
        to: lastMove.to,
        epCapSq: epSq,
        capturedKey: pieceKeyFromChar(prevGrid[epSq])
      };
    }

    // Normal capture
    if (prevGrid[lastMove.to]) {
      return {
        type: "capture",
        pieceType: pt,
        from: lastMove.from,
        to: lastMove.to,
        capturedKey: pieceKeyFromChar(prevGrid[lastMove.to])
      };
    }

    return {
      type: "slide",
      pieceType: pt,
      from: lastMove.from,
      to: lastMove.to
    };
  }

  class ChessBoardWidget {
    constructor(boardShell, boardEl, fxEl, userArrowEl, arrowEl, promoEl, onMove) {
      this.boardShell = boardShell;
      this.boardEl = boardEl;
      this.fxEl = fxEl;
      this.userArrowEl = userArrowEl;
      this.arrowEl = arrowEl;
      this.promoEl = promoEl;
      this.onMove = onMove;

      this.flipped = false;
      this.fen = "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1";
      this.legalMoves = [];
      this.selectedSq = null;
      this.lastMove = null;
      this.checkSq = null;
      this.badge = null;
      this.arrows = [];
      this.userArrows = []; // { from, to, color }
      this.userHighlights = {}; // sq -> color
      this.interactive = true;

      this.dragState = null;
      this.rightDrag = null;
      this.premoveSide = null; // "w" | "b" | null
      this.premoves = [];      // [{ from, to, promo? }] (Chess.com multi-premove queue)
      this.editorMode = false;
      this.editorBrush = null;
      this.onEditorChange = null;

      // Persistent DOM square cache & animation state for zero-lag 120Hz interaction
      this._sqMap = {};
      this._gridBuilt = false;
      this._renderedFlipped = null;
      this._activeSelectedSq = null;
      this._activeLegalTargets = new Set();
      this._dragRect = null;
      this._lastDropAnim = null;
      this._dragRafId = 0;
      this._pendingDragPos = null;

      this._ensureGrid();
      this.bindPointerEvents();
    }

    _ensureGrid() {
      if (!this.boardEl) return;
      if (!this._gridBuilt) {
        this._gridBuilt = true;
        this.boardEl.innerHTML = "";
        for (let f = 0; f < 8; f++) {
          for (let r = 1; r <= 8; r++) {
            const sq = "abcdefgh"[f] + String(r);
            const isLight = (f + (r - 1)) % 2 === 1;
            const el = document.createElement("div");
            el.className = `sq ${isLight ? "light" : "dark"}`;
            el.dataset.sq = sq;
            this._sqMap[sq] = {
              sq,
              el,
              pieceEl: null,
              pieceKey: null,
              dotEl: null,
              hlEl: null,
              hlColor: null,
              badgeEl: null,
              badgeKey: "",
              rankEl: null,
              fileEl: null
            };
          }
        }
      }
      if (this._renderedFlipped !== this.flipped) {
        this._renderedFlipped = this.flipped;
        for (let r = 0; r < 8; r++) {
          for (let c = 0; c < 8; c++) {
            const rankIdx = this.flipped ? r : 7 - r;
            const fileIdx = this.flipped ? 7 - c : c;
            const sq = "abcdefgh"[fileIdx] + String(rankIdx + 1);
            const rec = this._sqMap[sq];
            this.boardEl.appendChild(rec.el);

            const wantRank = c === 0 ? String(rankIdx + 1) : "";
            if (wantRank) {
              if (!rec.rankEl) {
                rec.rankEl = document.createElement("span");
                rec.rankEl.className = "coord-rank";
                rec.el.appendChild(rec.rankEl);
              }
              rec.rankEl.textContent = wantRank;
            } else if (rec.rankEl) {
              rec.rankEl.remove();
              rec.rankEl = null;
            }

            const wantFile = r === 7 ? "abcdefgh"[fileIdx] : "";
            if (wantFile) {
              if (!rec.fileEl) {
                rec.fileEl = document.createElement("span");
                rec.fileEl.className = "coord-file";
                rec.el.appendChild(rec.fileEl);
              }
              rec.fileEl.textContent = wantFile;
            } else if (rec.fileEl) {
              rec.fileEl.remove();
              rec.fileEl = null;
            }
          }
        }
      }
    }

    _updateSelectionVisuals() {
      this._ensureGrid();
      if (this._activeSelectedSq && this._sqMap[this._activeSelectedSq]) {
        this._sqMap[this._activeSelectedSq].el.classList.remove("selected");
      }
      this._activeLegalTargets.forEach((sq) => {
        const rec = this._sqMap[sq];
        if (rec && rec.dotEl) {
          rec.dotEl.remove();
          rec.dotEl = null;
        }
      });
      this._activeLegalTargets.clear();

      this._activeSelectedSq = this.selectedSq;
      if (!this.selectedSq) return;
      const selRec = this._sqMap[this.selectedSq];
      if (selRec) selRec.el.classList.add("selected");

      if (this._isPremoveActive()) {
        const vGrid = this._premoveVirtualGrid();
        const targets = this._premoveTargetsForSq(vGrid, this.selectedSq, this.premoveSide);
        targets.forEach((toSq) => {
          this._activeLegalTargets.add(toSq);
          const rec = this._sqMap[toSq];
          if (rec) {
            const dot = document.createElement("div");
            dot.className = rec.pieceKey ? "legal-ring" : "legal-dot";
            rec.el.appendChild(dot);
            rec.dotEl = dot;
          }
        });
        return;
      }

      for (let i = 0; i < this.legalMoves.length; i++) {
        const m = this.legalMoves[i];
        if (m.from !== this.selectedSq || this._activeLegalTargets.has(m.to)) continue;
        this._activeLegalTargets.add(m.to);
        const rec = this._sqMap[m.to];
        if (rec) {
          const dot = document.createElement("div");
          dot.className = rec.pieceKey ? "legal-ring" : "legal-dot";
          rec.el.appendChild(dot);
          rec.dotEl = dot;
        }
      }
    }

    setEditorMode(active, onChange = null) {
      this.editorMode = !!active;
      this.onEditorChange = onChange || null;
      this.editorBrush = null;
      this.selectedSq = null;
      this.clearPremove();
      this.render();
    }

    setEditorBrush(pieceChar) {
      this.editorBrush = pieceChar || null;
    }

    _buildFenFromGrid(grid, stmOverride = null) {
      const rows = [];
      for (let r = 8; r >= 1; r--) {
        let empty = 0;
        let line = "";
        for (let f = 0; f < 8; f++) {
          const sq = "abcdefgh"[f] + String(r);
          const ch = grid[sq];
          if (!ch) {
            empty++;
          } else {
            if (empty > 0) { line += String(empty); empty = 0; }
            line += ch;
          }
        }
        if (empty > 0) line += String(empty);
        rows.push(line);
      }
      const stm = stmOverride || (this.fen.split(" ")[1] || "w");
      let castles = "";
      if (grid.e1 === "K") {
        if (grid.h1 === "R") castles += "K";
        if (grid.a1 === "R") castles += "Q";
      }
      if (grid.e8 === "k") {
        if (grid.h8 === "r") castles += "k";
        if (grid.a8 === "r") castles += "q";
      }
      if (!castles) castles = "-";
      return `${rows.join("/")} ${stm} ${castles} - 0 1`;
    }

    _applyEditorEdit(mutator, soundKind = "move") {
      const grid = parseFenBoard(this.fen);
      mutator(grid);
      const nextFen = this._buildFenFromGrid(grid);
      this.fen = nextFen;
      this.legalMoves = [];
      this.lastMove = null;
      this.badge = null;
      this.checkSq = null;
      this.selectedSq = null;
      this.render();
      if (soundKind) sounds.play(soundKind);
      if (typeof this.onEditorChange === "function") {
        this.onEditorChange(nextFen);
      }
    }

    editorDropPieceAt(pieceChar, clientX, clientY) {
      if (!this.editorMode || !pieceChar) return false;
      const sq = this.squareAtPoint(clientX, clientY);
      if (!sq) return false;
      this._applyEditorEdit((grid) => {
        grid[sq] = pieceChar;
      }, "move");
      return true;
    }

    setBadge(badge) {
      this.badge = badge && badge.symbol ? badge : null;
      Object.values(this._sqMap).forEach((rec) => {
        const want = (this.badge && this.badge.sq === rec.sq && this.badge.symbol)
          ? `${this.badge.symbol}|${this.badge.class || ""}`
          : "";
        if (want === rec.badgeKey) return;
        rec.badgeKey = want;
        if (rec.badgeEl) {
          rec.badgeEl.remove();
          rec.badgeEl = null;
        }
        if (want) {
          const b = document.createElement("span");
          b.className = "sq-badge";
          b.style.background = badgeColor(this.badge.class);
          b.textContent = this.badge.symbol;
          rec.el.appendChild(b);
          rec.badgeEl = b;
        }
      });
    }

    setPremoveMode(side) {
      this.premoveSide = side || null;
      if (!this.premoveSide) {
        this.clearPremove();
      }
    }

    _isPremoveActive() {
      const stm = this.fen.split(" ")[1];
      return !!(this.premoveSide && stm !== this.premoveSide);
    }

    hasPremoves() {
      return this.premoves.length > 0;
    }

    shiftPremove() {
      if (!this.premoves.length) return null;
      const pm = this.premoves.shift();
      return pm;
    }

    clearPremove() {
      if (this.premoves.length > 0) {
        this.premoves = [];
        this.selectedSq = null;
        this.render();
      }
    }

    _premoveVirtualGrid() {
      const grid = parseFenBoard(this.fen);
      for (let i = 0; i < this.premoves.length; i++) {
        const pm = this.premoves[i];
        const ch = grid[pm.from];
        if (!ch) continue;
        const pt = ch.toLowerCase();
        if (pt === "k") {
          const f1 = pm.from.charCodeAt(0) - 97;
          const f2 = pm.to.charCodeAt(0) - 97;
          if (Math.abs(f2 - f1) === 2) {
            const rkFrom = (f2 > f1 ? "h" : "a") + pm.from[1];
            const rkTo = (f2 > f1 ? "f" : "d") + pm.from[1];
            if (grid[rkFrom]) {
              grid[rkTo] = grid[rkFrom];
              delete grid[rkFrom];
            }
          }
        }
        delete grid[pm.from];
        grid[pm.to] = pm.promo
          ? (ch === ch.toUpperCase() ? pm.promo.toUpperCase() : pm.promo.toLowerCase())
          : ch;
      }
      return grid;
    }

    _premoveTargetsForSq(grid, sq, side) {
      const targets = new Set();
      const ch = grid[sq];
      if (!ch) return targets;
      const isWhite = side === "w";
      const pieceWhite = ch === ch.toUpperCase();
      if (pieceWhite !== isWhite) return targets;

      const f0 = sq.charCodeAt(0) - 97;
      const r0 = Number(sq[1]) - 1;
      const pt = ch.toLowerCase();
      const addSq = (f, r) => {
        if (f >= 0 && f < 8 && r >= 0 && r < 8) {
          targets.add("abcdefgh"[f] + String(r + 1));
        }
      };

      if (pt === "p") {
        const dir = isWhite ? 1 : -1;
        addSq(f0, r0 + dir);
        if ((isWhite && r0 === 1) || (!isWhite && r0 === 6)) {
          addSq(f0, r0 + 2 * dir);
        }
        addSq(f0 - 1, r0 + dir);
        addSq(f0 + 1, r0 + dir);
      } else if (pt === "n") {
        const jumps = [[-2,-1],[-2,1],[-1,-2],[-1,2],[1,-2],[1,2],[2,-1],[2,1]];
        jumps.forEach(([df, dr]) => addSq(f0 + df, r0 + dr));
      } else if (pt === "k") {
        for (let df = -1; df <= 1; df++) {
          for (let dr = -1; dr <= 1; dr++) {
            if (df !== 0 || dr !== 0) addSq(f0 + df, r0 + dr);
          }
        }
        const homeRank = isWhite ? 0 : 7;
        if (f0 === 4 && r0 === homeRank) {
          addSq(6, homeRank);
          addSq(2, homeRank);
        }
      } else {
        const dirs = [];
        if (pt === "r" || pt === "q") dirs.push([1,0],[-1,0],[0,1],[0,-1]);
        if (pt === "b" || pt === "q") dirs.push([1,1],[1,-1],[-1,1],[-1,-1]);
        dirs.forEach(([df, dr]) => {
          for (let step = 1; step < 8; step++) {
            const nf = f0 + df * step;
            const nr = r0 + dr * step;
            if (nf < 0 || nf >= 8 || nr < 0 || nr >= 8) break;
            const nSq = "abcdefgh"[nf] + String(nr + 1);
            targets.add(nSq);
            // Chess.com premoves: can premove through enemy pieces, and onto own piece to recapture, stopping behind own piece
            const occ = grid[nSq];
            if (occ && (occ === occ.toUpperCase()) === isWhite) break;
          }
        });
      }
      targets.delete(sq);
      return targets;
    }

    _queuePremove(fromSq, toSq) {
      if (this.premoves.length >= 5) return;
      const vGrid = this._premoveVirtualGrid();
      const ch = vGrid[fromSq];
      if (!ch) return;
      const pt = ch.toLowerCase();
      const targetRank = toSq[1];
      const isPromo = pt === "p" && ((this.premoveSide === "w" && targetRank === "8") || (this.premoveSide === "b" && targetRank === "1"));
      const commitPm = (promo) => {
        this.premoves.push(promo ? { from: fromSq, to: toSq, promo } : { from: fromSq, to: toSq });
        this.selectedSq = null;
        sounds.play("premove");
        this.render();
      };
      if (!isPromo) {
        commitPm(null);
        return;
      }
      const side = this.premoveSide;
      this.promoEl.innerHTML = "";
      ["q", "r", "b", "n"].forEach((pr) => {
        const btn = document.createElement("button");
        btn.className = "promo-btn";
        btn.innerHTML = `<svg viewBox="0 0 45 45" width="46" height="46">${PIECE_SVGS[side + pr]}</svg>`;
        btn.addEventListener("click", () => {
          this.promoEl.classList.add("hidden");
          commitPm(pr);
        });
        this.promoEl.appendChild(btn);
      });
      this.promoEl.classList.remove("hidden");
    }

    bindPointerEvents() {
      this.boardShell.addEventListener("contextmenu", (ev) => ev.preventDefault());

      this.boardShell.addEventListener("pointerdown", (ev) => {
        if (!this.promoEl.classList.contains("hidden")) return;
        const sq = this.squareAtPoint(ev.clientX, ev.clientY);
        if (!sq) return;

        if (ev.button === 2) {
          ev.preventDefault();
          // Chess.com behavior: right-click cancels queued premoves first
          if (this.premoves.length > 0) {
            this.clearPremove();
            return;
          }
          this.rightDrag = { startSq: sq, curSq: sq, color: arrowColorForEvent(ev), hlColor: highlightColorForEvent(ev) };
          return;
        }

        if (ev.pointerType === "mouse" && ev.button !== 0) return;

        // Left press clears user right-click annotations
        if (this.userArrows.length || Object.keys(this.userHighlights).length) {
          this.userArrows = [];
          this.userHighlights = {};
          this.renderUserArrows();
          this._syncUserHighlights();
        }

        if (!this.interactive) return;

        const isWaitingForEnginePremove = this._isPremoveActive();
        const grid = isWaitingForEnginePremove ? this._premoveVirtualGrid() : parseFenBoard(this.fen);
        const pieceChar = grid[sq];

        if (this.editorMode) {
          if (this.editorBrush) {
            this._applyEditorEdit((g) => {
              if (g[sq] === this.editorBrush) delete g[sq];
              else g[sq] = this.editorBrush;
            });
            return;
          }
          if (pieceChar) {
            this._dragRect = this.boardShell.getBoundingClientRect();
            this.dragState = {
              pointerId: ev.pointerId,
              fromSq: sq,
              pieceKey: pieceKeyFromChar(pieceChar),
              pieceChar,
              startX: ev.clientX,
              startY: ev.clientY,
              active: false,
              ghostEl: null,
              hoverSq: null,
              legalTargets: null,
              wasSelected: this.selectedSq === sq,
              isEditor: true
            };
          } else if (this.selectedSq) {
            this.selectedSq = null;
            this._updateSelectionVisuals();
          }
          return;
        }

        const stm = this.fen.split(" ")[1];
        const activeSide = isWaitingForEnginePremove ? this.premoveSide : stm;
        const isOurs = pieceChar &&
          ((activeSide === "w" && pieceChar === pieceChar.toUpperCase()) ||
           (activeSide === "b" && pieceChar === pieceChar.toLowerCase()));

        if (isWaitingForEnginePremove) {
          const prevSel = this.selectedSq;
          const prevTargets = (prevSel && prevSel !== sq)
            ? this._premoveTargetsForSq(grid, prevSel, this.premoveSide)
            : null;
          if (!isOurs && prevTargets && prevTargets.has(sq)) {
            this._queuePremove(prevSel, sq);
            return;
          }
          if (isOurs) {
            this._dragRect = this.boardShell.getBoundingClientRect();
            const recaptureFromSq = (prevTargets && prevTargets.has(sq)) ? prevSel : null;
            const wasSelected = (prevSel === sq);
            if (!wasSelected) {
              this.selectedSq = sq;
              this._updateSelectionVisuals();
            }
            const lt = this._premoveTargetsForSq(grid, sq, this.premoveSide);
            this.dragState = {
              pointerId: ev.pointerId,
              fromSq: sq,
              pieceKey: pieceKeyFromChar(pieceChar),
              startX: ev.clientX,
              startY: ev.clientY,
              active: false,
              ghostEl: null,
              hoverSq: null,
              legalTargets: lt,
              wasSelected,
              recaptureFromSq,
              isPremove: true
            };
          } else if (this.selectedSq) {
            // First tap on non-target empty square deselects without wiping queued premoves
            this.selectedSq = null;
            this._updateSelectionVisuals();
          } else {
            // Tapping an empty square with nothing selected clears queued premoves (mobile-friendly)
            this.clearPremove();
          }
          return;
        }

        if (isOurs) {
          this._dragRect = this.boardShell.getBoundingClientRect();
          const wasSelected = this.selectedSq === sq;
          if (!wasSelected) {
            this.selectedSq = sq;
            this._updateSelectionVisuals();
          }
          const lt = new Set();
          for (let i = 0; i < this.legalMoves.length; i++) {
            if (this.legalMoves[i].from === sq) lt.add(this.legalMoves[i].to);
          }
          this.dragState = {
            pointerId: ev.pointerId,
            fromSq: sq,
            pieceKey: pieceKeyFromChar(pieceChar),
            startX: ev.clientX,
            startY: ev.clientY,
            active: false,
            ghostEl: null,
            hoverSq: null,
            legalTargets: lt,
            wasSelected,
            isPremove: false
          };
        } else if (this.selectedSq) {
          const matching = this.legalMoves.filter((m) => m.from === this.selectedSq && m.to === sq);
          if (matching.length > 0) {
            this.dispatchMoveChoices(matching);
          } else {
            this.selectedSq = null;
            this._updateSelectionVisuals();
          }
        }
      });

      const applyDragFrame = () => {
        this._dragRafId = 0;
        const ds = this.dragState;
        const pos = this._pendingDragPos;
        if (!ds || !ds.active || !ds.ghostEl || !pos) return;
        ds.ghostEl.style.transform = `translate3d(${pos.x}px, ${pos.y}px, 0) translate(-50%, -50%) scale(1.07)`;
        const hoverSq = this.squareAtPoint(pos.x, pos.y, this._dragRect);
        if (hoverSq !== ds.hoverSq) {
          if (ds.hoverSq && this._sqMap[ds.hoverSq]) {
            this._sqMap[ds.hoverSq].el.classList.remove("drag-target");
          }
          ds.hoverSq = hoverSq;
          if (hoverSq && this._sqMap[hoverSq] && (!ds.legalTargets || ds.legalTargets.has(hoverSq))) {
            if (hoverSq !== ds.fromSq) {
              this._sqMap[hoverSq].el.classList.add("drag-target");
            }
          }
        }
      };

      window.addEventListener("pointermove", (ev) => {
        if (this.rightDrag) {
          const sq = this.squareAtPoint(ev.clientX, ev.clientY);
          if (sq && sq !== this.rightDrag.curSq) {
            this.rightDrag.curSq = sq;
            this.renderUserArrows(this.rightDrag);
          }
          return;
        }

        const ds = this.dragState;
        if (!ds) return;
        if (ds.pointerId !== undefined && ev.pointerId !== undefined && ev.pointerId !== ds.pointerId) return;
        const dist = Math.hypot(ev.clientX - ds.startX, ev.clientY - ds.startY);
        if (!ds.active && dist > 3) {
          ds.active = true;
          document.body.classList.add("is-dragging-piece");
          if (this.selectedSq !== ds.fromSq) {
            this.selectedSq = ds.fromSq;
            this._updateSelectionVisuals();
          }

          const originRec = this._sqMap[ds.fromSq];
          if (originRec && originRec.pieceEl) {
            originRec.pieceEl.classList.add("is-dragging-origin");
          }

          const rect = this._dragRect || this.boardShell.getBoundingClientRect();
          const sqSize = rect.width / 8;
          const piecePx = Math.round(sqSize * 0.85);
          const ghost = document.createElementNS("http://www.w3.org/2000/svg", "svg");
          ghost.setAttribute("viewBox", "0 0 45 45");
          ghost.style.width = `${piecePx}px`;
          ghost.style.height = `${piecePx}px`;
          ghost.classList.add("drag-ghost", ds.pieceKey && ds.pieceKey[0] === "w" ? "piece-w" : "piece-b");
          ghost.innerHTML = PIECE_SVGS[ds.pieceKey] || "";
          ghost.style.transform = `translate3d(${ev.clientX}px, ${ev.clientY}px, 0) translate(-50%, -50%) scale(1.07)`;
          document.body.appendChild(ghost);
          ds.ghostEl = ghost;
        }

        if (ds.active && ds.ghostEl) {
          this._pendingDragPos = { x: ev.clientX, y: ev.clientY };
          if (!this._dragRafId && typeof window.requestAnimationFrame === "function") {
            this._dragRafId = window.requestAnimationFrame(applyDragFrame);
          } else if (typeof window.requestAnimationFrame !== "function") {
            applyDragFrame();
          }
        }
      });

      const snapBackGhost = (ds) => {
        if (!ds.ghostEl) return;
        const rect = this._dragRect || this.boardShell.getBoundingClientRect();
        const c = this.sqCenter(ds.fromSq);
        const tx = rect.left + (c.x / 800) * rect.width;
        const ty = rect.top + (c.y / 800) * rect.height;
        const ghost = ds.ghostEl;
        const fromOrigin = () => {
          ghost.remove();
          const originRec = this._sqMap[ds.fromSq];
          if (originRec && originRec.pieceEl) {
            originRec.pieceEl.classList.remove("is-dragging-origin");
          }
        };
        if (ghost.animate) {
          const anim = ghost.animate(
            [
              { transform: ghost.style.transform || `translate3d(${tx}px, ${ty}px, 0) translate(-50%, -50%) scale(1.07)` },
              { transform: `translate3d(${tx}px, ${ty}px, 0) translate(-50%, -50%) scale(1)` }
            ],
            { duration: 95, easing: "cubic-bezier(0.2, 0.9, 0.3, 1)" }
          );
          anim.onfinish = fromOrigin;
          anim.oncancel = fromOrigin;
        } else {
          fromOrigin();
        }
      };

      const clearDragUi = (ds) => {
        if (this._dragRafId && typeof window.cancelAnimationFrame === "function") {
          window.cancelAnimationFrame(this._dragRafId);
        }
        this._dragRafId = 0;
        this._pendingDragPos = null;
        document.body.classList.remove("is-dragging-piece");
        if (ds.hoverSq && this._sqMap[ds.hoverSq]) {
          this._sqMap[ds.hoverSq].el.classList.remove("drag-target");
        }
        const originRec = this._sqMap[ds.fromSq];
        if (originRec && originRec.pieceEl) {
          originRec.pieceEl.classList.remove("is-dragging-origin");
        }
      };

      const finishPointer = (ev) => {
        if (this.rightDrag && ev.button === 2) {
          const endSq = this.squareAtPoint(ev.clientX, ev.clientY) || this.rightDrag.curSq;
          if (endSq === this.rightDrag.startSq) {
            if (this.userHighlights[endSq]) delete this.userHighlights[endSq];
            else this.userHighlights[endSq] = this.rightDrag.hlColor;
            this.rightDrag = null;
            this._syncUserHighlights();
            this.renderUserArrows();
          } else {
            const idx = this.userArrows.findIndex(
              (a) => a.from === this.rightDrag.startSq && a.to === endSq
            );
            if (idx >= 0) this.userArrows.splice(idx, 1);
            else this.userArrows.push({ from: this.rightDrag.startSq, to: endSq, color: this.rightDrag.color, opacity: 0.78 });
            this.rightDrag = null;
            this.renderUserArrows();
          }
          return;
        }

        if (!this.dragState) return;
        if (this.dragState.pointerId !== undefined && ev.pointerId !== undefined && ev.pointerId !== this.dragState.pointerId) return;
        if (ev.pointerType === "mouse" && ev.button !== 0) return;
        const ds = this.dragState;
        this.dragState = null;

        const dropSq = this.squareAtPoint(ev.clientX, ev.clientY, this._dragRect);

        if (ds.isEditor) {
          if (ds.ghostEl) ds.ghostEl.remove();
          clearDragUi(ds);
          if (ds.active) {
            if (!dropSq) {
              this._applyEditorEdit((g) => { delete g[ds.fromSq]; }, "capture");
            } else if (dropSq !== ds.fromSq) {
              this._applyEditorEdit((g) => {
                delete g[ds.fromSq];
                g[dropSq] = ds.pieceChar;
              }, "move");
            } else {
              this.selectedSq = null;
              this._updateSelectionVisuals();
            }
          } else {
            this.selectedSq = null;
            this._updateSelectionVisuals();
          }
          return;
        }

        if (ds.isPremove) {
          if (ds.active) {
            if (dropSq && dropSq !== ds.fromSq && ds.legalTargets && ds.legalTargets.has(dropSq)) {
              if (ds.ghostEl) ds.ghostEl.remove();
              clearDragUi(ds);
              this._queuePremove(ds.fromSq, dropSq);
              return;
            }
            clearDragUi(ds);
            this.selectedSq = null;
            this._updateSelectionVisuals();
            snapBackGhost(ds);
          } else {
            if (ds.ghostEl) ds.ghostEl.remove();
            clearDragUi(ds);
            if (ds.recaptureFromSq) {
              // Tapped own piece that was a recapture premove target of previously selected piece
              this._queuePremove(ds.recaptureFromSq, ds.fromSq);
            } else if (ds.wasSelected) {
              this.selectedSq = null;
              this._updateSelectionVisuals();
            }
          }
          return;
        }

        if (ds.active) {
          if (dropSq && dropSq !== ds.fromSq) {
            const matching = this.legalMoves.filter((m) => m.from === ds.fromSq && m.to === dropSq);
            if (matching.length > 0) {
              if (ds.ghostEl) ds.ghostEl.remove();
              clearDragUi(ds);
              this._lastDropAnim = {
                from: ds.fromSq,
                to: dropSq,
                clientX: ev.clientX,
                clientY: ev.clientY,
                time: performance.now()
              };
              this.dispatchMoveChoices(matching);
              return;
            }
          }
          clearDragUi(ds);
          this.selectedSq = null;
          this._updateSelectionVisuals();
          snapBackGhost(ds);
        } else {
          if (ds.ghostEl) ds.ghostEl.remove();
          clearDragUi(ds);
          if (ds.wasSelected) {
            this.selectedSq = null;
            this._updateSelectionVisuals();
          }
        }
      };

      window.addEventListener("pointerup", finishPointer);
      window.addEventListener("pointercancel", (ev) => {
        if (this.dragState) {
          if (this.dragState.pointerId !== undefined && ev && ev.pointerId !== undefined && ev.pointerId !== this.dragState.pointerId) return;
          if (this.dragState.ghostEl) this.dragState.ghostEl.remove();
          clearDragUi(this.dragState);
        }
        this.dragState = null;
        this.rightDrag = null;
        this._dragRect = null;
        this.renderUserArrows();
      });
    }

    squareAtPoint(clientX, clientY, cachedRect = null) {
      const rect = cachedRect || this.boardShell.getBoundingClientRect();
      if (!rect || rect.width <= 0 || clientX < rect.left || clientX > rect.right || clientY < rect.top || clientY > rect.bottom) {
        return null;
      }
      const col = Math.min(7, Math.max(0, Math.floor(((clientX - rect.left) / rect.width) * 8)));
      const row = Math.min(7, Math.max(0, Math.floor(((clientY - rect.top) / rect.height) * 8)));
      const fileIdx = this.flipped ? 7 - col : col;
      const rankIdx = this.flipped ? row : 7 - row;
      return "abcdefgh"[fileIdx] + String(rankIdx + 1);
    }

    setState({ fen, legalMoves, lastMove, inCheck, badge, animate = true }) {
      const prevFen = this.fen;
      const isSamePosReconcile = (prevFen === fen && !animate);
      const fromPremove = Boolean(lastMove && lastMove.fromPremove);
      const fx = (animate && prevFen !== fen && lastMove) ? detectMoveFx(prevFen, fen, lastMove) : null;
      if (fx && fromPremove) fx.fromPremove = true;
      if (fx && this._lastDropAnim &&
          this._lastDropAnim.from === fx.from &&
          this._lastDropAnim.to === fx.to &&
          (performance.now() - this._lastDropAnim.time) < 450) {
        fx.dropPoint = { x: this._lastDropAnim.clientX, y: this._lastDropAnim.clientY };
        this._lastDropAnim = null;
      } else if (fx) {
        this._lastDropAnim = null;
      }

      // Preserve the exact DOM <svg> node of the moving piece across squares so Chromium
      // keeps its GPU rasterization warm during the slide animation (zero frame stutter).
      if (fx && fx.from && fx.to && this._sqMap[fx.from] && this._sqMap[fx.to]) {
        const nextGrid = parseFenBoard(fen);
        const movedKey = pieceKeyFromChar(nextGrid[fx.to]);
        const fromRec = this._sqMap[fx.from];
        const toRec = this._sqMap[fx.to];
        if (fromRec.pieceEl && movedKey && fromRec.pieceKey === movedKey) {
          if (toRec.pieceEl) toRec.pieceEl.remove();
          toRec.pieceEl = fromRec.pieceEl;
          toRec.pieceKey = movedKey;
          toRec.el.appendChild(toRec.pieceEl);
          fromRec.pieceEl = null;
          fromRec.pieceKey = null;
        }
        if (fx.type === "castle" && fx.rookFrom && fx.rookTo && this._sqMap[fx.rookFrom] && this._sqMap[fx.rookTo]) {
          const rFrom = this._sqMap[fx.rookFrom];
          const rTo = this._sqMap[fx.rookTo];
          const rKey = pieceKeyFromChar(nextGrid[fx.rookTo]);
          if (rFrom.pieceEl && rKey && rFrom.pieceKey === rKey) {
            if (rTo.pieceEl) rTo.pieceEl.remove();
            rTo.pieceEl = rFrom.pieceEl;
            rTo.pieceKey = rKey;
            rTo.el.appendChild(rTo.pieceEl);
            rFrom.pieceEl = null;
            rFrom.pieceKey = null;
          }
        }
      }

      this.fen = fen;
      this.legalMoves = legalMoves || [];
      this.lastMove = lastMove || null;
      this.badge = badge || null;
      if (!isSamePosReconcile) {
        this.selectedSq = null;
      }

      this.checkSq = null;
      if (inCheck) {
        const stm = fen.split(" ")[1];
        const targetKing = stm === "w" ? "K" : "k";
        const grid = parseFenBoard(fen);
        for (const [sq, p] of Object.entries(grid)) {
          if (p === targetKing) {
            this.checkSq = sq;
            break;
          }
        }
      }

      this.render();
      if (fx) {
        this.playMoveAnimation(fx);
        if (inCheck) sounds.play("check");
        else if (fx.type === "castle") sounds.play("castle");
        else if (fx.type === "capture" || fx.type === "ep") sounds.play("capture");
        else if (lastMove && lastMove.promo) sounds.play("promote");
        else sounds.play("move");
      } else if (animate && prevFen !== fen && inCheck) {
        sounds.play("check");
      }
    }

    setArrows(arrows) {
      this.arrows = arrows || [];
      this.renderArrows();
    }

    flip() {
      this.flipped = !this.flipped;
      this.render();
      this.renderUserArrows();
      this.renderArrows();
    }

    sqCenter(sq) {
      const file = sq.charCodeAt(0) - 97;
      const rank = Number(sq[1]) - 1;
      const col = this.flipped ? 7 - file : file;
      const row = this.flipped ? rank : 7 - rank;
      return { x: col * 100 + 50, y: row * 100 + 50, col, row };
    }

    drawArrowSvg(svgEl, list, prefix) {
      const key = list.map((a) => `${a.from}-${a.to}-${a.color || ""}-${a.opacity ?? ""}-${a.width || ""}`).join("|");
      if (svgEl._lastArrowKey === key) return;
      svgEl._lastArrowKey = key;
      if (!list.length) {
        svgEl.innerHTML = "";
        return;
      }
      let defs = `<defs>`;
      let paths = "";
      list.forEach((a, idx) => {
        const color = a.color || "#22d3ee";
        const opacity = typeof a.opacity === "number" ? a.opacity : 0.52;
        const mid = `${prefix}-${idx}`;
        defs += `<marker id="${mid}" markerWidth="3.8" markerHeight="3.8" refX="2.4" refY="1.9" orient="auto">
          <polygon points="0 0, 3.8 1.9, 0 3.8" fill="${color}"/>
        </marker>`;
        const p1 = this.sqCenter(a.from);
        const p2 = this.sqCenter(a.to);
        const dCol = Math.abs(p2.col - p1.col);
        const dRow = Math.abs(p2.row - p1.row);
        const w = a.width || 13;

        // Chess.com-style L-shaped arrow for knight jumps
        if ((dCol === 1 && dRow === 2) || (dCol === 2 && dRow === 1)) {
          const corner = dCol > dRow ? { x: p2.x, y: p1.y } : { x: p1.x, y: p2.y };
          const dx = p2.x - corner.x;
          const dy = p2.y - corner.y;
          const len = Math.hypot(dx, dy) || 1;
          const ex = p2.x - (dx / len) * 20;
          const ey = p2.y - (dy / len) * 20;
          paths += `<g opacity="${opacity}">
            <path d="M ${p1.x} ${p1.y} L ${corner.x} ${corner.y} L ${ex} ${ey}" fill="none" stroke="${color}" stroke-width="${w}" stroke-linecap="round" stroke-linejoin="round" marker-end="url(#${mid})"/>
          </g>`;
        } else {
          const dx = p2.x - p1.x;
          const dy = p2.y - p1.y;
          const len = Math.hypot(dx, dy) || 1;
          const sx = p1.x + (dx / len) * 14;
          const sy = p1.y + (dy / len) * 14;
          const ex = p2.x - (dx / len) * 22;
          const ey = p2.y - (dy / len) * 22;
          paths += `<g opacity="${opacity}">
            <line x1="${sx}" y1="${sy}" x2="${ex}" y2="${ey}" stroke="${color}" stroke-width="${w}" stroke-linecap="round" marker-end="url(#${mid})"/>
          </g>`;
        }
      });
      defs += `</defs>`;
      svgEl.innerHTML = defs + paths;
    }

    renderArrows() {
      this.drawArrowSvg(this.arrowEl, this.arrows, "eng-ah");
    }

    renderUserArrows(previewDrag = null) {
      const list = [...this.userArrows];
      if (previewDrag && previewDrag.curSq !== previewDrag.startSq) {
        list.push({ from: previewDrag.startSq, to: previewDrag.curSq, color: previewDrag.color, width: 13, opacity: 0.72 });
      }
      this.drawArrowSvg(this.userArrowEl, list, "usr-ah");
    }

    _syncUserHighlights() {
      Object.values(this._sqMap).forEach((rec) => {
        const want = this.userHighlights[rec.sq] || null;
        if (want === rec.hlColor) return;
        rec.hlColor = want;
        if (want) {
          if (!rec.hlEl) {
            rec.hlEl = document.createElement("div");
            rec.hlEl.className = "sq-user-hl";
            rec.el.appendChild(rec.hlEl);
          }
          rec.hlEl.style.background = want;
        } else if (rec.hlEl) {
          rec.hlEl.remove();
          rec.hlEl = null;
        }
      });
    }

    playMoveAnimation(fx) {
      const rect = this.boardShell.getBoundingClientRect();
      const sqSize = rect.width / 8;
      if (!sqSize) return;

      const animateSlide = (fromSq, toSq, extraStyle = null, dropPoint = null) => {
        const rec = this._sqMap[toSq];
        const targetEl = rec && rec.pieceEl ? rec.pieceEl : this.boardEl.querySelector(`[data-sq="${toSq}"] .piece-svg`);
        if (!targetEl || !targetEl.animate) return;

        let dx = 0;
        let dy = 0;
        let dur = 135;
        let easing = "cubic-bezier(0.2, 0.9, 0.25, 1)";
        let startScale = 1;

        if (dropPoint) {
          const p2 = this.sqCenter(toSq);
          const centerX = rect.left + (p2.x / 800) * rect.width;
          const centerY = rect.top + (p2.y / 800) * rect.height;
          dx = dropPoint.x - centerX;
          dy = dropPoint.y - centerY;
          dur = 55;
          easing = "cubic-bezier(0.2, 0.9, 0.3, 1)";
          startScale = 1.07;
          if (Math.hypot(dx, dy) < 2 && startScale === 1) return;
        } else {
          const p1 = this.sqCenter(fromSq);
          const p2 = this.sqCenter(toSq);
          dx = (p1.col - p2.col) * sqSize;
          dy = (p1.row - p2.row) * sqSize;
        }

        targetEl.getAnimations().forEach((a) => a.cancel());
        targetEl.classList.add("animating");

        let anim;
        if (!dropPoint && extraStyle === "knight") {
          anim = targetEl.animate([
            { transform: `translate3d(${dx}px, ${dy}px, 0) scale(1)` },
            { transform: `translate3d(${dx * 0.4}px, ${dy * 0.4 - 14}px, 0) scale(1.16)` },
            { transform: "translate3d(0, 0, 0) scale(1)" }
          ], { duration: 175, easing });
        } else {
          anim = targetEl.animate([
            { transform: `translate3d(${dx}px, ${dy}px, 0) scale(${startScale})` },
            { transform: "translate3d(0, 0, 0) scale(1)" }
          ], { duration: dur, easing });
        }
        const clean = () => targetEl.classList.remove("animating");
        anim.onfinish = clean;
        anim.oncancel = clean;
      };

      if (!fx.fromPremove) {
        animateSlide(fx.from, fx.to, fx.pieceType === "n" && fx.type === "capture" ? "knight" : null, fx.dropPoint || null);
        if (fx.type === "castle") {
          animateSlide(fx.rookFrom, fx.rookTo);
        }
      }

      this.fxEl.innerHTML = "";
      if (fx.type === "slide") return;

      const svg = document.createElementNS("http://www.w3.org/2000/svg", "svg");
      svg.setAttribute("viewBox", "0 0 800 800");
      svg.classList.add("fx-svg");

      // Localized 100x100 square effect wrapper keeps CSS transform-origin centered at
      // (50, 50) regardless of the board's rendered pixel size on phones vs desktop.
      const tileFx = (cx, cy, inner, animStyle) => `
        <svg x="${cx - 50}" y="${cy - 50}" width="100" height="100" viewBox="0 0 100 100" style="overflow:visible;">
          <g style="transform-origin:50px 50px; transform-box:view-box; ${animStyle}">${inner}</g>
        </svg>
      `;

      const p1 = this.sqCenter(fx.from);
      const p2 = this.sqCenter(fx.to);

      if (fx.type === "castle") {
        const rk = this.sqCenter(fx.rookTo);
        svg.innerHTML =
          tileFx(p2.x, p2.y, `<circle cx="50" cy="50" r="42" fill="none" stroke="#22d3ee" stroke-width="6"/>`, "animation: fxPop 340ms ease-out forwards;") +
          tileFx(rk.x, rk.y, `<circle cx="50" cy="50" r="38" fill="none" stroke="#f59e0b" stroke-width="5"/>`, "animation: fxPop 360ms ease-out forwards;");
      } else if (fx.type === "ep") {
        const cap = this.sqCenter(fx.epCapSq);
        const capSvg = fx.capturedKey ? PIECE_SVGS[fx.capturedKey] || "" : "";
        svg.innerHTML =
          tileFx(cap.x, cap.y, `<g transform="translate(16, 16) scale(1.5)">${capSvg}</g>`, "animation: epSlice 280ms ease-out forwards;") +
          `<line x1="${p1.x}" y1="${p1.y}" x2="${p2.x}" y2="${p2.y}" stroke="#22d3ee" stroke-width="8" stroke-linecap="round" style="animation: fxFadeOut 260ms ease-out forwards;"/>` +
          `<line x1="${cap.x - 28}" y1="${cap.y - 28}" x2="${cap.x + 28}" y2="${cap.y + 28}" stroke="#34d399" stroke-width="7" stroke-linecap="round" style="animation: fxFadeOut 280ms ease-out forwards;"/>`;
      } else if (fx.type === "capture") {
        const capSvg = fx.capturedKey ? PIECE_SVGS[fx.capturedKey] || "" : "";
        let pieceFx = "";

        if (fx.pieceType === "p") {
          pieceFx = tileFx(p2.x, p2.y, `
            <line x1="18" y1="18" x2="82" y2="82" stroke="#f59e0b" stroke-width="7" stroke-linecap="round"/>
            <circle cx="28" cy="68" r="5" fill="#fbbf24"/>
            <circle cx="74" cy="34" r="5" fill="#fbbf24"/>
          `, "animation: fxPop 260ms ease-out forwards;");
        } else if (fx.pieceType === "n") {
          pieceFx =
            tileFx(p2.x, p2.y, `<circle cx="50" cy="50" r="42" fill="none" stroke="#22d3ee" stroke-width="7"/>`, "animation: fxPop 320ms ease-out forwards;") +
            tileFx(p2.x, p2.y, `<circle cx="50" cy="50" r="24" fill="none" stroke="#34d399" stroke-width="5"/>`, "animation: fxPop 240ms ease-out forwards;");
        } else if (fx.pieceType === "b") {
          pieceFx =
            `<line x1="${p1.x}" y1="${p1.y}" x2="${p2.x}" y2="${p2.y}" stroke="#a78bfa" stroke-width="9" stroke-linecap="round" style="animation: fxFadeOut 260ms ease-out forwards;"/>` +
            tileFx(p2.x, p2.y, `<polygon points="50,10 90,50 50,90 10,50" fill="none" stroke="#c4b5fd" stroke-width="5"/>`, "animation: fxPop 280ms ease-out forwards;");
        } else if (fx.pieceType === "r") {
          this.boardShell.classList.remove("shake");
          void this.boardShell.offsetWidth;
          this.boardShell.classList.add("shake");
          pieceFx =
            `<line x1="${p1.x}" y1="${p1.y}" x2="${p2.x}" y2="${p2.y}" stroke="#ef4444" stroke-width="12" stroke-linecap="round" style="animation: fxFadeOut 260ms ease-out forwards;"/>` +
            tileFx(p2.x, p2.y, `<rect x="12" y="12" width="76" height="76" rx="8" fill="none" stroke="#f87171" stroke-width="7"/>`, "animation: fxPop 290ms ease-out forwards;");
        } else if (fx.pieceType === "q") {
          let rays = "";
          for (let a = 0; a < 8; a++) {
            const rad = (a * Math.PI) / 4;
            const x1 = 50 + Math.cos(rad) * 16;
            const y1 = 50 + Math.sin(rad) * 16;
            const x2 = 50 + Math.cos(rad) * 48;
            const y2 = 50 + Math.sin(rad) * 48;
            rays += `<line x1="${x1}" y1="${y1}" x2="${x2}" y2="${y2}" stroke="#22d3ee" stroke-width="5" stroke-linecap="round"/>`;
          }
          pieceFx = tileFx(p2.x, p2.y, `${rays}<circle cx="50" cy="50" r="36" fill="none" stroke="#10b981" stroke-width="5"/>`, "animation: fxPop 330ms ease-out forwards;");
        } else {
          pieceFx = tileFx(p2.x, p2.y, `<circle cx="50" cy="50" r="42" fill="none" stroke="#fbbf24" stroke-width="6"/>`, "animation: fxPop 300ms ease-out forwards;");
        }

        svg.innerHTML =
          tileFx(p2.x, p2.y, `<g transform="translate(16, 16) scale(1.5)">${capSvg}</g>`, "animation: capVanish 250ms ease-out forwards;") +
          pieceFx;
      }

      this.fxEl.appendChild(svg);
      clearTimeout(this._fxTimer);
      this._fxTimer = setTimeout(() => { this.fxEl.innerHTML = ""; }, 380);
    }

    render() {
      this._ensureGrid();
      const showPremovePreview = !!this.premoveSide && this.premoves.length > 0;
      const grid = showPremovePreview ? this._premoveVirtualGrid() : parseFenBoard(this.fen);
      const pmSqSet = new Set();
      if (this.premoves.length > 0) {
        for (let i = 0; i < this.premoves.length; i++) {
          pmSqSet.add(this.premoves[i].from);
          pmSqSet.add(this.premoves[i].to);
        }
      }

      Object.values(this._sqMap).forEach((rec) => {
        const sq = rec.sq;
        const wantLast = !!(this.lastMove && (this.lastMove.from === sq || this.lastMove.to === sq));
        const wantPremove = pmSqSet.has(sq);
        const wantCheck = this.checkSq === sq;

        rec.el.classList.toggle("last-move", wantLast);
        rec.el.classList.toggle("premove-sq", wantPremove);
        rec.el.classList.toggle("in-check", wantCheck);

        const pieceChar = grid[sq];
        const nextKey = pieceChar ? pieceKeyFromChar(pieceChar) : null;
        if (nextKey !== rec.pieceKey) {
          rec.pieceKey = nextKey;
          if (rec.pieceEl) {
            rec.pieceEl.remove();
            rec.pieceEl = null;
          }
          if (nextKey) {
            const svg = document.createElementNS("http://www.w3.org/2000/svg", "svg");
            svg.setAttribute("viewBox", "0 0 45 45");
            svg.classList.add("piece-svg", nextKey[0] === "w" ? "piece-w" : "piece-b");
            svg.innerHTML = PIECE_SVGS[nextKey] || "";
            rec.el.appendChild(svg);
            rec.pieceEl = svg;
          }
        }
      });

      this._syncUserHighlights();
      this._updateSelectionVisuals();
      this.setBadge(this.badge);
      this.renderArrows();
      this.renderUserArrows();
    }

    dispatchMoveChoices(matching) {
      if (matching.length === 1) {
        this.selectedSq = null;
        this._updateSelectionVisuals();
        this.onMove(matching[0]);
        return;
      }
      const stm = this.fen.split(" ")[1];
      this.promoEl.innerHTML = "";
      ["q", "r", "b", "n"].forEach((pr) => {
        const mv = matching.find((m) => m.promo === pr);
        if (!mv) return;
        const btn = document.createElement("button");
        btn.className = "promo-btn";
        btn.innerHTML = `<svg viewBox="0 0 45 45" width="46" height="46">${PIECE_SVGS[stm + pr]}</svg>`;
        btn.addEventListener("click", () => {
          this.promoEl.classList.add("hidden");
          this.selectedSq = null;
          this.onMove(mv);
        });
        this.promoEl.appendChild(btn);
      });
      this.promoEl.classList.remove("hidden");
    }
  }

  window.ChessPieceSvgs = PIECE_SVGS;
  window.ChessBoardWidget = ChessBoardWidget;
})();
