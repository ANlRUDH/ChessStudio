(() => {
  const START_FEN = "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1";
  const $ = (id) => document.getElementById(id);

  const state = {
    view: "play",
    startFen: START_FEN,
    moves: [],
    ply: 0,
    legalMoves: [],
    inCheck: false,
    checkmate: false,
    stalemate: false,
    insufficient: false,
    threefold: false,
    fiftyMove: false,
    suggMode: "multi", // "multi" | "single"
    multipv: 2,
    depthLimit: 24,
    searchMovetimeMs: 0,
    singleEngineId: "",
    searchPaused: false,
    engines: [],
    pvByEngine: {},
    // Me vs Engine
    playMode: false,
    playControlMode: "auto", // "auto" | "manual"
    humanSide: "w",
    playEngineId: "",
    eloLimit: 1600,
    thinkMs: 400,
    playShowEvalBar: false,
    playShowEvalGraph: false,
    // Engine vs Engine
    eveMode: false,
    eveRunning: false,
    evePaused: false,
    eveControlMode: "auto", // "auto" | "manual"
    eveWhiteId: "",
    eveBlackId: "",
    eveWhiteElo: 3200,
    eveBlackElo: 3200,
    eveThinkMs: 450,
    eveTimer: null,
    // Guided move pending manual execution
    pendingMove: null,
    // My Games DB
    myGamesUser: "",
    myGames: [],
    myGamesShowAll: false,
    worldMapLoaded: false,
    countryStats: {},
    currentGameUrl: "",
    whiteName: "White",
    blackName: "Black",
    whiteIconKind: "",
    blackIconKind: "",
    whiteAcc: null,
    blackAcc: null,
    timeoutSide: null,
    clock: { enabled: false, wMs: 0, bMs: 0, incMs: 0, running: false, lastTick: 0, timerId: null },
    openingsSubTab: "eco",
    treeColor: "all",
    puzzles: [],
    puzzleIdx: 0,
    activePuzzle: null,
    puzzleSolved: false,
    batchAnalyzing: false,
    coachTone: (() => { try { return localStorage.getItem("cs_coach_tone") || "coach"; } catch { return "coach"; } })(),
    coachCollapsed: (() => { try { return localStorage.getItem("cs_coach_collapsed") === "1"; } catch { return false; } })(),
    coachCustomLine: null,
    editorActive: false,
    editorBrush: null,
    savedPlaySession: null,
    savedEveSession: null,
    uiMood: (() => { try { return localStorage.getItem("cs_ui_mood") === "high" ? "high" : "normal"; } catch { return "normal"; } })(),
    classifyEpoch: 0
  };

  function applyUiMood(mood) {
    const val = mood === "high" ? "high" : "normal";
    state.uiMood = val;
    if (val === "high") document.documentElement.dataset.uiMood = "high";
    else delete document.documentElement.dataset.uiMood;
    try { localStorage.setItem("cs_ui_mood", val); } catch {}
    if ($("radioMoodNormal")) $("radioMoodNormal").checked = (val === "normal");
    if ($("radioMoodHigh")) $("radioMoodHigh").checked = (val === "high");
  }
  applyUiMood(state.uiMood);

  function shouldShowMoveSymbols() {
    if (state.view === "analysis") return true;
    if (state.view === "play" || state.playMode) {
      return !!(state.playShowEvalBar || state.playShowEvalGraph);
    }
    return false;
  }

  const regionNames = typeof Intl !== "undefined" && Intl.DisplayNames
    ? new Intl.DisplayNames(["en"], { type: "region" })
    : null;

  function countryDisplayName(code) {
    if (!code) return "";
    const cc = code.toUpperCase();
    try {
      return (regionNames && regionNames.of(cc)) || cc;
    } catch {
      return cc;
    }
  }

  function engineIconHtml(kind, large = false) {
    const k = (kind || "custom").toLowerCase();
    const cls = large ? `engine-icon lg ${k}` : `engine-icon ${k}`;
    const sz = large ? 17 : 12;
    if (k === "stockfish") {
      return `<span class="${cls}" title="Stockfish"><svg viewBox="0 0 24 24" width="${sz}" height="${sz}" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"><path d="M2 12s4-5 10-5c4.5 0 8 3 10 5-2 2-5.5 5-10 5-6 0-10-5-10-5z"/><path d="M2 12l-1-3M2 12l-1 3"/><circle cx="16.5" cy="11" r="1" fill="currentColor"/></svg></span>`;
    }
    if (k === "obsidian") {
      return `<span class="${cls}" title="Obsidian"><svg viewBox="0 0 24 24" width="${sz}" height="${sz}" fill="none" stroke="currentColor" stroke-width="2" stroke-linejoin="round"><polygon points="12,2 20,9 16,21 8,21 4,9"/></svg></span>`;
    }
    if (k === "berserk") {
      return `<span class="${cls}" title="Berserk"><svg viewBox="0 0 24 24" width="${sz}" height="${sz}" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"><polygon points="13,2 4,14 11,14 10,22 20,10 13,10"/></svg></span>`;
    }
    if (k === "caissa") {
      return `<span class="${cls}" title="Caissa"><svg viewBox="0 0 24 24" width="${sz}" height="${sz}" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"><path d="M4 18h16M5 15l2-8 5 4 5-4 2 8z"/></svg></span>`;
    }
    if (k === "lc0") {
      return `<span class="${cls}" title="Leela Chess Zero"><svg viewBox="0 0 24 24" width="${sz}" height="${sz}" fill="none" stroke="currentColor" stroke-width="2"><circle cx="6" cy="7" r="2"/><circle cx="6" cy="17" r="2"/><circle cx="18" cy="12" r="2.5"/><path d="M8 8l8 3M8 16l8-3M6 9v6"/></svg></span>`;
    }
    if (k === "maia") {
      return `<span class="${cls}" title="Maia Neural"><svg viewBox="0 0 24 24" width="${sz}" height="${sz}" fill="none" stroke="currentColor" stroke-width="2"><path d="M2 12s4-6 10-6 10 6 10 6-4 6-10 6-10-6-10-6z"/><circle cx="12" cy="12" r="3"/></svg></span>`;
    }
    return `<span class="${cls}" title="UCI Engine"><svg viewBox="0 0 24 24" width="${sz}" height="${sz}" fill="none" stroke="currentColor" stroke-width="2"><rect x="6" y="6" width="12" height="12" rx="2"/><path d="M9 2v4M15 2v4M9 18v4M15 18v4M2 9h4M2 15h4M18 9h4M18 15h4"/></svg></span>`;
  }

  function approxEngineElo(eng) {
    const kind = (eng.kind || "").toLowerCase();
    const name = (eng.name || "").toLowerCase();
    const m = name.match(/maia[-_\s]*(\d{3,4})/);
    if (m) return `~${m[1]} Human Elo`;
    if (kind === "stockfish" || name.includes("stockfish")) return "~3600+ Elo";
    if (kind === "caissa" || name.includes("caissa")) return "~3550 Elo";
    if (kind === "obsidian" || name.includes("obsidian")) return "~3550 Elo";
    if (kind === "berserk" || name.includes("berserk")) return "~3500 Elo";
    if (kind === "lc0" || name.includes("lc0") || name.includes("leela")) return "~3200+ Elo";
    return "Custom UCI";
  }

  function engineKindByIdOrName(id, name = "") {
    const found = state.engines.find((e) => e.id === id);
    if (found) return found.kind || "custom";
    const low = (name || "").toLowerCase();
    if (low.includes("stockfish")) return "stockfish";
    if (low.includes("obsidian")) return "obsidian";
    if (low.includes("berserk")) return "berserk";
    if (low.includes("caissa")) return "caissa";
    if (low.includes("maia")) return "maia";
    if (low.includes("lc0") || low.includes("leela")) return "lc0";
    return "custom";
  }

  const board = new window.ChessBoardWidget(
    $("boardShell"),
    $("chessboard"),
    $("fxLayer"),
    $("userArrowLayer"),
    $("arrowLayer"),
    $("promoModal"),
    onUserBoardMove
  );

  function showToast(msg) {
    const t = $("toast");
    t.textContent = msg;
    t.classList.remove("hidden");
    clearTimeout(showToast._timer);
    showToast._timer = setTimeout(() => t.classList.add("hidden"), 2800);
  }

  async function apiGet(url) {
    const res = await fetch(url);
    return res.json();
  }

  async function apiPost(url, data) {
    const res = await fetch(url, {
      method: "POST",
      headers: { "Content-Type": "application/json" },
      body: JSON.stringify(data)
    });
    return res.json();
  }

  function currentFen() {
    if (state.ply === 0) return state.startFen;
    return state.moves[state.ply - 1].fen;
  }

  function applyMoveToFenLocal(fen, mv) {
    if (!fen || !mv || !mv.uci || mv.uci.length < 4) return null;
    const parts = fen.trim().split(/\s+/);
    if (parts.length < 4) return null;
    const ranks = parts[0].split("/");
    if (ranks.length !== 8) return null;
    const grid = {};
    for (let r = 0; r < 8; r++) {
      let f = 0;
      for (const ch of ranks[r]) {
        if (ch >= "1" && ch <= "8") f += Number(ch);
        else { grid["abcdefgh"[f] + String(8 - r)] = ch; f++; }
      }
    }
    const from = mv.uci.slice(0, 2);
    const to = mv.uci.slice(2, 4);
    const promo = mv.promo || (mv.uci.length > 4 ? mv.uci[4] : "");
    const piece = grid[from];
    if (!piece) return null;

    const stm = parts[1];
    const castling = parts[2] || "-";
    const ep = parts[3] || "-";
    let half = Number(parts[4] || 0);
    let full = Number(parts[5] || 1);

    const pt = piece.toLowerCase();
    const isCapture = Boolean(grid[to]) || (pt === "p" && to === ep);

    if (pt === "p" && to === ep && !grid[to]) {
      delete grid[to[0] + from[1]];
    }

    if (pt === "k") {
      const fFrom = from.charCodeAt(0) - 97;
      const fTo = to.charCodeAt(0) - 97;
      if (Math.abs(fTo - fFrom) === 2) {
        const rkFrom = (fTo > fFrom ? "h" : "a") + from[1];
        const rkTo = (fTo > fFrom ? "f" : "d") + from[1];
        if (grid[rkFrom]) {
          grid[rkTo] = grid[rkFrom];
          delete grid[rkFrom];
        }
      }
    }

    delete grid[from];
    grid[to] = promo ? (stm === "w" ? promo.toUpperCase() : promo.toLowerCase()) : piece;

    let nextCastle = castling === "-" ? "" : castling;
    if (nextCastle) {
      if (piece === "K") nextCastle = nextCastle.replace(/[KQ]/g, "");
      if (piece === "k") nextCastle = nextCastle.replace(/[kq]/g, "");
      if (from === "h1" || to === "h1") nextCastle = nextCastle.replace("K", "");
      if (from === "a1" || to === "a1") nextCastle = nextCastle.replace("Q", "");
      if (from === "h8" || to === "h8") nextCastle = nextCastle.replace("k", "");
      if (from === "a8" || to === "a8") nextCastle = nextCastle.replace("q", "");
    }
    if (!nextCastle) nextCastle = "-";

    let nextEp = "-";
    if (pt === "p" && Math.abs(Number(to[1]) - Number(from[1])) === 2) {
      nextEp = from[0] + String((Number(from[1]) + Number(to[1])) / 2);
    }

    half = (pt === "p" || isCapture) ? 0 : (half + 1);
    if (stm === "b") full += 1;
    const nextStm = stm === "w" ? "b" : "w";

    const outRanks = [];
    for (let r = 8; r >= 1; r--) {
      let row = "";
      let empty = 0;
      for (let f = 0; f < 8; f++) {
        const p = grid["abcdefgh"[f] + String(r)];
        if (!p) empty++;
        else {
          if (empty > 0) { row += String(empty); empty = 0; }
          row += p;
        }
      }
      if (empty > 0) row += String(empty);
      outRanks.push(row);
    }
    return `${outRanks.join("/")} ${nextStm} ${nextCastle} ${nextEp} ${half} ${full}`;
  }

  function isGameOver() {
    return Boolean(state.checkmate || state.stalemate || state.insufficient || state.threefold || state.fiftyMove || state.timeoutSide);
  }

  function formatClockMs(ms) {
    const safe = Math.max(0, Math.floor(ms));
    const totalSec = safe / 1000;
    if (totalSec < 10) {
      const m = Math.floor(totalSec / 60);
      const s = Math.floor(totalSec % 60);
      const d = Math.floor((safe % 1000) / 100);
      return `${m}:${String(s).padStart(2, "0")}.${d}`;
    }
    const mins = Math.floor(totalSec / 60);
    const secs = Math.floor(totalSec % 60);
    return `${mins}:${String(secs).padStart(2, "0")}`;
  }

  function renderClockDisplays(thinkingSide = null) {
    const stm = currentFen().split(" ")[1];
    const renderSide = (side, el) => {
      if (state.clock.enabled && state.playMode) {
        const ms = side === "w" ? state.clock.wMs : state.clock.bMs;
        const active = !isGameOver() && stm === side;
        const low = ms > 0 && ms < 10000;
        const thinkTxt = thinkingSide === side ? " ..." : "";
        el.innerHTML = `<span class="clock-pill${active ? " active" : ""}${low ? " low" : ""}">${formatClockMs(ms)}${thinkTxt}</span>`;
      } else {
        el.textContent = thinkingSide === side ? "Thinking..." : "";
      }
    };
    renderSide(board.flipped ? "w" : "b", $("topPlayerMeta"));
    renderSide(board.flipped ? "b" : "w", $("bottomPlayerMeta"));
  }

  function stopPlayClock() {
    if (state.clock.timerId) {
      clearInterval(state.clock.timerId);
      state.clock.timerId = null;
    }
    state.clock.running = false;
    state.clock.enabled = false;
    state.timeoutSide = null;
    if (!state.eveMode) {
      $("topPlayerMeta").textContent = "";
      $("bottomPlayerMeta").textContent = "";
    }
  }

  function startPlayClock(baseSec, incSec) {
    stopPlayClock();
    if (!baseSec || baseSec <= 0) return;
    state.clock.enabled = true;
    state.clock.wMs = baseSec * 1000;
    state.clock.bMs = baseSec * 1000;
    state.clock.incMs = (incSec || 0) * 1000;
    state.clock.running = true;
    state.clock.lastTick = performance.now();
    renderClockDisplays();
    state.clock.timerId = setInterval(() => {
      if (!state.playMode || !state.clock.running || isGameOver()) {
        if (state.clock.timerId) { clearInterval(state.clock.timerId); state.clock.timerId = null; }
        return;
      }
      const now = performance.now();
      const dt = Math.max(0, now - state.clock.lastTick);
      state.clock.lastTick = now;
      const stm = currentFen().split(" ")[1];
      if (stm === "w") state.clock.wMs = Math.max(0, state.clock.wMs - dt);
      else state.clock.bMs = Math.max(0, state.clock.bMs - dt);

      if ((stm === "w" ? state.clock.wMs : state.clock.bMs) <= 0) {
        state.timeoutSide = stm;
        state.clock.running = false;
        state.legalMoves = [];
        board.setPremoveMode(null);
        board.setState({ fen: currentFen(), legalMoves: [], lastMove: board.lastMove, inCheck: state.inCheck, badge: board.badge, animate: false });
        renderClockDisplays();
        updateGameBanner();
        setTimeoutReaction(stm === state.humanSide);
        if (window.ChessSounds) window.ChessSounds.play("gameover");
        showToast(stm === state.humanSide ? "Time out — you lost on time" : "Time out — you won on time!");
        return;
      }
      renderClockDisplays();
    }, 100);
  }

  function creditClockIncrement(movedSide) {
    if (!state.playMode || !state.clock.enabled || state.clock.incMs <= 0) return;
    if (movedSide === "w") state.clock.wMs += state.clock.incMs;
    else state.clock.bMs += state.clock.incMs;
    state.clock.lastTick = performance.now();
    renderClockDisplays();
  }

  function updateEvalVisibility() {
    if (state.playMode) {
      $("vertEvalBar").classList.toggle("hidden", !state.playShowEvalBar);
      $("evalPanel").classList.toggle("hidden", !state.playShowEvalGraph);
    } else {
      $("vertEvalBar").classList.remove("hidden");
      $("evalPanel").classList.remove("hidden");
    }
  }

  function clearPendingGuidedMove() {
    state.pendingMove = null;
    $("guidedPrompt").classList.add("hidden");
    $("guidedPrompt").textContent = "";
  }

  function setGuidedPrompt(info) {
    state.pendingMove = info;
    const el = $("guidedPrompt");
    const evalStr = info.evalDisplay ? ` (${info.evalDisplay})` : "";
    const icon = engineIconHtml(info.engineKind || engineKindByIdOrName("", info.engineName));
    el.innerHTML = `<span class="inline-eng-label">${icon} <span>${escapeHtml(info.sideLabel)} [${escapeHtml(info.engineName)}]: ${escapeHtml(info.san)}${escapeHtml(evalStr)} — play this move on the board</span></span>`;
    el.classList.remove("hidden");
    board.setArrows([{
      from: info.uci.slice(0, 2),
      to: info.uci.slice(2, 4),
      color: "#10b981",
      opacity: 0.68,
      width: 15
    }]);
  }

  function stopMatchLoops() {
    state.eveRunning = false;
    state.evePaused = false;
    clearTimeout(state.eveTimer);
    clearPendingGuidedMove();
    stopPlayClock();
    board.setPremoveMode(null);
  }

  let booted = false;

  function switchView(viewName, skipSaveLast = false) {
    if (!viewName) return;
    const prevView = state.view;
    if (prevView !== viewName) {
      if (state.editorActive) setEditorActive(false);
      if (prevView === "play" && state.playMode) savePlaySession();
      if (prevView === "eve" && state.eveMode) saveEveSession();
    }

    state.view = viewName;
    document.querySelectorAll(".rail-btn[data-view], .mode-tab[data-view]").forEach((el) => {
      el.classList.toggle("active", el.dataset.view === viewName);
    });
    document.querySelectorAll(".context-panel").forEach((panel) => {
      panel.classList.toggle("hidden", panel.dataset.panel !== viewName);
    });

    const isFullMyGames = viewName === "mygames";
    const isFullEngines = viewName === "engines";
    const showBoardWorkspace = !isFullMyGames && !isFullEngines;

    $("boardWorkspace").classList.toggle("hidden", !showBoardWorkspace);
    $("boardTopbarActions").classList.toggle("hidden", !showBoardWorkspace);
    if ($("btnClearBoard")) $("btnClearBoard").classList.toggle("hidden", viewName !== "analysis");
    if ($("btnBoardEditor")) $("btnBoardEditor").classList.toggle("hidden", viewName !== "analysis");

    $("myGamesPage").classList.toggle("hidden", !isFullMyGames);
    $("enginesPage").classList.toggle("hidden", !isFullEngines);

    const titles = {
      analysis: "Multi-Engine Analysis",
      mygames: "My Games Database",
      play: "Me vs Engine",
      eve: "Engine vs Engine",
      openings: "Openings Explorer",
      endgames: "Endgame Drills",
      mistakes: "My Mistakes Trainer",
      engines: "Engines & Models"
    };
    $("topbarSubtitle").textContent = titles[viewName] || "Chess Studio";

    if (booted && !skipSaveLast) {
      apiPost("/api/settings", { last_page: viewName }).catch(() => {});
    }

    if (viewName !== "play" && state.playMode) {
      state.playMode = false;
      clearPendingGuidedMove();
      stopPlayClock();
      board.setPremoveMode(null);
      updateEvalVisibility();
    }
    if (viewName !== "eve" && state.eveMode) {
      state.eveMode = false;
      state.eveRunning = false;
      state.evePaused = true;
      stopMatchLoops();
    }
    if (viewName !== "mistakes") {
      state.activePuzzle = null;
    }
    syncResumeButtons();
    renderCoachBubble();
    if (isFullMyGames) {
      ensureWorldMapLoaded().then(() => renderMyGames());
    } else if (isFullEngines) {
      renderEngines();
    } else if (viewName === "mistakes") {
      updateEvalVisibility();
      loadMistakePuzzles();
    } else if (viewName === "analysis" || viewName === "openings" || viewName === "endgames") {
      updateEvalVisibility();
      syncPosition(true);
    } else if (viewName === "play" || viewName === "eve") {
      updateEvalVisibility();
    }
  }

  async function syncPosition(triggerEngine = true, animate = true) {
    const fen = currentFen();
    const uciList = state.moves.slice(0, state.ply).map((m) => m.uci);
    const allowPlayEval = state.playMode && (state.playShowEvalBar || state.playShowEvalGraph) && fen.split(" ")[1] === state.humanSide;
    const shouldRun = !state.editorActive && triggerEngine && !state.searchPaused && !state.eveMode && (!state.playMode || allowPlayEval);

    const multipvToUse = state.suggMode === "single" ? 1 : state.multipv;
    const targetEngineId = state.suggMode === "single" ? state.singleEngineId : "";

    const data = await apiPost("/api/board/analyze", {
      fen,
      start_fen: state.startFen,
      moves: uciList,
      ply: state.ply,
      multipv: multipvToUse,
      engine_id: targetEngineId,
      threads: 4,
      hash_mb: 128,
      movetime_ms: state.searchMovetimeMs,
      depth_limit: state.depthLimit,
      run_engine: shouldRun
    });

    state.legalMoves = state.editorActive ? [] : (data.legal_moves || []);
    state.inCheck = Boolean(data.in_check);
    state.checkmate = Boolean(data.checkmate);
    state.stalemate = Boolean(data.stalemate);
    state.insufficient = Boolean(data.insufficient);
    state.threefold = Boolean(data.threefold);
    state.fiftyMove = Boolean(data.fifty_move);

    const curMove = state.ply > 0 ? state.moves[state.ply - 1] : null;
    if (curMove && data.commentary) {
      curMove.live_commentary = data.commentary;
    }
    state.coachCustomLine = null;
    const lastMove = curMove ? { from: curMove.uci.slice(0, 2), to: curMove.uci.slice(2, 4) } : null;
    const badge = (shouldShowMoveSymbols() && curMove && curMove.symbol)
      ? { sq: curMove.uci.slice(2, 4), symbol: curMove.symbol, class: curMove.class }
      : null;

    board.setState({
      fen,
      legalMoves: state.legalMoves,
      lastMove,
      inCheck: state.inCheck,
      badge,
      animate
    });

    const allowPremove = state.playMode && state.playControlMode === "auto" && !isGameOver();
    board.setPremoveMode(allowPremove ? state.humanSide : null);

    updateOpeningBanner(data.opening);
    updateGameBanner();
    renderCapturedAndMaterial();
    if (curMove && typeof curMove.win_pct === "number" && curMove.eval_display) {
      updateEvalDisplays(curMove.win_pct, curMove.eval_display);
    }
    renderCoachBubble();
    renderMovesList();
    renderEvalGraph();

    if (state.playMode && state.clock.enabled) {
      renderClockDisplays();
    }
    if (state.view === "openings" && state.openingsSubTab === "tree") {
      refreshOpeningTree();
    }

    if (!state.pendingMove && !state.activePuzzle) {
      renderArrowsFromBestLines();
    }
  }

  const POKE_QUIPS = {
    coach: [
      "Touch a piece! Even grandmasters stared at e4/d4 longer than necessary.",
      "Quick tip: before moving, always check what your opponent's queen and knights are eyeing.",
      "Undefended pieces drop off eventually—give every defender a buddy.",
      "Castle early, activate your rooks, and never capture a poisoned b2/b7 pawn without looking twice!",
      "Need ideas? Click Analyze Match after playing and I'll grade every move.",
      "Play the board, not your opponent's rating!"
    ],
    roast: [
      "Don't poke me—poke a pawn onto the board and let's see some chaos.",
      "You've been staring at this board long enough to calculate mate in 19. Or hang a knight in 1.",
      "Friendly reminder: knights move in an L, bishops move diagonally, and hovering the mouse doesn't win.",
      "Are we playing chess today or admiring the 526376 square shader?",
      "If in doubt, sacrifice an exchange and call it 'compensation.' Works on YouTube.",
      "Sir Blunder-a-Lot reporting for duty. Please play something spicy."
    ]
  };

  function setTimeoutReaction(humanFlagged) {
    state.coachCustomLine = humanFlagged ? {
      mood: "shock",
      tag: "Flagged!",
      fact: "Out of time",
      coach: "Oof, flagged with a good game on the board! Keep an eye on the clock.",
      roast: "Beat the engine's tactics, lost cleanly to your own wrist. Clock wins on TKO!",
      plain: "Flagged — time expired."
    } : {
      mood: "hype",
      tag: "Time Win",
      fact: "Opponent ran out of time",
      coach: "Your speed pressure paid off—opponent ran out of time!",
      roast: "You didn't even have to calculate mate—opponent's CPU melted on the clock!",
      plain: "Opponent ran out of time."
    };
    renderCoachBubble();
  }

  function renderCoachBubble() {
    const bubble = $("coachBubble");
    if (!bubble) return;
    if (state.view !== "analysis" || state.editorActive) {
      bubble.classList.add("hidden");
      return;
    }
    bubble.classList.remove("hidden");

    const setDisplay = (mood, tag, fact, quip) => {
      bubble.className = `coach-bubble mood-${mood || "idle"}${state.coachCollapsed ? " collapsed" : ""}`;
      $("coachTag").textContent = tag || "Sir Blunder-a-Lot";
      $("coachFact").textContent = fact || "";
      $("coachQuip").textContent = quip || "";
      if ($("btnCoachToggleSize")) {
        $("btnCoachToggleSize").textContent = state.coachCollapsed ? "▸" : "▾";
        $("btnCoachToggleSize").title = state.coachCollapsed ? "Expand Coach" : "Minimize Coach";
      }
    };

    const tone = state.coachTone || "coach";
    if (state.coachCustomLine) {
      const c = state.coachCustomLine;
      const line = tone === "plain" ? (c.plain || c.fact || c.coach) : (tone === "roast" ? (c.roast || c.coach) : c.coach);
      setDisplay(c.mood, c.tag, c.fact, line);
      return;
    }

    if (state.view === "mistakes" && state.activePuzzle && !state.puzzleSolved) {
      const pz = state.activePuzzle;
      const line = tone === "roast"
        ? `You played ${pz.san} here... let's pretend that didn't happen and find the real move!`
        : (tone === "plain" ? `Played ${pz.san} (${pz.class}). Find the stronger move.` : `In your real game you played ${pz.san} (${pz.class}). Can you spot what you missed?`);
      setDisplay("sweat", "Puzzle Active", `${pz.mover === "w" ? "White" : "Black"} to move`, line);
      return;
    }

    const curMove = state.ply > 0 ? state.moves[state.ply - 1] : null;
    if (!curMove) {
      const intro = tone === "roast"
        ? "Pieces are lined up and judging you already. Open strong (no fool's mate, please)."
        : (tone === "plain" ? "Starting position ready." : "Make a move or run Match Analysis—I'll call out every fork, trap, and blunder.");
      setDisplay("idle", "Sir Blunder-a-Lot", state.playMode ? "Live Game" : "Ready", intro);
      return;
    }

    if (curMove.class && (curMove.quip_coach || curMove.quip_roast || curMove.reason)) {
      const sym = curMove.symbol ? ` ${curMove.symbol}` : "";
      const tag = `${(curMove.class || "move").toUpperCase()}${sym} · ${curMove.san}`;
      const bestHint = curMove.reason || (curMove.best_san && curMove.best_uci !== curMove.uci ? `Best was ${curMove.best_san}` : "");
      let quip = "";
      if (tone === "plain") {
        quip = bestHint || `${curMove.san} (${curMove.class})`;
      } else if (tone === "roast") {
        quip = curMove.quip_roast || curMove.quip_coach || bestHint;
      } else {
        quip = curMove.quip_coach || curMove.quip_roast || bestHint;
      }
      setDisplay(curMove.mood || "happy", tag, bestHint === quip ? "" : bestHint, quip);
      return;
    }

    if (curMove.live_commentary) {
      const cm = curMove.live_commentary;
      const quip = tone === "plain"
        ? (cm.fact || `${curMove.san}`)
        : (tone === "roast" ? (cm.roast || cm.coach) : (cm.coach || cm.roast));
      setDisplay(cm.mood || "idle", `Live · ${curMove.san}`, cm.fact === quip ? "" : (cm.fact || ""), quip);
      return;
    }

    const quietFallback = tone === "roast"
      ? `${curMove.san}—quiet enough not to wake the engine yet.`
      : (tone === "plain" ? `Played ${curMove.san}.` : `Played ${curMove.san}. Hit Analyze Match anytime for full move grades and commentary!`);
    setDisplay("idle", `Move · ${curMove.san}`, "", quietFallback);
  }

  function updateOpeningBanner(opening) {
    const ecoEl = $("openingEco");
    const nameEl = $("openingName");
    const bookEl = $("openingBookState");
    if (opening && opening.name) {
      ecoEl.textContent = opening.eco || "--";
      nameEl.textContent = opening.name;
      bookEl.textContent = opening.in_book ? "IN BOOK" : "";
    } else if (state.ply === 0) {
      ecoEl.textContent = "--";
      nameEl.textContent = "Starting Position";
      bookEl.textContent = "";
    } else {
      ecoEl.textContent = "CUSTOM";
      nameEl.textContent = "Out of Opening Book";
      bookEl.textContent = "";
    }
  }

  function updateGameBanner() {
    const banner = $("gameStatusBanner");
    if (state.timeoutSide) {
      const winner = state.timeoutSide === "w" ? "Black" : "White";
      banner.textContent = `Time Out — ${winner} wins`;
      banner.classList.remove("hidden");
    } else if (state.checkmate) {
      const winner = currentFen().split(" ")[1] === "w" ? "Black" : "White";
      banner.textContent = `Checkmate — ${winner} wins`;
      banner.classList.remove("hidden");
    } else if (state.stalemate) {
      banner.textContent = "Draw — Stalemate";
      banner.classList.remove("hidden");
    } else if (state.threefold) {
      banner.textContent = "Draw — Threefold Repetition";
      banner.classList.remove("hidden");
    } else if (state.fiftyMove) {
      banner.textContent = "Draw — 50-Move Rule";
      banner.classList.remove("hidden");
    } else if (state.insufficient) {
      banner.textContent = "Draw — Insufficient Material";
      banner.classList.remove("hidden");
    } else {
      banner.classList.add("hidden");
    }
  }

  function applyMoveLocally(mv, nextFen, evalDisplay = null, winPct = null) {
    if (state.ply < state.moves.length) {
      state.moves = state.moves.slice(0, state.ply);
    }
    state.moves.push({
      uci: mv.uci,
      san: mv.san,
      fen: nextFen,
      from: mv.from,
      to: mv.to,
      eval_display: evalDisplay,
      win_pct: winPct
    });
    state.ply = state.moves.length;
    state.pvByEngine = {};
    state.whiteAcc = null;
    state.blackAcc = null;
    $("accuracyRow").classList.add("hidden");
    if (typeof winPct === "number" && evalDisplay) {
      updateEvalDisplays(winPct, evalDisplay);
    }
  }

  function savePlaySession() {
    if (!state.playMode) return;
    if (isGameOver() || state.moves.length === 0) {
      if (isGameOver()) state.savedPlaySession = null;
      return;
    }
    state.savedPlaySession = {
      startFen: state.startFen,
      moves: state.moves.map((m) => ({ ...m })),
      ply: state.ply,
      humanSide: state.humanSide,
      playEngineId: state.playEngineId,
      playControlMode: state.playControlMode,
      eloLimit: state.eloLimit,
      thinkMs: state.thinkMs,
      playShowEvalBar: state.playShowEvalBar,
      playShowEvalGraph: state.playShowEvalGraph,
      whiteName: state.whiteName,
      blackName: state.blackName,
      whiteIconKind: state.whiteIconKind,
      blackIconKind: state.blackIconKind,
      flipped: board.flipped,
      clock: {
        enabled: state.clock.enabled,
        wMs: state.clock.wMs,
        bMs: state.clock.bMs,
        incMs: state.clock.incMs
      }
    };
  }

  function saveEveSession() {
    if (!state.eveMode) return;
    if (isGameOver() || state.moves.length === 0) {
      if (isGameOver()) state.savedEveSession = null;
      return;
    }
    state.savedEveSession = {
      startFen: state.startFen,
      moves: state.moves.map((m) => ({ ...m })),
      ply: state.ply,
      eveWhiteId: state.eveWhiteId,
      eveBlackId: state.eveBlackId,
      eveControlMode: state.eveControlMode,
      eveWhiteElo: state.eveWhiteElo,
      eveBlackElo: state.eveBlackElo,
      eveThinkMs: state.eveThinkMs,
      whiteName: state.whiteName,
      blackName: state.blackName,
      whiteIconKind: state.whiteIconKind,
      blackIconKind: state.blackIconKind,
      flipped: board.flipped
    };
  }

  function syncResumeButtons() {
    const canPlay = Boolean(state.savedPlaySession && state.savedPlaySession.moves.length > 0 && !state.playMode);
    if ($("btnResumePlay")) $("btnResumePlay").classList.toggle("hidden", !canPlay);
    if ($("playResumeNote")) $("playResumeNote").classList.toggle("hidden", !canPlay);

    const canEve = Boolean(state.savedEveSession && state.savedEveSession.moves.length > 0 && !state.eveMode);
    if ($("btnResumeEve")) $("btnResumeEve").classList.toggle("hidden", !canEve);
    if ($("eveResumeNote")) $("eveResumeNote").classList.toggle("hidden", !canEve);
  }

  let classifyChain = Promise.resolve();

  function enqueueMoveClassification(plyIndex, beforeFen, moveUci, engineId = "") {
    const epoch = state.classifyEpoch;
    classifyChain = classifyChain.then(async () => {
      if (epoch !== state.classifyEpoch) return;
      if (state.view === "analysis" && state.searchPaused) return;
      if (state.view === "play" && !(state.playShowEvalBar || state.playShowEvalGraph)) return;
      if (state.view !== "analysis" && state.view !== "play") return;
      const m = state.moves[plyIndex];
      if (!m || m.uci !== moveUci || m.symbol) return;

      const res = await apiPost("/api/move/classify", {
        before_fen: beforeFen,
        uci: moveUci,
        engine_id: engineId,
        ply: plyIndex + 1,
        movetime_ms: 95
      });
      if (!res || !res.ok || epoch !== state.classifyEpoch) return;
      const target = state.moves[plyIndex];
      if (!target || target.uci !== moveUci) return;

      target.class = res.class || "good";
      target.symbol = res.symbol || "";
      if (res.eval_display) target.eval_display = res.eval_display;
      if (typeof res.win_pct === "number") target.win_pct = res.win_pct;
      if (res.best_uci) target.best_uci = res.best_uci;
      if (res.best_san) target.best_san = res.best_san;
      if (res.reason) target.reason = res.reason;
      if (res.mood) target.mood = res.mood;
      if (res.quip_coach) target.quip_coach = res.quip_coach;
      if (res.quip_roast) target.quip_roast = res.quip_roast;

      if (shouldShowMoveSymbols()) {
        renderMovesList();
        renderEvalGraph();
        if (state.ply === plyIndex + 1) {
          board.setBadge(target.symbol ? { sq: target.uci.slice(2, 4), symbol: target.symbol, class: target.class } : null);
          if (state.view === "analysis") renderCoachBubble();
        }
      }
      if (state.view === "analysis" && !state.searchPaused && !state.editorActive) {
        await apiPost("/api/board/analyze", {
          fen: currentFen(),
          start_fen: state.startFen,
          moves: state.moves.slice(0, state.ply).map((x) => x.uci),
          ply: state.ply,
          multipv: state.suggMode === "single" ? 1 : state.multipv,
          engine_id: state.suggMode === "single" ? state.singleEngineId : "",
          threads: 4,
          hash_mb: 128,
          movetime_ms: state.searchMovetimeMs,
          depth_limit: state.depthLimit,
          run_engine: true
        });
      }
    }).catch(() => {});
  }

  async function commitMoveOnBoard(mv) {
    const beforeFen = currentFen();
    let uci = mv.uci;
    let san = mv.san || "";
    let nextFen = applyMoveToFenLocal(beforeFen, mv);

    if (!nextFen || !san) {
      const nextMoves = state.moves.slice(0, state.ply).map((m) => m.uci).concat([mv.uci]);
      const parsed = await apiPost("/api/pgn/parse", {
        pgn: `[FEN "${state.startFen}"]\n` + nextMoves.join(" ")
      });
      const last = parsed.moves && parsed.moves[parsed.moves.length - 1];
      if (!last) return false;
      uci = last.uci;
      san = last.san;
      nextFen = last.fen;
    }

    const from = uci.slice(0, 2);
    const to = uci.slice(2, 4);
    const promo = mv.promo || (uci.length > 4 ? uci[4] : undefined);
    const evalDisp = state.pendingMove && state.pendingMove.uci === uci ? state.pendingMove.evalDisplay : null;
    const winPct = state.pendingMove && state.pendingMove.uci === uci ? state.pendingMove.winPct : null;

    applyMoveLocally({ uci, san, from, to, promo }, nextFen, evalDisp, winPct);
    clearPendingGuidedMove();
    state.legalMoves = [];
    // Instant 0ms board transition & animation before syncing engine/legal_moves in background
    board.setState({
      fen: nextFen,
      legalMoves: [],
      lastMove: { from, to, promo, fromPremove: Boolean(mv.fromPremove) },
      inCheck: san.endsWith("+") || san.endsWith("#"),
      badge: null,
      animate: true
    });
    const allowPmNow = state.playMode && state.playControlMode === "auto" && !isGameOver();
    board.setPremoveMode(allowPmNow ? state.humanSide : null);
    renderMovesList();
    renderCapturedAndMaterial();

    const plyIdx = state.moves.length - 1;
    await syncPosition(!state.eveMode, false);
    if (state.view === "analysis" && !state.searchPaused) {
      enqueueMoveClassification(plyIdx, beforeFen, uci, "");
    } else if (state.playMode && (state.playShowEvalBar || state.playShowEvalGraph)) {
      setTimeout(() => enqueueMoveClassification(plyIdx, beforeFen, uci, state.playEngineId), 20);
    }
    if (state.playMode) savePlaySession();
    return true;
  }

  async function onUserBoardMove(mv) {
    if (isGameOver()) {
      showToast("Game over — start a new game to play again");
      return;
    }

    if (state.view === "mistakes" && state.activePuzzle && !state.puzzleSolved) {
      const pz = state.activePuzzle;
      const fb = $("mistakeFeedback");
      if (mv.uci === pz.best_uci) {
        state.puzzleSolved = true;
        await commitMoveOnBoard(mv);
        fb.className = "mistake-feedback ok";
        fb.innerHTML = `<strong>Solved!</strong> Best was <strong>${escapeHtml(pz.best_san)}</strong>.${pz.reason ? " " + escapeHtml(pz.reason) : ""}`;
        state.coachCustomLine = {
          mood: "hype",
          tag: "Puzzle Solved!",
          fact: `Best: ${pz.best_san}`,
          coach: `BOOM! You spotted ${pz.best_san} right on cue—that turns the tables completely!`,
          roast: `Look at you learning from past trauma with ${pz.best_san}!! Redemption arc complete.`,
          plain: pz.reason || `Solved with ${pz.best_san}.`
        };
        renderCoachBubble();
        if (window.ChessSounds) window.ChessSounds.play("promote");
        if (Array.isArray(pz.best_pv) && pz.best_pv.length > 1) {
          const cont = pz.best_pv[1];
          board.setArrows([{ from: cont.slice(0, 2), to: cont.slice(2, 4), color: "#22d3ee", opacity: 0.65, width: 13 }]);
        }
      } else {
        if (window.ChessSounds) window.ChessSounds.play("error");
        fb.className = "mistake-feedback err";
        fb.textContent = `Not quite — ${mv.san || mv.uci} isn't the strongest move here. Try again or click Solution.`;
        state.coachCustomLine = {
          mood: "shock",
          tag: "Wrong Try",
          fact: `${mv.san || mv.uci} missed the tactic`,
          coach: `Close, but ${mv.san || mv.uci} lets them survive—peek for a sharper check or capture!`,
          roast: `Wait... ${mv.san || mv.uci}?! You're trying to fix the blunder, not write a sequel!`,
          plain: `${mv.san || mv.uci} is not the best move.`
        };
        await syncPosition(false, false);
        renderCoachBubble();
      }
      return;
    }

    if (state.pendingMove) {
      if (mv.uci !== state.pendingMove.uci) {
        showToast(`Play the shown engine move: ${state.pendingMove.san}`);
        return;
      }
      const ok = await commitMoveOnBoard(mv);
      if (!ok) return;
      if (state.eveMode && state.eveRunning && !state.evePaused && !isGameOver()) {
        await runNextEveTurn();
      }
      return;
    }

    if (state.eveMode) {
      if (state.eveControlMode === "auto") return;
      return;
    }

    const moverBefore = currentFen().split(" ")[1];
    if (state.playMode && moverBefore !== state.humanSide) {
      return;
    }

    const ok = await commitMoveOnBoard(mv);
    if (!ok) return;

    if (state.playMode) {
      creditClockIncrement(moverBefore);
      if (isGameOver()) {
        if (window.ChessSounds) window.ChessSounds.play("gameover");
        return;
      }
      await triggerEngineReply();
    }
  }

  async function triggerEngineReply() {
    if (isGameOver()) return;
    const stm = currentFen().split(" ")[1];
    if (stm === state.humanSide) return;

    renderClockDisplays(stm);

    const res = await apiPost("/api/play/move", {
      fen: currentFen(),
      engine_id: state.playEngineId,
      movetime_ms: state.thinkMs,
      elo_limit: state.eloLimit >= 3100 ? 0 : state.eloLimit,
      skill_level: Math.round(((state.eloLimit - 800) / 2200) * 20)
    });
    renderClockDisplays();

    if (!state.playMode || isGameOver()) return;
    if (!res.ok) {
      showToast(res.error || "Engine move failed");
      return;
    }

    if (state.playControlMode === "manual") {
      setGuidedPrompt({
        uci: res.uci,
        san: res.san,
        engineName: res.engine_name || "Engine",
        sideLabel: stm === "w" ? "White Engine" : "Black Engine",
        evalDisplay: res.eval_display || "",
        winPct: typeof res.win_pct === "number" ? res.win_pct : null
      });
      return;
    }

    const beforeEngineFen = currentFen();
    const botFrom = res.uci.slice(0, 2);
    const botTo = res.uci.slice(2, 4);
    const botPromo = res.uci.length > 4 ? res.uci[4] : undefined;
    applyMoveLocally({
      uci: res.uci,
      san: res.san,
      from: botFrom,
      to: botTo,
      promo: botPromo
    }, res.fen, res.eval_display || null, typeof res.win_pct === "number" ? res.win_pct : null);
    creditClockIncrement(stm);

    const botLegal = Array.isArray(res.legal_moves) ? res.legal_moves : null;
    if (botLegal) {
      state.legalMoves = botLegal;
      state.inCheck = Boolean(res.in_check);
      state.checkmate = Boolean(res.checkmate);
      state.stalemate = Boolean(res.stalemate);
      state.insufficient = Boolean(res.insufficient);
    }

    // Validate queued premove BEFORE rendering res.fen so invalid premoves snap back cleanly
    // and valid premoves stay previewed without flickering backward while bot's move lands!
    let queuedPremoveMove = null;
    if (board.hasPremoves() && botLegal && res.fen.split(" ")[1] === state.humanSide && !res.checkmate && !res.stalemate) {
      const pm = board.premoves[0];
      const matches = botLegal.filter((m) => m.from === pm.from && m.to === pm.to && (!pm.promo || m.promo === pm.promo));
      if (matches.length > 0) {
        queuedPremoveMove = matches.find((m) => m.promo === "q") || matches[0];
      } else {
        board.clearPremove();
      }
    } else if (board.hasPremoves() && (res.checkmate || res.stalemate || res.insufficient)) {
      board.clearPremove();
    }

    board.setState({
      fen: res.fen,
      legalMoves: state.legalMoves,
      lastMove: { from: botFrom, to: botTo, promo: botPromo },
      inCheck: state.inCheck || (res.san || "").endsWith("+") || (res.san || "").endsWith("#"),
      badge: null,
      animate: true
    });
    renderMovesList();
    renderCapturedAndMaterial();
    const botPlyIdx = state.moves.length - 1;
    if (queuedPremoveMove && state.playMode && !isGameOver() && currentFen().split(" ")[1] === state.humanSide) {
      if (state.playShowEvalBar || state.playShowEvalGraph) {
        enqueueMoveClassification(botPlyIdx, beforeEngineFen, res.uci, state.playEngineId);
      }
      savePlaySession();
      board.shiftPremove();
      setTimeout(() => {
        if (state.playMode && !isGameOver() && currentFen().split(" ")[1] === state.humanSide) {
          onUserBoardMove({ ...queuedPremoveMove, fromPremove: true });
        }
      }, 65);
      return;
    }

    await syncPosition(true, false);
    if (state.playMode && (state.playShowEvalBar || state.playShowEvalGraph)) {
      enqueueMoveClassification(botPlyIdx, beforeEngineFen, res.uci, state.playEngineId);
    }
    savePlaySession();

    if (isGameOver()) {
      state.savedPlaySession = null;
      board.setPremoveMode(null);
      if (window.ChessSounds) window.ChessSounds.play("gameover");
      return;
    }

    // Fallback check if botLegal wasn't present
    if (board.hasPremoves() && currentFen().split(" ")[1] === state.humanSide) {
      const pm = board.premoves[0];
      const matches = state.legalMoves.filter((m) => m.from === pm.from && m.to === pm.to && (!pm.promo || m.promo === pm.promo));
      if (matches.length > 0) {
        const chosen = matches.find((m) => m.promo === "q") || matches[0];
        board.shiftPremove();
        onUserBoardMove({ ...chosen, fromPremove: true });
      } else {
        board.clearPremove();
      }
    }
  }

  async function runNextEveTurn() {
    if (!state.eveMode || !state.eveRunning || state.evePaused) return;
    if (isGameOver()) {
      state.eveRunning = false;
      showToast("Engine match finished");
      return;
    }
    if (state.pendingMove) return;

    const stm = currentFen().split(" ")[1];
    const isWhite = stm === "w";
    const engineId = isWhite ? state.eveWhiteId : state.eveBlackId;
    const elo = isWhite ? state.eveWhiteElo : state.eveBlackElo;
    const metaEl = (isWhite !== board.flipped) ? $("bottomPlayerMeta") : $("topPlayerMeta");
    metaEl.textContent = "Thinking...";

    const res = await apiPost("/api/play/move", {
      fen: currentFen(),
      engine_id: engineId,
      movetime_ms: state.eveThinkMs,
      elo_limit: elo >= 3100 ? 0 : elo,
      skill_level: elo >= 3100 ? 20 : Math.round(((elo - 800) / 2200) * 20)
    });
    metaEl.textContent = "";

    if (!state.eveMode || !state.eveRunning) return;
    if (!res.ok) {
      state.eveRunning = false;
      showToast(res.error || "Engine move failed");
      return;
    }

    if (state.eveControlMode === "manual") {
      setGuidedPrompt({
        uci: res.uci,
        san: res.san,
        engineName: res.engine_name || (isWhite ? "White" : "Black"),
        sideLabel: isWhite ? "White" : "Black",
        evalDisplay: res.eval_display || "",
        winPct: typeof res.win_pct === "number" ? res.win_pct : null
      });
      return;
    }

    const eveFrom = res.uci.slice(0, 2);
    const eveTo = res.uci.slice(2, 4);
    const evePromo = res.uci.length > 4 ? res.uci[4] : undefined;
    applyMoveLocally({
      uci: res.uci,
      san: res.san,
      from: eveFrom,
      to: eveTo,
      promo: evePromo
    }, res.fen, res.eval_display || null, typeof res.win_pct === "number" ? res.win_pct : null);
    board.setState({
      fen: res.fen,
      legalMoves: [],
      lastMove: { from: eveFrom, to: eveTo, promo: evePromo },
      inCheck: (res.san || "").endsWith("+") || (res.san || "").endsWith("#"),
      badge: null,
      animate: true
    });
    renderMovesList();
    renderCapturedAndMaterial();
    await syncPosition(false, false);
    saveEveSession();
    if (isGameOver()) state.savedEveSession = null;

    if (state.eveMode && state.eveRunning && !state.evePaused && !isGameOver()) {
      state.eveTimer = setTimeout(runNextEveTurn, 180);
    } else if (isGameOver()) {
      state.eveRunning = false;
    }
  }

  function renderMovesList() {
    const container = $("movesList");
    if (state.moves.length === 0) {
      container.innerHTML = `<div class="empty-state">Drag or click a piece to move, right-drag to draw arrows.</div>`;
      return;
    }

    const startStm = state.startFen.split(" ")[1];
    const startNum = Number(state.startFen.split(" ")[5] || 1);
    const rows = [];
    let idx = 0;

    if (startStm === "b" && state.moves.length > 0) {
      rows.push({ num: startNum, white: null, black: { ...state.moves[0], ply: 1 } });
      idx = 1;
    }

    let moveNum = startStm === "b" ? startNum + 1 : startNum;
    while (idx < state.moves.length) {
      const w = { ...state.moves[idx], ply: idx + 1 };
      const b = idx + 1 < state.moves.length ? { ...state.moves[idx + 1], ply: idx + 2 } : null;
      rows.push({ num: moveNum++, white: w, black: b });
      idx += 2;
    }

    container.innerHTML = "";
    rows.forEach((r) => {
      const rowEl = document.createElement("div");
      rowEl.className = "move-row";

      const numEl = document.createElement("div");
      numEl.className = "move-num";
      numEl.textContent = `${r.num}.`;
      rowEl.appendChild(numEl);

      [r.white, r.black].forEach((m) => {
        const cell = document.createElement("div");
        if (!m) {
          cell.className = "move-cell";
          rowEl.appendChild(cell);
          return;
        }
        cell.className = "move-cell" + (m.ply === state.ply ? " active" : "");
        if (m.reason) {
          cell.title = m.reason;
        } else if (m.best_san && m.best_uci !== m.uci) {
          cell.title = `Best was ${m.best_san}`;
        }
        const sanSpan = document.createElement("span");
        sanSpan.textContent = m.san;
        cell.appendChild(sanSpan);

        const showSym = shouldShowMoveSymbols();
        if (showSym && m.symbol) {
          const tag = document.createElement("span");
          tag.className = `cls-tag cls-${m.class || "good"}`;
          tag.textContent = m.symbol;
          cell.appendChild(tag);
        }

        cell.addEventListener("click", () => jumpToPly(m.ply));
        rowEl.appendChild(cell);
      });

      container.appendChild(rowEl);
    });

    const activeCell = container.querySelector(".move-cell.active");
    if (activeCell && container.clientHeight > 0) {
      // Adjust only the moves list container — never scroll the outer viewport.
      const cRect = container.getBoundingClientRect();
      const aRect = activeCell.getBoundingClientRect();
      if (aRect.top < cRect.top) {
        container.scrollTop -= (cRect.top - aRect.top);
      } else if (aRect.bottom > cRect.bottom) {
        container.scrollTop += (aRect.bottom - cRect.bottom);
      }
    }
  }

  async function jumpToPly(ply) {
    const clamped = Math.max(0, Math.min(ply, state.moves.length));
    if (clamped === state.ply && state.legalMoves.length > 0) return;
    clearPendingGuidedMove();
    state.ply = clamped;
    state.pvByEngine = {};
    await syncPosition(!state.eveMode, false);
  }

  let pvRafPending = false;
  function scheduleBestLinesRender() {
    if (pvRafPending) return;
    pvRafPending = true;
    const raf = window.requestAnimationFrame || ((cb) => setTimeout(cb, 16));
    raf(() => {
      pvRafPending = false;
      renderBestLines();
    });
  }

  function renderBestLines() {
    const listEl = $("linesList");
    let snapshots = Object.values(state.pvByEngine);
    if (state.suggMode === "single" && state.singleEngineId) {
      snapshots = snapshots.filter((s) => s.engine_id === state.singleEngineId);
    }

    if (snapshots.length === 0) {
      const activeCount = state.engines.filter((e) => e.active).length;
      $("engineStats").textContent = (activeCount > 0 || state.singleEngineId) ? "Waiting for engine output..." : "No active engine";
      listEl.innerHTML = (activeCount > 0 || state.singleEngineId)
        ? `<div class="empty-state">Calculating lines...</div>`
        : `<div class="empty-state">Add or activate an engine in <strong>Engines & Models</strong> to stream live lines.</div>`;
      return;
    }

    const primary = snapshots[0];
    const npsK = primary.nps ? `${Math.round(primary.nps / 1000)}k nps` : "";
    $("engineStats").textContent = `Depth ${primary.depth} ${npsK ? "· " + npsK : ""}`;

    const maxLines = state.suggMode === "single" ? 1 : state.multipv;

    listEl.innerHTML = "";
    snapshots.forEach((snap) => {
      const kind = engineKindByIdOrName(snap.engine_id, snap.engine_name);
      const hdr = document.createElement("div");
      hdr.className = "engine-group-header";
      hdr.innerHTML = `<span class="inline-eng-label">${engineIconHtml(kind)}<span>${escapeHtml(snap.engine_name)}</span></span><span>d${snap.depth}</span>`;
      listEl.appendChild(hdr);

      (snap.lines || []).slice(0, maxLines).forEach((line) => {
        const row = document.createElement("div");
        row.className = "pv-row";

        const scoreEl = document.createElement("div");
        const isPos = line.is_mate ? line.score > 0 : line.score >= 0;
        scoreEl.className = `pv-score ${line.score === 0 && !line.is_mate ? "" : isPos ? "pos" : "neg"}`;
        scoreEl.textContent = line.display;

        const movesEl = document.createElement("div");
        movesEl.className = "pv-moves";
        const sans = state.suggMode === "single" ? (line.san || []).slice(0, 1) : (line.san || []);
        if (sans.length > 0) {
          const first = document.createElement("span");
          first.className = "pv-first";
          first.textContent = sans[0] + " ";
          movesEl.appendChild(first);
          if (sans.length > 1) {
            movesEl.appendChild(document.createTextNode(sans.slice(1).join(" ")));
          }
        }
        if (line.motif) {
          const mp = document.createElement("span");
          mp.className = "pv-motif-pill";
          mp.textContent = line.motif;
          movesEl.appendChild(mp);
        }

        row.appendChild(scoreEl);
        row.appendChild(movesEl);

        row.addEventListener("mouseenter", () => {
          if (line.uci && line.uci.length > 0) {
            const u = line.uci[0];
            board.setArrows([{ from: u.slice(0, 2), to: u.slice(2, 4), color: "#22d3ee", opacity: 0.65, width: 14 }]);
          }
        });
        row.addEventListener("mouseleave", () => {
          if (!state.pendingMove) renderArrowsFromBestLines();
        });
        row.addEventListener("click", () => {
          if (line.uci && line.uci.length > 0) {
            const u = line.uci[0];
            const found = state.legalMoves.find((m) => m.uci === u);
            if (found) onUserBoardMove(found);
          }
        });

        listEl.appendChild(row);
      });
    });

    if (primary.lines && primary.lines[0]) {
      const top = primary.lines[0];
      updateEvalDisplays(top.win_pct, top.display);
    }
    if (!state.pendingMove) {
      renderArrowsFromBestLines();
    }
  }

  function renderArrowsFromBestLines() {
    if (state.pendingMove) return;
    if (state.playMode && !state.playShowEvalBar && !state.playShowEvalGraph) {
      board.setArrows([]);
      return;
    }

    const arrows = [];

    // During analyzed match review, show translucent green best-move arrow if current move wasn't best
    const curMove = state.ply > 0 ? state.moves[state.ply - 1] : null;
    if (curMove && curMove.best_uci && curMove.best_uci.length >= 4 && curMove.best_uci !== curMove.uci) {
      arrows.push({
        from: curMove.best_uci.slice(0, 2),
        to: curMove.best_uci.slice(2, 4),
        color: "#10b981",
        opacity: 0.45,
        width: 14
      });
    }

    let snapshots = Object.values(state.pvByEngine);
    if (state.suggMode === "single" && state.singleEngineId) {
      snapshots = snapshots.filter((s) => s.engine_id === state.singleEngineId);
    }

    const palette = ["#22d3ee", "#10b981", "#a78bfa"];
    const opacities = [0.46, 0.28, 0.2];
    if (snapshots.length === 1 && state.suggMode === "multi") {
      (snapshots[0].lines || []).slice(0, 3).forEach((ln, idx) => {
        if (ln.uci && ln.uci[0]) {
          arrows.push({
            from: ln.uci[0].slice(0, 2),
            to: ln.uci[0].slice(2, 4),
            color: palette[idx % palette.length],
            opacity: opacities[idx] ?? 0.2,
            width: idx === 0 ? 13 : 10
          });
        }
      });
    } else {
      snapshots.forEach((snap, sIdx) => {
        const top = snap.lines && snap.lines[0];
        if (top && top.uci && top.uci[0]) {
          arrows.push({
            from: top.uci[0].slice(0, 2),
            to: top.uci[0].slice(2, 4),
            color: palette[sIdx % palette.length],
            opacity: sIdx === 0 ? 0.48 : 0.3,
            width: sIdx === 0 ? 13 : 10
          });
        }
      });
    }

    board.setArrows(arrows);
  }

  function updateEvalDisplays(whiteWinPct, displayStr) {
    state.lastEvalWinPct = whiteWinPct;
    state.lastEvalDisplay = displayStr;
    const bar = $("vertEvalBar");
    if (bar) bar.classList.toggle("flipped", board.flipped);
    const pct = Math.max(2, Math.min(98, whiteWinPct));
    $("vertEvalBlack").style.height = `${100 - pct}%`;
    $("vertEvalNum").textContent = displayStr;
  }

  function renderEvalGraph() {
    const svg = $("evalGraphSvg");
    const pts = state.moves.filter((m) => typeof m.win_pct === "number");
    if (pts.length === 0) {
      svg.innerHTML = `<line x1="0" y1="55" x2="300" y2="55" stroke="#273545" stroke-width="1" stroke-dasharray="3,3"/>`;
      return;
    }

    const w = 300;
    const h = 110;
    const rawVals = [50, ...state.moves.map((m) => (typeof m.win_pct === "number" ? m.win_pct : 50))];
    const vals = board.flipped ? rawVals.map((wp) => 100 - wp) : rawVals;
    const stepX = vals.length > 1 ? w / (vals.length - 1) : w;

    let lineD = "";
    vals.forEach((wp, i) => {
      const x = i * stepX;
      const y = h - (wp / 100) * h;
      lineD += (i === 0 ? `M ${x} ${y}` : ` L ${x} ${y}`);
    });
    const areaD = `${lineD} L ${w} ${h} L 0 ${h} Z`;
    const curX = state.ply * stepX;
    const curY = h - (vals[state.ply] / 100) * h;

    svg.innerHTML = `
      <defs>
        <linearGradient id="evalFill" x1="0" y1="0" x2="0" y2="1">
          <stop offset="0%" stop-color="#10b981" stop-opacity="0.35"/>
          <stop offset="50%" stop-color="#22d3ee" stop-opacity="0.1"/>
          <stop offset="100%" stop-color="#ef4444" stop-opacity="0.32"/>
        </linearGradient>
      </defs>
      <line x1="0" y1="${h / 2}" x2="${w}" y2="${h / 2}" stroke="#273545" stroke-width="1" stroke-dasharray="3,3"/>
      <path d="${areaD}" fill="url(#evalFill)"/>
      <path d="${lineD}" fill="none" stroke="#22d3ee" stroke-width="2"/>
      <line x1="${curX}" y1="0" x2="${curX}" y2="${h}" stroke="#eef2f6" stroke-width="1" stroke-opacity="0.45"/>
      <circle cx="${curX}" cy="${curY}" r="3.5" fill="#22d3ee" stroke="#0d1217" stroke-width="1.5"/>
    `;

    svg.onclick = (ev) => {
      const rect = svg.getBoundingClientRect();
      const ratio = (ev.clientX - rect.left) / rect.width;
      const targetPly = Math.round(ratio * (vals.length - 1));
      jumpToPly(targetPly);
    };
  }

  function populateEngineDropdown(selEl, selectedVal) {
    selEl.innerHTML = "";
    state.engines.forEach((eng) => {
      const opt = document.createElement("option");
      opt.value = eng.id;
      opt.textContent = eng.name + (eng.active ? "" : " (inactive)");
      selEl.appendChild(opt);
    });
    if (selectedVal && state.engines.some((e) => e.id === selectedVal)) {
      selEl.value = selectedVal;
    } else if (selEl.options.length > 0) {
      selEl.selectedIndex = 0;
    }
    return selEl.value || "";
  }

  function isPresetDownloaded(preset) {
    return state.engines.some((e) => {
      const k = (e.kind || "").toLowerCase();
      const nm = (e.name || "").toLowerCase();
      const wp = (e.weights_path || "").toLowerCase();
      if (preset === "stockfish-latest") return k === "stockfish" || nm.includes("stockfish");
      if (preset === "caissa-latest") return k === "caissa" || nm.includes("caissa");
      if (preset === "obsidian-latest") return k === "obsidian" || nm.includes("obsidian");
      if (preset === "berserk-latest") return k === "berserk" || nm.includes("berserk");
      if (preset === "lc0-maia-1900") return nm.includes("1900") || wp.includes("maia-1900");
      if (preset === "lc0-maia-1500") return nm.includes("1500") || wp.includes("maia-1500");
      if (preset === "lc0-maia-1100") return nm.includes("1100") || wp.includes("maia-1100");
      return false;
    });
  }

  function syncDownloadStrikethrough() {
    document.querySelectorAll("[data-download]").forEach((btn) => {
      btn.classList.toggle("is-downloaded", isPresetDownloaded(btn.dataset.download || ""));
    });
  }

  function renderEngines() {
    syncDownloadStrikethrough();
    const loadedEl = $("loadedEnginesList");
    const unloadedEl = $("unloadedEnginesList");

    state.playEngineId = populateEngineDropdown($("playEngineSelect"), state.playEngineId);
    state.singleEngineId = populateEngineDropdown($("singleEngineSelect"), state.singleEngineId);
    state.eveWhiteId = populateEngineDropdown($("eveWhiteSelect"), state.eveWhiteId);
    const secondDefault = state.engines.length > 1 ? state.engines[1].id : (state.engines[0]?.id || "");
    state.eveBlackId = populateEngineDropdown($("eveBlackSelect"), state.eveBlackId || secondDefault);

    const loaded = state.engines.filter((e) => e.active);
    const unloaded = state.engines.filter((e) => !e.active);
    $("enginesSummary").textContent = `${loaded.length} loaded · ${state.engines.length} installed (local only, excluded from Git)`;

    const buildCard = (eng, isLoaded) => {
      const card = document.createElement("div");
      card.className = "engine-lm-card" + (isLoaded ? " loaded" : "");

      const caps = [`<span class="elo-pill">${escapeHtml(approxEngineElo(eng))}</span>`];
      if (eng.supports_multipv) caps.push(`<span class="cap-pill">MultiPV</span>`);
      if (eng.supports_elo) caps.push(`<span class="cap-pill">UCI_Elo</span>`);
      if (eng.supports_skill) caps.push(`<span class="cap-pill">Skill</span>`);
      const pathText = eng.weights_path ? `${eng.exe_path} | ${eng.weights_path}` : (eng.exe_path || eng.kind);

      const left = document.createElement("div");
      left.className = "engine-lm-left";
      left.innerHTML = `
        ${engineIconHtml(eng.kind, true)}
        <div class="engine-lm-meta">
          <div class="engine-lm-title">
            <span>${escapeHtml(eng.name)}</span>
            <span class="${isLoaded ? "badge-active" : "badge-inactive"}">${isLoaded ? "Loaded" : "Ready"}</span>
          </div>
          <div class="engine-lm-path" title="${escapeHtml(pathText)}">${escapeHtml(pathText)}</div>
          <div class="engine-caps">${caps.join("")}</div>
        </div>
      `;

      const right = document.createElement("div");
      right.className = "btn-row";

      const toggleBtn = document.createElement("button");
      toggleBtn.className = isLoaded ? "btn btn-sm" : "btn btn-accent btn-sm";
      toggleBtn.textContent = isLoaded ? "Unload" : "Load";
      toggleBtn.addEventListener("click", async () => {
        await apiPost("/api/engines/toggle", { id: eng.id, active: !isLoaded });
        await refreshEngines();
        syncPosition(!state.eveMode, false);
      });

      const rmBtn = document.createElement("button");
      rmBtn.className = "btn btn-sm btn-ghost";
      rmBtn.textContent = "Remove";
      rmBtn.addEventListener("click", () => openRemoveEngineModal(eng));

      right.appendChild(toggleBtn);
      right.appendChild(rmBtn);
      card.appendChild(left);
      card.appendChild(right);
      return card;
    };

    loadedEl.innerHTML = "";
    if (loaded.length === 0) {
      loadedEl.innerHTML = `<div class="empty-state">No engines currently loaded. Load an engine on the right to start analyzing.</div>`;
    } else {
      loaded.forEach((e) => loadedEl.appendChild(buildCard(e, true)));
    }

    unloadedEl.innerHTML = "";
    if (unloaded.length === 0) {
      unloadedEl.innerHTML = `<div class="empty-state">${state.engines.length ? "All installed engines are currently loaded." : "No engines added yet. Drop a UCI .exe or .pb.gz file below."}</div>`;
    } else {
      unloaded.forEach((e) => unloadedEl.appendChild(buildCard(e, false)));
    }
  }

  async function refreshEngines() {
    state.engines = await apiGet("/api/engines");
    renderEngines();
    renderBestLines();
  }

  async function loadPgnText(raw, gameUrl = "") {
    stopMatchLoops();
    state.playMode = false;
    state.eveMode = false;
    state.currentGameUrl = gameUrl;
    state.whiteIconKind = "";
    state.blackIconKind = "";
    updateEvalVisibility();

    const parsed = await apiPost("/api/pgn/parse", { pgn: raw });
    state.startFen = parsed.start_fen || START_FEN;
    state.whiteName = parsed.white || "White";
    state.blackName = parsed.black || "Black";
    state.moves = (parsed.moves || []).map((m) => ({
      uci: m.uci,
      san: m.san,
      fen: m.fen,
      from: m.uci.slice(0, 2),
      to: m.uci.slice(2, 4)
    }));
    state.ply = state.moves.length;
    state.pvByEngine = {};
    state.classifyEpoch++;
    state.whiteAcc = null;
    state.blackAcc = null;
    $("accuracyRow").classList.add("hidden");
    updatePlayerLabels();
    await syncPosition(true, false);
    if (state.view === "analysis" && !state.searchPaused && state.moves.length > 0 && state.engines.some((e) => e.active)) {
      startMatchAnalysis();
    }
  }

  async function startMatchAnalysis() {
    if (state.moves.length === 0) {
      showToast("Load a PGN or play some moves first");
      return;
    }
    const res = await apiPost("/api/pgn/analyze", {
      start_fen: state.startFen,
      game_url: state.currentGameUrl || "",
      moves: state.moves.map((m) => m.uci),
      movetime_ms: 140
    });
    if (!res.ok) showToast(res.error || "Could not start analysis");
  }

  function countFenPieces(fen) {
    const placement = (fen || START_FEN).split(" ")[0];
    const counts = {
      w: { q: 0, r: 0, b: 0, n: 0, p: 0 },
      b: { q: 0, r: 0, b: 0, n: 0, p: 0 }
    };
    for (const ch of placement) {
      if ((ch >= "1" && ch <= "8") || ch === "/") continue;
      const side = ch === ch.toUpperCase() ? "w" : "b";
      const pt = ch.toLowerCase();
      if (pt !== "k" && counts[side][pt] !== undefined) {
        counts[side][pt]++;
      }
    }
    return counts;
  }

  function materialValue(countsSide) {
    return countsSide.q * 9 + countsSide.r * 5 + countsSide.b * 3 + countsSide.n * 3 + countsSide.p * 1;
  }

  function computeCapturedPieces() {
    const byWhite = []; // Black pieces captured by White
    const byBlack = []; // White pieces captured by Black

    if (state.ply > 0 && state.moves.length >= state.ply) {
      let prevCounts = countFenPieces(state.startFen);
      for (let i = 0; i < state.ply; i++) {
        const curCounts = countFenPieces(state.moves[i].fen);
        const prevStm = (i === 0 ? state.startFen : state.moves[i - 1].fen).split(" ")[1];
        const victim = prevStm === "w" ? "b" : "w";
        const targetArr = prevStm === "w" ? byWhite : byBlack;
        for (const pt of ["q", "r", "b", "n", "p"]) {
          const diff = prevCounts[victim][pt] - curCounts[victim][pt];
          for (let k = 0; k < diff; k++) targetArr.push(victim + pt);
        }
        prevCounts = curCounts;
      }
    } else {
      const startCounts = countFenPieces(START_FEN);
      const curCounts = countFenPieces(currentFen());
      for (const pt of ["q", "r", "b", "n", "p"]) {
        for (let k = 0; k < Math.max(0, startCounts.b[pt] - curCounts.b[pt]); k++) byWhite.push("b" + pt);
        for (let k = 0; k < Math.max(0, startCounts.w[pt] - curCounts.w[pt]); k++) byBlack.push("w" + pt);
      }
    }

    const order = { q: 0, r: 1, b: 2, n: 3, p: 4 };
    byWhite.sort((a, b) => order[a[1]] - order[b[1]]);
    byBlack.sort((a, b) => order[a[1]] - order[b[1]]);
    return { byWhite, byBlack };
  }

  function renderCapturedStripHtml(piecesList, advPoints) {
    const svgs = window.ChessPieceSvgs || {};
    if (piecesList.length === 0 && advPoints <= 0) return "";

    let html = "";
    let curType = null;
    let groupOpen = false;
    piecesList.forEach((pk) => {
      if (pk !== curType) {
        if (groupOpen) html += `</span>`;
        html += `<span class="cap-group">`;
        groupOpen = true;
        curType = pk;
      }
      html += `<svg class="cap-piece-svg" viewBox="0 0 45 45">${svgs[pk] || ""}</svg>`;
    });
    if (groupOpen) html += `</span>`;
    if (advPoints > 0) {
      html += `<span class="mat-adv-pill">+${advPoints}</span>`;
    }
    return html;
  }

  function renderCapturedAndMaterial() {
    const curCounts = countFenPieces(currentFen());
    const wMat = materialValue(curCounts.w);
    const bMat = materialValue(curCounts.b);
    const wAdv = wMat > bMat ? (wMat - bMat) : 0;
    const bAdv = bMat > wMat ? (bMat - wMat) : 0;

    const { byWhite, byBlack } = computeCapturedPieces();
    const whiteHtml = renderCapturedStripHtml(byWhite, wAdv);
    const blackHtml = renderCapturedStripHtml(byBlack, bAdv);

    if (board.flipped) {
      $("topCaptured").innerHTML = whiteHtml;
      $("bottomCaptured").innerHTML = blackHtml;
    } else {
      $("topCaptured").innerHTML = blackHtml;
      $("bottomCaptured").innerHTML = whiteHtml;
    }
  }

  function updatePlayerLabels() {
    const wHtml = state.whiteIconKind
      ? `<span class="inline-eng-label">${engineIconHtml(state.whiteIconKind)}<span>${escapeHtml(state.whiteName)}</span></span>`
      : escapeHtml(state.whiteName);
    const bHtml = state.blackIconKind
      ? `<span class="inline-eng-label">${engineIconHtml(state.blackIconKind)}<span>${escapeHtml(state.blackName)}</span></span>`
      : escapeHtml(state.blackName);

    if (board.flipped) {
      $("topPlayerName").innerHTML = wHtml;
      $("bottomPlayerName").innerHTML = bHtml;
    } else {
      $("topPlayerName").innerHTML = bHtml;
      $("bottomPlayerName").innerHTML = wHtml;
    }
    const bar = $("vertEvalBar");
    if (bar) bar.classList.toggle("flipped", board.flipped);
    if (typeof state.lastEvalWinPct === "number" && state.lastEvalDisplay) {
      updateEvalDisplays(state.lastEvalWinPct, state.lastEvalDisplay);
    }
    renderEvalGraph();
    renderCapturedAndMaterial();
  }

  function flagHtml(countryCode) {
    if (!countryCode) return "";
    const cc = countryCode.toUpperCase();
    const cname = countryDisplayName(cc);
    return `<img class="flag-img" src="https://flagcdn.com/24x18/${cc.toLowerCase()}.png" alt="${escapeHtml(cc)}" title="${escapeHtml(cname)}" onerror="this.style.display='none'"><span class="cc-pill" title="${escapeHtml(cname)}">${escapeHtml(cc)}</span>`;
  }

  function resultForUser(game, myUser) {
    const me = (myUser || "").toLowerCase();
    const isWhite = (game.white || "").toLowerCase() === me;
    const isBlack = (game.black || "").toLowerCase() === me;
    if (!isWhite && !isBlack) return { text: game.white_result || "-", cls: "res-draw", outcome: "draw" };
    const r = isWhite ? game.white_result : game.black_result;
    if (r === "win") return { text: "WIN", cls: "res-win", outcome: "win" };
    if (["agreed", "repetition", "stalemate", "insufficient", "50move", "timevsinsufficient"].includes(r)) {
      return { text: "DRAW", cls: "res-draw", outcome: "draw" };
    }
    return { text: "LOSS", cls: "res-loss", outcome: "loss" };
  }

  function computeMyGamesStats(gamesList, myUser) {
    const me = (myUser || "").toLowerCase();
    let myRatSum = 0, myRatCnt = 0;
    let oppRatSum = 0, oppRatCnt = 0;
    let myAccSum = 0, myAccCnt = 0;
    let oppAccSum = 0, oppAccCnt = 0;
    let wins = 0, draws = 0, losses = 0;
    const cStats = {};

    gamesList.forEach((g) => {
      const isWhite = me && (g.white || "").toLowerCase() === me;
      const isBlack = me && (g.black || "").toLowerCase() === me;
      if (!isWhite && !isBlack) return;

      const myR = isWhite ? g.white_rating : g.black_rating;
      const oppR = isWhite ? g.black_rating : g.white_rating;
      if (myR > 0) { myRatSum += myR; myRatCnt++; }
      if (oppR > 0) { oppRatSum += oppR; oppRatCnt++; }

      const myA = isWhite ? g.white_accuracy : g.black_accuracy;
      const oppA = isWhite ? g.black_accuracy : g.white_accuracy;
      if (typeof myA === "number" && myA > 0) { myAccSum += myA; myAccCnt++; }
      if (typeof oppA === "number" && oppA > 0) { oppAccSum += oppA; oppAccCnt++; }

      const res = resultForUser(g, myUser);
      if (res.outcome === "win") wins++;
      else if (res.outcome === "draw") draws++;
      else losses++;

      const oppCountry = ((isWhite ? g.black_country : g.white_country) || "").toLowerCase();
      if (oppCountry) {
        if (!cStats[oppCountry]) {
          cStats[oppCountry] = { code: oppCountry, total: 0, wins: 0, draws: 0, losses: 0, oppRatSum: 0, oppRatCnt: 0 };
        }
        const cs = cStats[oppCountry];
        cs.total++;
        if (res.outcome === "win") cs.wins++;
        else if (res.outcome === "draw") cs.draws++;
        else cs.losses++;
        if (oppR > 0) { cs.oppRatSum += oppR; cs.oppRatCnt++; }
      }
    });

    state.countryStats = cStats;
    const total = wins + draws + losses;
    const winPct = total ? Math.round((wins / total) * 100) : 0;

    $("statMyRating").textContent = myRatCnt ? String(Math.round(myRatSum / myRatCnt)) : "--";
    $("statOppRating").textContent = oppRatCnt ? String(Math.round(oppRatSum / oppRatCnt)) : "--";
    $("statMyAcc").textContent = myAccCnt ? `${(myAccSum / myAccCnt).toFixed(1)}% (${myAccCnt})` : "--";
    $("statOppAcc").textContent = oppAccCnt ? `${(oppAccSum / oppAccCnt).toFixed(1)}% (${oppAccCnt})` : "--";
    $("statRecord").textContent = total ? `${wins} / ${draws} / ${losses} (${winPct}%)` : "--";
  }

  async function ensureWorldMapLoaded() {
    if (state.worldMapLoaded) return;
    try {
      const res = await fetch("/world-map.svg");
      if (!res.ok) return;
      const svgText = await res.text();
      const wrap = $("worldMapWrap");
      wrap.innerHTML = svgText;
      const svg = wrap.querySelector("svg");
      if (svg) {
        svg.querySelectorAll("title").forEach((t) => t.remove());
        svg.removeAttribute("width");
        svg.removeAttribute("height");
        svg.setAttribute("preserveAspectRatio", "xMidYMid meet");
        const tt = $("mapTooltip");
        svg.querySelectorAll("[id]").forEach((el) => {
          const id = (el.getAttribute("id") || "").toLowerCase();
          if (id.length === 2 && /^[a-z]{2}$/.test(id)) {
            el.setAttribute("data-country", id);
            el.addEventListener("pointermove", (ev) => {
              const st = state.countryStats[id];
              const name = countryDisplayName(id);
              const flag = flagHtml(id);
              if (st) {
                const wp = Math.round((st.wins / st.total) * 100);
                const avgOpp = st.oppRatCnt ? Math.round(st.oppRatSum / st.oppRatCnt) : "--";
                tt.innerHTML = `
                  <div class="map-tt-title">${flag} <span>${escapeHtml(name)}</span></div>
                  <div class="map-tt-row"><span>Matches</span><strong>${st.total}</strong></div>
                  <div class="map-tt-row"><span>W / D / L</span><strong>${st.wins} / ${st.draws} / ${st.losses} (${wp}%)</strong></div>
                  <div class="map-tt-row"><span>Avg Opp Elo</span><strong>${avgOpp}</strong></div>
                `;
              } else {
                tt.innerHTML = `
                  <div class="map-tt-title">${flag} <span>${escapeHtml(name)}</span></div>
                  <div class="map-tt-row"><span>No matches yet</span><strong>--</strong></div>
                `;
              }
              tt.style.left = `${Math.min(window.innerWidth - 200, ev.clientX + 14)}px`;
              tt.style.top = `${Math.min(window.innerHeight - 110, ev.clientY + 14)}px`;
              tt.classList.remove("hidden");
            });
            el.addEventListener("pointerleave", () => {
              tt.classList.add("hidden");
            });
            el.addEventListener("click", () => {
              const st = state.countryStats[id];
              if (!st) return;
              const cur = ($("myGamesFilter").value || "").trim().toLowerCase();
              const cname = countryDisplayName(id);
              $("myGamesFilter").value = (cur === id || cur === cname.toLowerCase()) ? "" : cname;
              state.myGamesShowAll = false;
              renderMyGames();
            });
          }
        });
      }
      state.worldMapLoaded = true;
    } catch {
    }
  }

  function renderWorldMap() {
    const wrap = $("worldMapWrap");
    const svg = wrap.querySelector("svg");
    const cStats = state.countryStats || {};
    const playedCount = Object.keys(cStats).length;
    const wonCount = Object.values(cStats).filter((c) => c.wins > 0).length;
    $("mapCountriesSummary").textContent = `${playedCount} countries played · ${wonCount} defeated · hover for stats`;

    if (svg) {
      svg.querySelectorAll("[data-country]").forEach((el) => {
        const id = el.getAttribute("data-country");
        el.classList.remove("country-won", "country-played");
        const st = cStats[id];
        if (st) {
          el.classList.add(st.wins > 0 ? "country-won" : "country-played");
        }
      });
    }

    const topEl = $("topCountriesList");
    topEl.innerHTML = "";
    Object.values(cStats)
      .sort((a, b) => b.total - a.total)
      .slice(0, 14)
      .forEach((st) => {
        const chip = document.createElement("button");
        chip.className = "country-chip";
        const wp = Math.round((st.wins / st.total) * 100);
        chip.innerHTML = `${flagHtml(st.code)} <span>${escapeHtml(countryDisplayName(st.code))}</span> <strong>${st.total} (${wp}% W)</strong>`;
        chip.addEventListener("click", () => {
          const cur = ($("myGamesFilter").value || "").trim().toLowerCase();
          const cname = countryDisplayName(st.code);
          $("myGamesFilter").value = cur === cname.toLowerCase() ? "" : cname;
          state.myGamesShowAll = false;
          renderMyGames();
        });
        topEl.appendChild(chip);
      });
  }

  function renderMyGames() {
    const el = $("myGamesList");
    const q = ($("myGamesFilter").value || "").trim().toLowerCase();
    const tc = $("myGamesTimeClass").value || "all";
    const sinceDate = ($("myGamesSince").value || "").replace(/-/g, ".");
    const me = (state.myGamesUser || "").toLowerCase();
    const isExactNum = /^\d+$/.test(q);

    const filtered = state.myGames.filter((g) => {
      if (tc !== "all" && (g.time_class || "").toLowerCase() !== tc) return false;
      if (sinceDate && g.date && g.date < sinceDate) return false;
      if (!q) return true;

      const isWhite = me && (g.white || "").toLowerCase() === me;
      const isBlack = me && (g.black || "").toLowerCase() === me;
      const oppName = (isWhite ? g.black : isBlack ? g.white : `${g.white} ${g.black}`).toLowerCase();
      const oppRating = isWhite ? g.black_rating : isBlack ? g.white_rating : null;
      const oppCountry = ((isWhite ? g.black_country : isBlack ? g.white_country : `${g.white_country || ""} ${g.black_country || ""}`) || "").toLowerCase();
      const wCountryName = countryDisplayName(g.white_country).toLowerCase();
      const bCountryName = countryDisplayName(g.black_country).toLowerCase();

      if (isExactNum) {
        if (oppRating !== null) return String(oppRating) === q;
        return String(g.white_rating) === q || String(g.black_rating) === q;
      }

      return oppName.includes(q) ||
             (g.white || "").toLowerCase().includes(q) ||
             (g.black || "").toLowerCase().includes(q) ||
             (g.opening || "").toLowerCase().includes(q) ||
             (g.time_class || "").toLowerCase().includes(q) ||
             oppCountry.includes(q) ||
             wCountryName.includes(q) ||
             bCountryName.includes(q);
    });

    computeMyGamesStats(filtered, state.myGamesUser);
    renderWorldMap();

    $("myGamesSummary").textContent = state.myGamesUser
      ? `${filtered.length} shown · ${state.myGames.length} stored (${state.myGamesUser})`
      : `${filtered.length} shown · ${state.myGames.length} stored`;

    if (filtered.length === 0) {
      el.innerHTML = `<div class="empty-state">${state.myGames.length ? "No games match your filter." : "Enter your Chess.com username and click Sync Games."}</div>`;
      return;
    }

    el.innerHTML = "";
    const limit = state.myGamesShowAll ? filtered.length : Math.min(filtered.length, 250);
    filtered.slice(0, limit).forEach((g) => {
      const row = document.createElement("div");
      row.className = "mygame-row" + (state.currentGameUrl && state.currentGameUrl === g.url ? " selected" : "");
      const res = resultForUser(g, state.myGamesUser);
      const hasAcc = typeof g.white_accuracy === "number" && typeof g.black_accuracy === "number";
      const accStr = hasAcc ? ` · ${g.white_accuracy.toFixed(1)}% / ${g.black_accuracy.toFixed(1)}%` : "";

      const info = document.createElement("div");
      info.className = "mygame-info";
      info.innerHTML = `
        <div class="mygame-players">
          <span class="res-badge ${res.cls}">${res.text}</span>
          ${flagHtml(g.white_country)} <span>${escapeHtml(g.white)} (${g.white_rating})</span>
          <span style="color:var(--text-2)">vs</span>
          ${flagHtml(g.black_country)} <span>${escapeHtml(g.black)} (${g.black_rating})</span>
        </div>
        <div class="mygame-meta">${escapeHtml(g.date || "")} · ${escapeHtml(g.time_class || "")}${accStr}${g.opening ? " · " + escapeHtml(g.opening) : ""}</div>
      `;

      const openInStudio = async (autoAnalyze) => {
        await loadPgnText(g.pgn, g.url);
        if (state.myGamesUser && (g.black || "").toLowerCase() === state.myGamesUser.toLowerCase() && !board.flipped) {
          board.flip();
          updatePlayerLabels();
        } else if (state.myGamesUser && (g.white || "").toLowerCase() === state.myGamesUser.toLowerCase() && board.flipped) {
          board.flip();
          updatePlayerLabels();
        }
        switchView("analysis");
        if (autoAnalyze) await startMatchAnalysis();
      };

      row.addEventListener("click", () => openInStudio(false));

      const actions = document.createElement("div");
      actions.className = "mygame-actions";

      const analyzeBtn = document.createElement("button");
      analyzeBtn.className = "btn btn-primary btn-xs";
      analyzeBtn.textContent = "Analyze";
      analyzeBtn.addEventListener("click", (ev) => {
        ev.stopPropagation();
        openInStudio(true);
      });

      const delBtn = document.createElement("button");
      delBtn.className = "btn btn-xs btn-ghost";
      delBtn.textContent = "x";
      delBtn.title = "Delete game from local database";
      delBtn.addEventListener("click", async (ev) => {
        ev.stopPropagation();
        await apiPost("/api/mygames/delete", { url: g.url });
        await refreshMyGames();
      });

      actions.appendChild(analyzeBtn);
      actions.appendChild(delBtn);
      row.appendChild(info);
      row.appendChild(actions);
      el.appendChild(row);
    });

    if (!state.myGamesShowAll && filtered.length > limit) {
      const moreBtn = document.createElement("button");
      moreBtn.className = "btn btn-sm";
      moreBtn.textContent = `Show all ${filtered.length} games`;
      moreBtn.addEventListener("click", () => {
        state.myGamesShowAll = true;
        renderMyGames();
      });
      el.appendChild(moreBtn);
    }
  }

  async function refreshMyGames() {
    const data = await apiGet("/api/mygames");
    state.myGamesUser = data.username || "";
    state.myGames = data.games || [];
    if (state.myGamesUser && !$("myChesscomUser").value) {
      $("myChesscomUser").value = state.myGamesUser;
    }
    const me = (state.myGamesUser || "").toLowerCase();
    let mistakeTotal = 0;
    state.myGames.forEach((g) => {
      if (!Array.isArray(g.mistakes)) return;
      const mySide = me && (g.white || "").toLowerCase() === me ? "w" : (me && (g.black || "").toLowerCase() === me ? "b" : "");
      mistakeTotal += mySide ? g.mistakes.filter((m) => m.mover === mySide).length : g.mistakes.length;
    });
    if ($("btnTrainMistakes")) {
      $("btnTrainMistakes").textContent = `Train Mistakes (${mistakeTotal})`;
    }
    renderMyGames();
  }

  async function refreshOpeningTree() {
    const listEl = $("myTreeList");
    const sumEl = $("myTreePosSummary");
    const ucis = state.moves.slice(0, state.ply).map((m) => m.uci).join(",");
    const data = await apiGet(`/api/mygames/opening-tree?moves=${encodeURIComponent(ucis)}&color=${encodeURIComponent(state.treeColor)}`);
    const tot = data.total_games || 0;
    const scorePct = tot > 0 ? Math.round(((data.wins + 0.5 * data.draws) / tot) * 100) : 0;
    sumEl.textContent = `${tot} games · ${scorePct}% score`;

    listEl.innerHTML = "";
    const moves = data.moves || [];
    if (moves.length === 0) {
      listEl.innerHTML = `<div class="empty-state">${state.myGames.length ? "No synced games reach a move after this position." : "Sync your Chess.com games in My Games first."}</div>`;
      return;
    }

    moves.forEach((m) => {
      const row = document.createElement("div");
      row.className = "tree-move-row";
      const wPct = (m.wins / Math.max(1, m.games)) * 100;
      const dPct = (m.draws / Math.max(1, m.games)) * 100;
      const lPct = Math.max(0, 100 - wPct - dPct);
      const wp = Math.round(m.win_pct || 0);
      const oppStr = m.avg_opp_elo ? ` · avg ${m.avg_opp_elo}` : "";
      row.innerHTML = `
        <div class="tree-move-top">
          <span class="tree-move-san">${escapeHtml(m.san)} ${m.eco ? `<span class="eco-pill">${escapeHtml(m.eco)}</span>` : ""}</span>
          <span class="tree-move-meta">${m.games}g · ${wp}% score${escapeHtml(oppStr)}</span>
        </div>
        <div class="wdl-bar" title="${m.wins}W / ${m.draws}D / ${m.losses}L">
          <div class="wdl-w" style="width:${wPct}%"></div>
          <div class="wdl-d" style="width:${dPct}%"></div>
          <div class="wdl-l" style="width:${lPct}%"></div>
        </div>
      `;
      row.addEventListener("click", async () => {
        const found = state.legalMoves.find((lm) => lm.uci === m.uci);
        if (found) await commitMoveOnBoard(found);
      });
      listEl.appendChild(row);
    });
  }

  async function loadMistakePuzzles() {
    const res = await apiGet("/api/mygames/puzzles");
    state.puzzles = res.puzzles || [];
    if (state.puzzleIdx >= state.puzzles.length) state.puzzleIdx = 0;
    if (state.puzzles.length === 0) {
      state.activePuzzle = null;
      $("mistakeProgressSub").textContent = "No mistakes found yet";
      $("mistakeInfoCard").innerHTML = `<div class="empty-state">Go to <strong>My Games</strong> and click <strong>Analyze Unanalyzed</strong> to build your personal blunder deck.</div>`;
      $("mistakeFeedback").classList.add("hidden");
      await syncPosition(false, false);
      return;
    }
    await showMistakePuzzle(state.puzzleIdx);
  }

  async function showMistakePuzzle(idx) {
    if (!state.puzzles.length) return;
    state.puzzleIdx = (idx + state.puzzles.length) % state.puzzles.length;
    const pz = state.puzzles[state.puzzleIdx];
    stopMatchLoops();
    state.playMode = false;
    state.eveMode = false;
    state.activePuzzle = pz;
    state.puzzleSolved = false;
    state.startFen = pz.fen;
    state.moves = [];
    state.ply = 0;
    state.pvByEngine = {};
    state.whiteName = `${pz.white} (${pz.white_rating || "?"})`;
    state.blackName = `${pz.black} (${pz.black_rating || "?"})`;
    state.whiteIconKind = "";
    state.blackIconKind = "";
    if ((pz.mover === "b") !== board.flipped) board.flip();
    updatePlayerLabels();

    $("mistakeProgressSub").textContent = `Puzzle ${state.puzzleIdx + 1} of ${state.puzzles.length} · Move ${Math.ceil(pz.ply / 2)}`;
    $("mistakeInfoCard").innerHTML = `
      <div><strong>${pz.mover === "w" ? "White" : "Black"} to move</strong> — You played <span class="cls-tag cls-${escapeHtml(pz.class)}">${escapeHtml(pz.san)} ${escapeHtml(pz.symbol || "")}</span> (${escapeHtml(pz.eval_after || "")})</div>
      <div style="color:var(--text-2); margin-top:4px; font-size:11px;">vs ${escapeHtml(pz.mover === "w" ? pz.black : pz.white)} · ${escapeHtml(pz.date || "")} · ${escapeHtml(pz.opening || "")}</div>
    `;
    $("mistakeFeedback").className = "mistake-feedback hidden";
    board.setArrows([]);
    await syncPosition(false, false);
  }

  async function searchOpenings(q) {
    const list = await apiGet(`/api/openings?q=${encodeURIComponent(q || "")}`);
    const el = $("openingsResults");
    el.innerHTML = "";
    if (!list.length) {
      el.innerHTML = `<div class="empty-state">No matching openings found.</div>`;
      return;
    }
    list.forEach((op) => {
      const item = document.createElement("div");
      item.className = "list-item";
      item.innerHTML = `<div class="list-item-title"><span class="eco-pill">${escapeHtml(op.eco)}</span> ${escapeHtml(op.name)}</div>
        <div class="list-item-sub">${escapeHtml(op.pgn)}</div>`;
      item.addEventListener("click", async () => {
        await loadPgnText(op.pgn);
        showToast(`Loaded ${op.eco} ${op.name}`);
      });
      el.appendChild(item);
    });
  }

  async function loadEndgames() {
    const list = await apiGet("/api/endgames");
    const el = $("endgamesList");
    el.innerHTML = "";
    list.forEach((eg) => {
      const item = document.createElement("div");
      item.className = "list-item";
      item.innerHTML = `<div class="list-item-title">${escapeHtml(eg.title)} <span class="eco-pill">${escapeHtml(eg.difficulty)}</span></div>
        <div class="list-item-sub">Goal: ${escapeHtml(eg.goal.toUpperCase())} as ${eg.side === "w" ? "White" : "Black"} · ${escapeHtml(eg.description)}</div>`;
      item.addEventListener("click", async () => {
        stopMatchLoops();
        state.playMode = false;
        state.eveMode = false;
        updateEvalVisibility();
        state.startFen = eg.fen;
        state.moves = [];
        state.ply = 0;
        state.humanSide = eg.side;
        $("playSideSelect").value = eg.side;
        if ((eg.side === "b") !== board.flipped) board.flip();
        updatePlayerLabels();
        await syncPosition(true, false);
        showToast(`Loaded endgame: ${eg.title}`);
      });
      el.appendChild(item);
    });
  }

  function connectWebSocket() {
    const proto = location.protocol === "https:" ? "wss" : "ws";
    const ws = new WebSocket(`${proto}://${location.host}/ws`);
    ws.onopen = () => $("wsStatus").classList.add("ok");
    ws.onclose = () => {
      $("wsStatus").classList.remove("ok");
      setTimeout(connectWebSocket, 1500);
    };
    ws.onmessage = (ev) => {
      const msg = JSON.parse(ev.data);
      if (msg.type === "pv") {
        if (state.searchPaused || state.eveMode) return;
        if (state.playMode && !state.playShowEvalBar && !state.playShowEvalGraph) return;
        if (state.suggMode === "single" && state.singleEngineId && msg.engine_id !== state.singleEngineId) return;
        state.pvByEngine[msg.engine_id] = msg;
        scheduleBestLinesRender();
      } else if (msg.type === "download") {
        updateDownloadButtonProgress(msg);
        if (!msg.active) {
          refreshEngines();
          if (msg.ok) showToast(msg.message);
        }
      } else if (msg.type === "mygames_sync") {
        const st = $("myGamesSyncStatus");
        st.classList.remove("hidden");
        st.textContent = msg.message;
        if (!msg.active) {
          refreshMyGames();
          if (msg.ok) showToast(msg.message);
        }
      } else if (msg.type === "batch_progress") {
        state.batchAnalyzing = Boolean(msg.active);
        const btn = $("btnBatchAnalyze");
        if (btn) btn.textContent = state.batchAnalyzing ? `Stop (${msg.done_games || 0}/${msg.total_games || 0})` : "Analyze Unanalyzed";
        const st = $("myGamesSyncStatus");
        if (msg.message) {
          st.classList.remove("hidden");
          st.textContent = msg.message;
        }
        if (msg.done_games > 0) refreshMyGames();
        if (!msg.active && msg.message) showToast(msg.message);
      } else if (msg.type === "mygames_flags") {
        refreshMyGames();
      } else if (msg.type === "match_progress") {
        const wrap = $("matchProgressWrap");
        wrap.classList.remove("hidden");
        const pct = Math.round((msg.done / Math.max(1, msg.total)) * 100);
        $("matchProgressFill").style.width = `${pct}%`;
      } else if (msg.type === "match_done") {
        $("matchProgressWrap").classList.add("hidden");
        (msg.annotations || []).forEach((a) => {
          const idx = a.ply - 1;
          if (state.moves[idx]) {
            state.moves[idx].class = a.class;
            state.moves[idx].symbol = a.symbol;
            state.moves[idx].eval_cp = a.eval_cp;
            state.moves[idx].eval_display = a.eval_display;
            state.moves[idx].win_pct = a.win_pct;
            state.moves[idx].best_uci = a.best_uci;
            state.moves[idx].best_san = a.best_san;
            state.moves[idx].reason = a.reason || "";
            state.moves[idx].mood = a.mood || "happy";
            state.moves[idx].quip_coach = a.quip_coach || "";
            state.moves[idx].quip_roast = a.quip_roast || "";
          }
        });
        state.whiteAcc = msg.white_accuracy;
        state.blackAcc = msg.black_accuracy;
        $("whiteAccVal").textContent = `${msg.white_accuracy.toFixed(1)}%`;
        $("blackAccVal").textContent = `${msg.black_accuracy.toFixed(1)}%`;
        $("accuracyRow").classList.remove("hidden");
        renderCoachBubble();
        renderMovesList();
        renderEvalGraph();
        syncPosition(true, false);
        if (msg.game_url) refreshMyGames();
        showToast("Match analysis complete");
      } else if (msg.type === "match_error") {
        $("matchProgressWrap").classList.add("hidden");
        showToast(msg.error || "Match analysis failed");
      }
    };
  }

  async function uploadEngineFile(file) {
    showToast(`Uploading ${file.name}...`);
    const buf = await file.arrayBuffer();
    const res = await fetch(`/api/engines/upload?filename=${encodeURIComponent(file.name)}`, {
      method: "POST",
      body: buf
    });
    const data = await res.json();
    if (!data.ok) {
      showToast(data.error || "Upload failed");
      return;
    }
    showToast(`Added ${data.engine.name}`);
    await refreshEngines();
    syncPosition(!state.eveMode, false);
  }

  function escapeHtml(str) {
    return String(str || "").replace(/[&<>"']/g, (c) => ({
      "&": "&amp;", "<": "&lt;", ">": "&gt;", '"': "&quot;", "'": "&#39;"
    }[c]));
  }

  // Event bindings
  document.querySelectorAll(".rail-btn[data-view], .mode-tab[data-view]").forEach((btn) => {
    btn.addEventListener("click", () => switchView(btn.dataset.view));
  });

  document.querySelectorAll(".seg-btn[data-sugg-mode]").forEach((btn) => {
    btn.addEventListener("click", () => {
      state.suggMode = btn.dataset.suggMode;
      document.querySelectorAll(".seg-btn[data-sugg-mode]").forEach((b) => b.classList.toggle("active", b === btn));
      $("multiLineControls").classList.toggle("hidden", state.suggMode !== "multi");
      $("singleEngineControls").classList.toggle("hidden", state.suggMode !== "single");
      $("linesPanelTitle").textContent = state.suggMode === "single" ? "Engine Move (1 Move)" : "Best Lines";
      state.pvByEngine = {};
      syncPosition(true, false);
    });
  });

  $("singleEngineSelect").addEventListener("change", (e) => {
    state.singleEngineId = e.target.value;
    state.pvByEngine = {};
    syncPosition(true, false);
  });

  $("multipvSelect").addEventListener("change", (e) => {
    state.multipv = Number(e.target.value);
    syncPosition(!state.eveMode, false);
  });

  $("searchLimitSelect").addEventListener("change", (e) => {
    const val = e.target.value;
    if (val === "infinite") {
      state.depthLimit = 0;
      state.searchMovetimeMs = 0;
    } else if (val.startsWith("depth:")) {
      state.depthLimit = Number(val.slice(6));
      state.searchMovetimeMs = 0;
    } else if (val.startsWith("time:")) {
      state.depthLimit = 0;
      state.searchMovetimeMs = Number(val.slice(5));
    }
    syncPosition(!state.eveMode, false);
  });

  $("btnToggleSearch").addEventListener("click", async () => {
    state.searchPaused = !state.searchPaused;
    $("btnToggleSearch").textContent = state.searchPaused ? "Resume" : "Pause";
    if (state.searchPaused) {
      await apiPost("/api/board/stop", {});
    } else {
      syncPosition(true, false);
    }
  });

  const syncCoachControls = () => {
    document.querySelectorAll(".tone-btn[data-tone]").forEach((b) => {
      b.classList.toggle("active", b.dataset.tone === state.coachTone);
    });
    if ($("btnCoachToggleSize")) {
      $("btnCoachToggleSize").textContent = state.coachCollapsed ? "▸" : "▾";
      $("btnCoachToggleSize").title = state.coachCollapsed ? "Expand Coach" : "Minimize Coach";
    }
  };
  syncCoachControls();

  if ($("btnCoachToggleSize")) {
    $("btnCoachToggleSize").addEventListener("click", () => {
      state.coachCollapsed = !state.coachCollapsed;
      try { localStorage.setItem("cs_coach_collapsed", state.coachCollapsed ? "1" : "0"); } catch {}
      syncCoachControls();
      renderCoachBubble();
    });
  }

  document.querySelectorAll(".tone-btn[data-tone]").forEach((btn) => {
    btn.addEventListener("click", () => {
      state.coachTone = btn.dataset.tone;
      try { localStorage.setItem("cs_coach_tone", state.coachTone); } catch {}
      syncCoachControls();
      renderCoachBubble();
    });
  });

  let pokeIdx = 0;
  $("coachAvatarBtn").addEventListener("click", () => {
    const tone = state.coachTone === "roast" ? "roast" : "coach";
    const idx = pokeIdx++;
    state.coachCustomLine = {
      mood: tone === "roast" ? "hype" : "happy",
      tag: "Sir Blunder-a-Lot",
      fact: "Coach Banter",
      coach: POKE_QUIPS.coach[idx % POKE_QUIPS.coach.length],
      roast: POKE_QUIPS.roast[idx % POKE_QUIPS.roast.length],
      plain: "Tip: Live engine analysis runs continuously (Pause/Resume anytime)."
    };
    if (window.ChessSounds) window.ChessSounds.play("move");
    renderCoachBubble();
  });

  // -------------------------------------------------------------------------
  // Board Editor & Clear Board (Analysis Studio)
  // -------------------------------------------------------------------------
  function countKingsInFen(fen) {
    const placement = (fen || "").split(" ")[0] || "";
    let wk = 0, bk = 0;
    for (const ch of placement) {
      if (ch === "K") wk++;
      else if (ch === "k") bk++;
    }
    return { wk, bk };
  }

  function syncEditorWarnings() {
    const fen = board.fen || currentFen();
    const { wk, bk } = countKingsInFen(fen);
    const missing = wk === 0 || bk === 0;
    const tooMany = wk > 1 || bk > 1;
    const invalid = wk !== 1 || bk !== 1;
    const warnEl = $("editorKingWarn");
    const addKBtn = $("btnEditorAddKings");
    if (warnEl) {
      warnEl.classList.toggle("warn", invalid);
      warnEl.textContent = missing
        ? `Need both Kings (W:${wk}, B:${bk}) before Done. Click + Kings or drag Kings onto the board.`
        : tooMany
        ? `Need exactly 1 King per side (W:${wk}, B:${bk}) before Done. Drag extra King off the board.`
        : "Drag pieces onto board, or drag a piece off the board to remove it.";
    }
    if (addKBtn) addKBtn.classList.toggle("hidden", !missing);
    if ($("editorStmSelect")) {
      $("editorStmSelect").value = (fen.split(" ")[1] === "b") ? "b" : "w";
    }
  }

  function buildEditorPieceTrays() {
    const wrap = $("editorPieceTrays");
    if (!wrap || wrap.dataset.built) return;
    wrap.dataset.built = "1";
    const svgs = window.ChessPieceSvgs || {};
    const rows = [
      { label: "White", color: "w", pcs: ["K", "Q", "R", "B", "N", "P"] },
      { label: "Black", color: "b", pcs: ["k", "q", "r", "b", "n", "p"] },
    ];
    rows.forEach((rowDef) => {
      const row = document.createElement("div");
      row.className = "editor-tray-row";
      const lbl = document.createElement("span");
      lbl.className = "editor-tray-label";
      lbl.textContent = rowDef.label;
      row.appendChild(lbl);

      rowDef.pcs.forEach((ch) => {
        const key = rowDef.color + ch.toLowerCase();
        const btn = document.createElement("button");
        btn.type = "button";
        btn.className = "editor-piece-btn";
        btn.dataset.pieceChar = ch;
        btn.title = `Drag ${rowDef.label} ${ch.toUpperCase()} onto board (or tap then tap a square)`;
        btn.innerHTML = `<svg viewBox="0 0 45 45">${svgs[key] || ""}</svg>`;

        let dragGhost = null;
        let dragging = false;
        let sx = 0, sy = 0, pid = null;

        btn.addEventListener("pointerdown", (ev) => {
          if (ev.button && ev.button !== 0) return;
          ev.preventDefault();
          pid = ev.pointerId;
          sx = ev.clientX;
          sy = ev.clientY;
          dragging = false;

          const onMove = (mev) => {
            if (mev.pointerId !== pid) return;
            if (!dragging && Math.hypot(mev.clientX - sx, mev.clientY - sy) > 5) {
              dragging = true;
              const sqSize = $("boardShell") ? $("boardShell").getBoundingClientRect().width / 8 : 48;
              const piecePx = Math.round(sqSize * 0.85);
              dragGhost = document.createElementNS("http://www.w3.org/2000/svg", "svg");
              dragGhost.setAttribute("viewBox", "0 0 45 45");
              dragGhost.style.width = `${piecePx}px`;
              dragGhost.style.height = `${piecePx}px`;
              dragGhost.classList.add("drag-ghost", rowDef.color === "w" ? "piece-w" : "piece-b");
              dragGhost.innerHTML = svgs[key] || "";
              dragGhost.style.transform = `translate3d(${mev.clientX}px, ${mev.clientY}px, 0) translate(-50%, -50%) scale(1.07)`;
              document.body.appendChild(dragGhost);
            }
            if (dragging && dragGhost) {
              dragGhost.style.transform = `translate3d(${mev.clientX}px, ${mev.clientY}px, 0) translate(-50%, -50%) scale(1.07)`;
            }
          };

          const onUp = (uev) => {
            if (uev.pointerId !== pid) return;
            window.removeEventListener("pointermove", onMove);
            window.removeEventListener("pointerup", onUp);
            window.removeEventListener("pointercancel", onUp);
            if (dragGhost) { dragGhost.remove(); dragGhost = null; }

            if (dragging) {
              board.editorDropPieceAt(ch, uev.clientX, uev.clientY);
            } else {
              // Tap toggles active brush for click-to-place convenience
              const already = state.editorBrush === ch;
              state.editorBrush = already ? null : ch;
              board.setEditorBrush(state.editorBrush);
              wrap.querySelectorAll(".editor-piece-btn").forEach((b) => {
                b.classList.toggle("active", b.dataset.pieceChar === state.editorBrush);
              });
            }
          };

          window.addEventListener("pointermove", onMove);
          window.addEventListener("pointerup", onUp);
          window.addEventListener("pointercancel", onUp);
        });

        row.appendChild(btn);
      });
      wrap.appendChild(row);
    });
  }

  function applyEditedFen(nextFen) {
    state.startFen = nextFen;
    state.moves = [];
    state.ply = 0;
    state.pvByEngine = {};
    state.classifyEpoch++;
    $("accuracyRow").classList.add("hidden");
    renderCapturedAndMaterial();
    renderMovesList();
    syncEditorWarnings();
  }

  async function setEditorActive(active) {
    if (active === state.editorActive) return;
    if (active) {
      stopMatchLoops();
      state.playMode = false;
      state.eveMode = false;
      state.editorActive = true;
      state.editorBrush = null;
      buildEditorPieceTrays();
      await apiPost("/api/board/stop", {});
      // Carry current position as editable startFen
      state.startFen = currentFen();
      state.moves = [];
      state.ply = 0;
      board.setArrows([]);
      board.setEditorMode(true, (nextFen) => applyEditedFen(nextFen));
      syncEditorWarnings();
    } else {
      const { wk, bk } = countKingsInFen(board.fen);
      if (wk !== 1 || bk !== 1) {
        showToast("Place 1 White King and 1 Black King before Done (or click + Kings / Start Pos)");
        return false;
      }
      state.editorActive = false;
      state.editorBrush = null;
      board.setEditorMode(false, null);
      if ($("editorPieceTrays")) {
        $("editorPieceTrays").querySelectorAll(".editor-piece-btn").forEach((b) => b.classList.remove("active"));
      }
      applyEditedFen(board.fen);
      await syncPosition(true, false);
    }

    if ($("btnBoardEditor")) {
      $("btnBoardEditor").classList.toggle("btn-accent", state.editorActive);
      $("btnBoardEditor").textContent = state.editorActive ? "Done" : "Board Editor";
    }
    if ($("boardEditorPanel")) $("boardEditorPanel").classList.toggle("hidden", !state.editorActive);
    renderCoachBubble();
    return true;
  }

  if ($("btnBoardEditor")) {
    $("btnBoardEditor").addEventListener("click", () => {
      setEditorActive(!state.editorActive);
    });
  }
  if ($("btnEditorDone")) {
    $("btnEditorDone").addEventListener("click", () => setEditorActive(false));
  }
  if ($("editorStmSelect")) {
    $("editorStmSelect").addEventListener("change", (e) => {
      if (!state.editorActive) return;
      board._applyEditorEdit((g) => {
        const parts = board._buildFenFromGrid(g, e.target.value);
        board.fen = parts;
      }, null);
    });
  }
  if ($("btnEditorAddKings")) {
    $("btnEditorAddKings").addEventListener("click", () => {
      if (!state.editorActive) return;
      board._applyEditorEdit((g) => {
        const cur = board.fen;
        const { wk, bk } = countKingsInFen(cur);
        const placeFirstEmpty = (ch, prefs) => {
          for (const sq of prefs) {
            if (!g[sq]) { g[sq] = ch; return; }
          }
          for (let r = 1; r <= 8; r++) {
            for (const f of "abcdefgh") {
              const sq = f + r;
              if (!g[sq]) { g[sq] = ch; return; }
            }
          }
        };
        if (wk === 0) placeFirstEmpty("K", ["e1", "g1", "c1", "d1"]);
        if (bk === 0) placeFirstEmpty("k", ["e8", "g8", "c8", "d8"]);
      }, "move");
    });
  }
  if ($("btnEditorStartPos")) {
    $("btnEditorStartPos").addEventListener("click", () => {
      board.fen = START_FEN;
      board.render();
      applyEditedFen(START_FEN);
    });
  }

  async function clearBoardCompletely() {
    stopMatchLoops();
    const emptyFen = "8/8/8/8/8/8/8/8 w - - 0 1";
    await apiPost("/api/board/stop", {});
    state.startFen = emptyFen;
    state.moves = [];
    state.ply = 0;
    state.pvByEngine = {};
    state.classifyEpoch++;
    $("accuracyRow").classList.add("hidden");
    if (state.editorActive) {
      board.fen = emptyFen;
      board.render();
      applyEditedFen(emptyFen);
    } else {
      board.setState({ fen: emptyFen, legalMoves: [], lastMove: null, inCheck: false, badge: null, animate: false });
      board.setArrows([]);
      renderCapturedAndMaterial();
      renderMovesList();
      renderEvalGraph();
      await syncPosition(false, false);
    }
    showToast("Board cleared");
  }

  if ($("btnClearBoard")) $("btnClearBoard").addEventListener("click", clearBoardCompletely);
  if ($("btnEditorClear")) $("btnEditorClear").addEventListener("click", clearBoardCompletely);

  $("btnFlip").addEventListener("click", () => {
    board.flip();
    updatePlayerLabels();
    if (state.playMode && state.clock.enabled) renderClockDisplays();
  });

  $("btnCopyFen").addEventListener("click", async () => {
    await navigator.clipboard.writeText(currentFen());
    showToast("FEN copied");
  });

  $("btnCopyPgn").addEventListener("click", async () => {
    const pgn = state.moves.map((m, i) => (i % 2 === 0 ? `${Math.floor(i / 2) + 1}. ${m.san}` : m.san)).join(" ");
    await navigator.clipboard.writeText(pgn);
    showToast("PGN copied");
  });

  $("btnReset").addEventListener("click", async () => {
    if (state.editorActive) {
      state.editorActive = false;
      board.setEditorMode(false, null);
      if ($("btnBoardEditor")) {
        $("btnBoardEditor").classList.remove("btn-accent");
        $("btnBoardEditor").textContent = "Board Editor";
      }
      if ($("boardEditorPanel")) $("boardEditorPanel").classList.add("hidden");
    }
    stopMatchLoops();
    state.startFen = START_FEN;
    state.moves = [];
    state.ply = 0;
    state.pvByEngine = {};
    state.classifyEpoch++;
    state.whiteName = "White";
    state.blackName = "Black";
    state.whiteIconKind = "";
    state.blackIconKind = "";
    state.playMode = false;
    state.eveMode = false;
    state.savedPlaySession = null;
    state.savedEveSession = null;
    syncResumeButtons();
    updateEvalVisibility();
    $("accuracyRow").classList.add("hidden");
    updatePlayerLabels();
    renderCoachBubble();
    await syncPosition(true, false);
  });

  $("btnStart").addEventListener("click", () => jumpToPly(0));
  $("btnPrev").addEventListener("click", () => jumpToPly(state.ply - 1));
  $("btnNext").addEventListener("click", () => jumpToPly(state.ply + 1));
  $("btnEnd").addEventListener("click", () => jumpToPly(state.moves.length));

  $("btnLoadPgn").addEventListener("click", async () => {
    const txt = $("pgnInput").value.trim();
    if (!txt) return;
    await loadPgnText(txt);
    showToast("PGN loaded");
  });

  $("btnLoadFen").addEventListener("click", async () => {
    const fen = $("pgnInput").value.trim();
    if (!fen) return;
    stopMatchLoops();
    state.playMode = false;
    state.eveMode = false;
    updateEvalVisibility();
    state.startFen = fen;
    state.moves = [];
    state.ply = 0;
    state.pvByEngine = {};
    $("accuracyRow").classList.add("hidden");
    await syncPosition(true, false);
    showToast("FEN loaded");
  });

  $("btnFetchChesscom").addEventListener("click", async () => {
    const user = $("chesscomUser").value.trim();
    if (!user) return;
    const listEl = $("chesscomGamesList");
    listEl.innerHTML = `<div class="empty-state">Fetching recent games...</div>`;
    const data = await apiGet(`/api/chesscom?user=${encodeURIComponent(user)}`);
    if (!data.ok) {
      listEl.innerHTML = `<div class="empty-state">${escapeHtml(data.error || "Failed")}</div>`;
      return;
    }
    listEl.innerHTML = "";
    (data.games || []).forEach((g) => {
      const item = document.createElement("div");
      item.className = "list-item";
      item.innerHTML = `<div class="list-item-title">${escapeHtml(g.white)} (${g.white_rating}) vs ${escapeHtml(g.black)} (${g.black_rating})</div>
        <div class="list-item-sub">${escapeHtml(g.time_class)} · ${escapeHtml(g.white_result)} / ${escapeHtml(g.black_result)}</div>`;
      item.addEventListener("click", async () => {
        await loadPgnText(g.pgn);
        showToast("Chess.com game loaded");
      });
      listEl.appendChild(item);
    });
  });

  // My Games DB bindings
  $("btnSyncMyGames").addEventListener("click", async () => {
    const user = $("myChesscomUser").value.trim();
    if (!user) {
      showToast("Enter your Chess.com username");
      return;
    }
    $("myGamesSyncStatus").classList.remove("hidden");
    $("myGamesSyncStatus").textContent = "Starting sync...";
    await apiPost("/api/mygames/sync", { username: user });
  });

  $("btnBatchAnalyze").addEventListener("click", async () => {
    if (state.batchAnalyzing) {
      await apiPost("/api/mygames/analyze-batch/stop", {});
      return;
    }
    const res = await apiPost("/api/mygames/analyze-batch", { limit: 25, movetime_ms: 80 });
    if (!res.ok) {
      showToast(res.error || "Could not start batch analysis");
      return;
    }
    if (res.total === 0) {
      showToast(res.message || "All games already analyzed");
    } else {
      state.batchAnalyzing = true;
      $("btnBatchAnalyze").textContent = `Stop (0/${res.total})`;
    }
  });

  $("btnTrainMistakes").addEventListener("click", () => switchView("mistakes"));

  $("btnOpenTabEco").addEventListener("click", () => {
    state.openingsSubTab = "eco";
    $("btnOpenTabEco").classList.add("active");
    $("btnOpenTabTree").classList.remove("active");
    $("ecoExplorerBody").classList.remove("hidden");
    $("myTreeBody").classList.add("hidden");
  });

  $("btnOpenTabTree").addEventListener("click", () => {
    state.openingsSubTab = "tree";
    $("btnOpenTabTree").classList.add("active");
    $("btnOpenTabEco").classList.remove("active");
    $("ecoExplorerBody").classList.add("hidden");
    $("myTreeBody").classList.remove("hidden");
    refreshOpeningTree();
  });

  $("myTreeColorFilter").addEventListener("change", (e) => {
    state.treeColor = e.target.value || "all";
    refreshOpeningTree();
  });

  $("btnMistakePrev").addEventListener("click", () => showMistakePuzzle(state.puzzleIdx - 1));
  $("btnMistakeNext").addEventListener("click", () => showMistakePuzzle(state.puzzleIdx + 1));
  $("btnMistakeRetry").addEventListener("click", () => showMistakePuzzle(state.puzzleIdx));
  $("btnMistakeSolution").addEventListener("click", async () => {
    const pz = state.activePuzzle;
    if (!pz || !pz.best_uci) return;
    board.setArrows([{ from: pz.best_uci.slice(0, 2), to: pz.best_uci.slice(2, 4), color: "#10b981", opacity: 0.72, width: 15 }]);
    const fb = $("mistakeFeedback");
    fb.className = "mistake-feedback ok";
    fb.innerHTML = `Solution: <strong>${escapeHtml(pz.best_san)}</strong>${pz.reason ? " — " + escapeHtml(pz.reason) : ""}`;
  });
  $("btnMistakeOpenGame").addEventListener("click", async () => {
    const pz = state.activePuzzle;
    if (!pz || !pz.pgn) return;
    await loadPgnText(pz.pgn, pz.url || "");
    switchView("analysis");
    await jumpToPly(Math.max(0, (pz.ply || 1) - 1));
  });

  $("btnClearMyGames").addEventListener("click", async () => {
    await apiPost("/api/mygames/clear", {});
    $("myChesscomUser").value = "";
    $("myGamesFilter").value = "";
    $("myGamesSyncStatus").classList.add("hidden");
    $("myGamesSyncStatus").textContent = "";
    state.currentGameUrl = "";
    await refreshMyGames();
    showToast("Cleared all synced games and country cache");
  });

  $("btnPrunePre2025").addEventListener("click", async () => {
    const res = await apiPost("/api/mygames/prune", {});
    await refreshMyGames();
    showToast(`Removed ${res.removed || 0} pre-2025 games`);
  });

  $("myGamesFilter").addEventListener("input", () => { state.myGamesShowAll = false; renderMyGames(); });
  $("myGamesTimeClass").addEventListener("change", () => { state.myGamesShowAll = false; renderMyGames(); });
  $("myGamesSince").addEventListener("change", () => { state.myGamesShowAll = false; renderMyGames(); });

  // Me vs Engine bindings
  $("eloSlider").addEventListener("input", (e) => {
    state.eloLimit = Number(e.target.value);
    $("eloLabel").textContent = `${state.eloLimit} Elo`;
  });
  $("thinkSlider").addEventListener("input", (e) => {
    state.thinkMs = Number(e.target.value);
    $("thinkLabel").textContent = `${state.thinkMs} ms`;
  });

  $("chkPlayEvalBar").addEventListener("change", (e) => {
    state.playShowEvalBar = e.target.checked;
    updateEvalVisibility();
    renderMovesList();
    if (state.playMode) {
      savePlaySession();
      syncPosition(true, false);
    }
  });
  $("chkPlayEvalGraph").addEventListener("change", (e) => {
    state.playShowEvalGraph = e.target.checked;
    updateEvalVisibility();
    renderMovesList();
    if (state.playMode) {
      savePlaySession();
      syncPosition(true, false);
    }
  });

  $("btnResumePlay").addEventListener("click", async () => {
    const s = state.savedPlaySession;
    if (!s) return;
    stopMatchLoops();
    state.eveMode = false;
    state.playMode = true;
    state.playEngineId = s.playEngineId;
    state.humanSide = s.humanSide;
    state.playControlMode = s.playControlMode;
    state.eloLimit = s.eloLimit;
    state.thinkMs = s.thinkMs;
    state.playShowEvalBar = s.playShowEvalBar;
    state.playShowEvalGraph = s.playShowEvalGraph;

    if ($("playEngineSelect") && s.playEngineId) $("playEngineSelect").value = s.playEngineId;
    if ($("playSideSelect")) $("playSideSelect").value = s.humanSide;
    if ($("playControlMode")) $("playControlMode").value = s.playControlMode;
    $("chkPlayEvalBar").checked = s.playShowEvalBar;
    $("chkPlayEvalGraph").checked = s.playShowEvalGraph;
    updateEvalVisibility();

    state.startFen = s.startFen;
    state.moves = s.moves.map((m) => ({ ...m }));
    state.ply = s.ply;
    state.whiteName = s.whiteName;
    state.blackName = s.blackName;
    state.whiteIconKind = s.whiteIconKind;
    state.blackIconKind = s.blackIconKind;

    if (Boolean(s.flipped) !== board.flipped) board.flip();
    updatePlayerLabels();
    stopPlayClock();
    if (s.clock && s.clock.enabled) {
      state.clock.enabled = true;
      state.clock.wMs = s.clock.wMs;
      state.clock.bMs = s.clock.bMs;
      state.clock.incMs = s.clock.incMs;
      state.clock.running = true;
      state.clock.lastTick = performance.now();
      renderClockDisplays();
      state.clock.timerId = setInterval(() => {
        if (!state.playMode || !state.clock.running || isGameOver()) {
          if (state.clock.timerId) { clearInterval(state.clock.timerId); state.clock.timerId = null; }
          return;
        }
        const now = performance.now();
        const dt = Math.max(0, now - state.clock.lastTick);
        state.clock.lastTick = now;
        const stm = currentFen().split(" ")[1];
        if (stm === "w") state.clock.wMs = Math.max(0, state.clock.wMs - dt);
        else state.clock.bMs = Math.max(0, state.clock.bMs - dt);
        renderClockDisplays();
      }, 100);
    }
    syncResumeButtons();
    await syncPosition(true, false);
    if (!isGameOver() && currentFen().split(" ")[1] !== state.humanSide) {
      await triggerEngineReply();
    }
  });

  $("btnStartPlay").addEventListener("click", async () => {
    if (state.engines.length === 0) {
      showToast("Add an engine first");
      switchView("engines");
      return;
    }
    stopMatchLoops();
    state.savedPlaySession = null;
    state.eveMode = false;
    state.playMode = true;
    state.playEngineId = $("playEngineSelect").value;
    state.humanSide = $("playSideSelect").value;
    state.playControlMode = $("playControlMode").value;
    state.playShowEvalBar = $("chkPlayEvalBar").checked;
    state.playShowEvalGraph = $("chkPlayEvalGraph").checked;
    syncResumeButtons();
    updateEvalVisibility();

    state.startFen = START_FEN;
    state.moves = [];
    state.ply = 0;
    state.classifyEpoch++;

    const engObj = state.engines.find((e) => e.id === state.playEngineId);
    state.whiteName = state.humanSide === "w" ? "You" : (engObj?.name || "Engine");
    state.blackName = state.humanSide === "b" ? "You" : (engObj?.name || "Engine");
    state.whiteIconKind = state.humanSide === "w" ? "" : (engObj?.kind || "custom");
    state.blackIconKind = state.humanSide === "b" ? "" : (engObj?.kind || "custom");

    if ((state.humanSide === "b") !== board.flipped) board.flip();
    updatePlayerLabels();
    const [baseSec, incSec] = ($("playTimeControl").value || "0|0").split("|").map(Number);
    startPlayClock(baseSec, incSec);
    await syncPosition(true, false);
    savePlaySession();
    if (state.humanSide === "b") await triggerEngineReply();
  });

  $("btnHintMove").addEventListener("click", async () => {
    const res = await apiPost("/api/play/move", {
      fen: currentFen(),
      engine_id: state.playEngineId,
      movetime_ms: 450,
      elo_limit: 0,
      skill_level: 20
    });
    if (res.ok && res.uci) {
      board.setArrows([{ from: res.uci.slice(0, 2), to: res.uci.slice(2, 4), color: "#10b981", opacity: 0.65, width: 14 }]);
      showToast(`Hint: ${res.san}`);
    } else {
      showToast(res.error || "No engine available");
    }
  });

  // Engine vs Engine bindings
  $("eveWhiteElo").addEventListener("input", (e) => {
    state.eveWhiteElo = Number(e.target.value);
    $("eveWhiteEloLabel").textContent = state.eveWhiteElo >= 3100 ? "Max" : `${state.eveWhiteElo}`;
  });
  $("eveBlackElo").addEventListener("input", (e) => {
    state.eveBlackElo = Number(e.target.value);
    $("eveBlackEloLabel").textContent = state.eveBlackElo >= 3100 ? "Max" : `${state.eveBlackElo}`;
  });
  $("eveThinkSlider").addEventListener("input", (e) => {
    state.eveThinkMs = Number(e.target.value);
    $("eveThinkLabel").textContent = `${state.eveThinkMs} ms`;
  });

  $("btnResumeEve").addEventListener("click", async () => {
    const s = state.savedEveSession;
    if (!s) return;
    stopMatchLoops();
    state.playMode = false;
    updateEvalVisibility();
    state.eveMode = true;
    state.eveRunning = true;
    state.evePaused = false;
    $("btnPauseEve").textContent = "Pause";

    state.eveWhiteId = s.eveWhiteId;
    state.eveBlackId = s.eveBlackId;
    state.eveControlMode = s.eveControlMode;
    state.eveWhiteElo = s.eveWhiteElo;
    state.eveBlackElo = s.eveBlackElo;
    state.eveThinkMs = s.eveThinkMs;
    if ($("eveWhiteSelect")) $("eveWhiteSelect").value = s.eveWhiteId;
    if ($("eveBlackSelect")) $("eveBlackSelect").value = s.eveBlackId;
    if ($("eveControlMode")) $("eveControlMode").value = s.eveControlMode;

    state.startFen = s.startFen;
    state.moves = s.moves.map((m) => ({ ...m }));
    state.ply = s.ply;
    state.whiteName = s.whiteName;
    state.blackName = s.blackName;
    state.whiteIconKind = s.whiteIconKind;
    state.blackIconKind = s.blackIconKind;
    if (Boolean(s.flipped) !== board.flipped) board.flip();
    updatePlayerLabels();
    syncResumeButtons();
    await syncPosition(false, false);
    await runNextEveTurn();
  });

  $("btnStartEve").addEventListener("click", async () => {
    if (state.engines.length === 0) {
      showToast("Add at least one engine first");
      switchView("engines");
      return;
    }
    stopMatchLoops();
    state.savedEveSession = null;
    state.playMode = false;
    updateEvalVisibility();
    state.eveMode = true;
    state.eveRunning = true;
    state.evePaused = false;
    $("btnPauseEve").textContent = "Pause";

    state.eveWhiteId = $("eveWhiteSelect").value;
    state.eveBlackId = $("eveBlackSelect").value;
    state.eveControlMode = $("eveControlMode").value;
    state.startFen = START_FEN;
    state.moves = [];
    state.ply = 0;
    state.classifyEpoch++;
    syncResumeButtons();

    const wEng = state.engines.find((e) => e.id === state.eveWhiteId);
    const bEng = state.engines.find((e) => e.id === state.eveBlackId);
    state.whiteName = wEng ? wEng.name : "White Engine";
    state.blackName = bEng ? bEng.name : "Black Engine";
    state.whiteIconKind = wEng ? (wEng.kind || "custom") : "";
    state.blackIconKind = bEng ? (bEng.kind || "custom") : "";
    updatePlayerLabels();

    await syncPosition(false, false);
    saveEveSession();
    await runNextEveTurn();
  });

  $("btnPauseEve").addEventListener("click", () => {
    if (!state.eveMode || !state.eveRunning) return;
    state.evePaused = !state.evePaused;
    $("btnPauseEve").textContent = state.evePaused ? "Resume" : "Pause";
    if (!state.evePaused && state.eveControlMode === "auto") {
      runNextEveTurn();
    }
  });

  $("btnStepEve").addEventListener("click", async () => {
    if (!state.eveMode) {
      showToast("Start an Engine vs Engine match first");
      return;
    }
    if (state.pendingMove) {
      const found = state.legalMoves.find((m) => m.uci === state.pendingMove.uci);
      if (found) await commitMoveOnBoard(found);
      if (state.eveRunning && !state.evePaused) await runNextEveTurn();
    } else {
      state.eveRunning = true;
      state.evePaused = false;
      await runNextEveTurn();
    }
  });

  let searchTimer = null;
  $("openingSearch").addEventListener("input", (e) => {
    clearTimeout(searchTimer);
    searchTimer = setTimeout(() => searchOpenings(e.target.value), 120);
  });

  // Dropzone & Path Register
  const dz = $("engineDropzone");
  const fileIn = $("engineFileInput");
  dz.addEventListener("click", () => fileIn.click());
  fileIn.addEventListener("change", () => {
    if (fileIn.files && fileIn.files[0]) uploadEngineFile(fileIn.files[0]);
  });
  dz.addEventListener("dragover", (ev) => {
    ev.preventDefault();
    dz.classList.add("drag-over");
  });
  dz.addEventListener("dragleave", () => dz.classList.remove("drag-over"));
  dz.addEventListener("drop", (ev) => {
    ev.preventDefault();
    dz.classList.remove("drag-over");
    if (ev.dataTransfer.files && ev.dataTransfer.files[0]) {
      uploadEngineFile(ev.dataTransfer.files[0]);
    }
  });

  $("btnRegisterPath").addEventListener("click", async () => {
    const path = $("enginePathInput").value.trim();
    if (!path) return;
    const res = await apiPost("/api/engines/register-path", { path });
    if (!res.ok) {
      showToast(res.error || "Failed to register path");
      return;
    }
    $("enginePathInput").value = "";
    showToast(`Added ${res.engine.name}`);
    await refreshEngines();
    syncPosition(!state.eveMode, false);
  });

  function updateDownloadButtonProgress(dl) {
    const st = $("engineDownloadStatus");
    if (dl && dl.message) {
      st.classList.remove("hidden");
      st.textContent = dl.message;
    }
    document.querySelectorAll("[data-download]").forEach((btn) => {
      const labelEl = btn.querySelector(".dl-btn-label");
      const fillEl = btn.querySelector(".dl-btn-fill");
      if (!btn.dataset.origLabel && labelEl) {
        btn.dataset.origLabel = labelEl.textContent;
      }
      if (dl && dl.active && btn.dataset.download === dl.target) {
        btn.disabled = true;
        const pct = Number(dl.progress || 0);
        if (pct <= 5) {
          btn.classList.add("is-indeterminate");
          if (fillEl) fillEl.style.width = "45%";
        } else {
          btn.classList.remove("is-indeterminate");
          if (fillEl) fillEl.style.width = `${Math.min(100, pct)}%`;
        }
        if (labelEl) {
          const shortName = (btn.dataset.origLabel || "").split("·")[0].split("(")[0].trim();
          labelEl.textContent = pct > 0 ? `${shortName} (${pct}%)` : `${shortName}...`;
        }
      } else {
        btn.disabled = false;
        btn.classList.remove("is-indeterminate");
        if (fillEl) fillEl.style.width = "0%";
        if (labelEl && btn.dataset.origLabel) labelEl.textContent = btn.dataset.origLabel;
      }
    });
    syncDownloadStrikethrough();
  }

  document.querySelectorAll("[data-download]").forEach((btn) => {
    const labelEl = btn.querySelector(".dl-btn-label");
    if (labelEl) btn.dataset.origLabel = labelEl.textContent;
    btn.addEventListener("click", async () => {
      const preset = btn.dataset.download;
      updateDownloadButtonProgress({
        active: true,
        target: preset,
        progress: 2,
        message: `Starting ${btn.dataset.origLabel || preset} download...`
      });
      await apiPost("/api/engines/download", { preset });
    });
  });

  document.addEventListener("keydown", (ev) => {
    if (ev.target.tagName === "INPUT" || ev.target.tagName === "TEXTAREA" || ev.target.tagName === "SELECT") return;
    if (ev.key === "ArrowLeft") jumpToPly(state.ply - 1);
    else if (ev.key === "ArrowRight") jumpToPly(state.ply + 1);
    else if (ev.key === "Home") jumpToPly(0);
    else if (ev.key === "End") jumpToPly(state.moves.length);
    else if (ev.key.toLowerCase() === "f") { board.flip(); updatePlayerLabels(); }
  });

  let pendingRemoveEngine = null;

  function openRemoveEngineModal(eng) {
    pendingRemoveEngine = eng;
    $("removeEngineName").textContent = eng.name;
    const pText = eng.weights_path ? `${eng.exe_path} | ${eng.weights_path}` : (eng.exe_path || "");
    $("removeEnginePath").textContent = pText;
    $("btnRemoveUnloadOnly").classList.toggle("hidden", !eng.active);
    $("removeEngineModal").classList.remove("hidden");
  }

  function closeRemoveEngineModal() {
    pendingRemoveEngine = null;
    $("removeEngineModal").classList.add("hidden");
  }

  $("btnCancelRemove").addEventListener("click", closeRemoveEngineModal);
  $("removeEngineModal").addEventListener("click", (ev) => {
    if (ev.target === $("removeEngineModal")) closeRemoveEngineModal();
  });

  $("btnRemoveUnloadOnly").addEventListener("click", async () => {
    if (!pendingRemoveEngine) return;
    const id = pendingRemoveEngine.id;
    closeRemoveEngineModal();
    await apiPost("/api/engines/toggle", { id, active: false });
    await refreshEngines();
    syncPosition(!state.eveMode, false);
    showToast("Engine unloaded from memory (files kept on disk)");
  });

  $("btnRemoveUnlinkOnly").addEventListener("click", async () => {
    if (!pendingRemoveEngine) return;
    const id = pendingRemoveEngine.id;
    closeRemoveEngineModal();
    await apiPost("/api/engines/remove", { id, delete_files: false });
    await refreshEngines();
    showToast("Engine unlinked from list (files kept on disk)");
  });

  $("btnConfirmDeleteEngine").addEventListener("click", async () => {
    if (!pendingRemoveEngine) return;
    const id = pendingRemoveEngine.id;
    const nm = pendingRemoveEngine.name;
    closeRemoveEngineModal();
    await apiPost("/api/engines/remove", { id, delete_files: true });
    await refreshEngines();
    showToast(`Deleted ${nm} from storage`);
  });

  // Startup Settings Modal
  function openSettingsModal(settings, isFirstRun = false) {
    const mode = settings.startup_mode === "fixed" ? "fixed" : "resume";
    $("radioStartupResume").checked = (mode === "resume");
    $("radioStartupFixed").checked = (mode === "fixed");
    $("startupPageSelect").value = settings.startup_page || "play";
    if ($("chkSettingSound") && window.ChessSounds) {
      $("chkSettingSound").checked = !window.ChessSounds.muted;
    }
    applyUiMood(settings.ui_mood || state.uiMood || "normal");
    $("settingsModalTitle").textContent = isFirstRun
      ? "Welcome — Choose Your Default Startup Screen"
      : "Settings & Preferences";
    $("settingsModal").classList.remove("hidden");
  }

  ["radioMoodNormal", "radioMoodHigh"].forEach((id) => {
    const el = $(id);
    if (!el) return;
    el.addEventListener("change", () => {
      if (!el.checked) return;
      applyUiMood(el.value);
      apiPost("/api/settings", { ui_mood: state.uiMood }).catch(() => {});
      showToast(state.uiMood === "high" ? "Flashy Neon ON ⚡" : "Normal UI restored");
    });
  });

  if ($("chkSettingSound")) {
    $("chkSettingSound").addEventListener("change", (e) => {
      if (!window.ChessSounds) return;
      window.ChessSounds.setMuted(!e.target.checked);
      if (!window.ChessSounds.muted) window.ChessSounds.play("move");
    });
  }

  $("btnOpenSettings").addEventListener("click", async () => {
    const settings = await apiGet("/api/settings");
    openSettingsModal(settings, false);
  });

  $("btnCloseSettings").addEventListener("click", () => {
    $("settingsModal").classList.add("hidden");
  });

  $("settingsModal").addEventListener("click", (ev) => {
    if (ev.target === $("settingsModal")) $("settingsModal").classList.add("hidden");
  });

  $("startupPageSelect").addEventListener("change", () => {
    $("radioStartupFixed").checked = true;
  });

  $("btnSaveSettings").addEventListener("click", async () => {
    const mode = $("radioStartupFixed").checked ? "fixed" : "resume";
    const page = $("startupPageSelect").value || "play";
    const mood = $("radioMoodHigh") && $("radioMoodHigh").checked ? "high" : "normal";
    applyUiMood(mood);
    await apiPost("/api/settings", {
      startup_mode: mode,
      startup_page: page,
      last_page: state.view,
      ui_mood: mood
    });
    $("settingsModal").classList.add("hidden");
    showToast(mode === "resume" ? "Startup: Resume last visited screen" : `Startup: Always open ${page}`);
  });

  // Boot
  (async () => {
    connectWebSocket();
    const [st, settings] = await Promise.all([apiGet("/api/state"), apiGet("/api/settings")]);
    applyUiMood(settings.ui_mood || state.uiMood || "normal");
    $("openingsCountLabel").textContent = `${st.openings_count || 0} ECO openings indexed`;
    if (st.engines_dir) {
      $("enginesStorageNote").textContent = `Saved into ${st.engines_dir} (never your Downloads folder)`;
    }
    state.engines = st.engines || [];
    renderEngines();
    if (st.download && st.download.active) {
      updateDownloadButtonProgress(st.download);
    }
    await refreshMyGames();
    await searchOpenings("");
    await loadEndgames();

    const validViews = new Set(["analysis", "mygames", "play", "eve", "openings", "endgames", "mistakes", "engines"]);
    let initialView = "play";
    if (settings.startup_mode === "resume" && validViews.has(settings.last_page)) {
      initialView = settings.last_page;
    } else if (settings.startup_mode === "fixed" && validViews.has(settings.startup_page)) {
      initialView = settings.startup_page;
    }

    booted = true;
    switchView(initialView, true);
    if (initialView !== "analysis" && initialView !== "openings" && initialView !== "endgames") {
      await syncPosition(false, false);
    }

    if (!settings.startup_mode || settings.startup_mode === "ask") {
      openSettingsModal(settings, true);
    }
  })();
})();
