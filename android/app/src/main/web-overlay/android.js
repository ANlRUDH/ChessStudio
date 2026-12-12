/*
 * Chess Studio — Android WebView touch, layout and platform bridge.
 *
 * Loaded after /board.js and /app.js only in the Android app (the native
 * server injects this script into index.html). Keeps the desktop app untouched.
 *
 * Responsibilities:
 *   1. Touch gestures on the board (long press draws right-click arrows).
 *   2. Phone layout (< 1200px wide):
 *        - compact static topbar + 4x2 visible mode grid + 1-row board actions
 *        - docked mobile sub-tabs below the board so the board stays locked on
 *          screen while browsing moves, best lines, eval graph, openings, etc.
 *        - pins the moves navigation strip (|< < > >| Analyze Match) at bottom
 *   3. Clipboard & file helpers bridging to AndroidBridge.
 *   4. Android wording adjustments (ELF engines, downloaded PIE builds).
 *   5. Android back button & background analysis pause/resume.
 */
(() => {
  "use strict";

  const root = document.documentElement;
  root.classList.add("cs-android");

  const bridge = window.AndroidBridge || null;
  const $ = (id) => document.getElementById(id);

  // ---------------------------------------------------------------------------
  // 1. Touch arrows: hold >= 360ms on a square and drag to draw/toggle an arrow.
  // ---------------------------------------------------------------------------
  const LONG_PRESS_MS = 380;
  const DRAG_CANCEL_PX = 4;

  if (typeof window.ChessBoardWidget === "function") {
    const BaseBoard = window.ChessBoardWidget;

    class TouchBoardWidget extends BaseBoard {
      bindPointerEvents() {
        super.bindPointerEvents();

        let timer = null;
        let activePointer = null;
        let startSq = null;
        let startX = 0;
        let startY = 0;
        let arrowMode = false;

        const cancelTimer = () => {
          if (timer !== null) {
            clearTimeout(timer);
            timer = null;
          }
        };

        const endArrowMode = () => {
          cancelTimer();
          activePointer = null;
          startSq = null;
          arrowMode = false;
        };

        this.boardEl.addEventListener("pointerdown", (ev) => {
          if (ev.pointerType === "mouse") return;
          if (this.editorMode) return;
          if (this.promoEl && !this.promoEl.classList.contains("hidden")) return;
          if (ev.button && ev.button !== 0) return;

          const sq = this.squareAtPoint(ev.clientX, ev.clientY);
          if (!sq) return;

          cancelTimer();
          activePointer = ev.pointerId;
          startSq = sq;
          startX = ev.clientX;
          startY = ev.clientY;
          arrowMode = false;

          timer = setTimeout(() => {
            timer = null;
            if (activePointer !== ev.pointerId) return;
            if (this.dragState && this.dragState.active) return;
            arrowMode = true;
            document.body.classList.remove("is-dragging-piece");
            if (this.dragState && this.dragState.ghostEl) this.dragState.ghostEl.remove();
            this.dragState = null;
            this.selectedSq = null;
            this.render();
            document.querySelectorAll(".drag-ghost").forEach((g) => g.remove());
            if (navigator.vibrate) {
              try { navigator.vibrate(14); } catch {}
            }
          }, LONG_PRESS_MS);
        }, true);

        this.boardEl.addEventListener("pointermove", (ev) => {
          if (ev.pointerId !== activePointer || ev.pointerType === "mouse") return;
          if (arrowMode) {
            ev.preventDefault();
            ev.stopImmediatePropagation();
            return;
          }
          if ((this.dragState && this.dragState.active) || Math.hypot(ev.clientX - startX, ev.clientY - startY) > DRAG_CANCEL_PX) {
            cancelTimer();
          }
        }, true);

        const onUpOrCancel = (ev) => {
          if (ev.pointerId !== activePointer || ev.pointerType === "mouse") return;
          if (arrowMode) {
            ev.preventDefault();
            ev.stopImmediatePropagation();
            const origin = startSq;
            const target = ev.type === "pointercancel" ? null : this.squareAtPoint(ev.clientX, ev.clientY);
            endArrowMode();
            if (origin) {
              if (target && target !== origin) {
                const idx = this.userArrows.findIndex((a) => a.from === origin && a.to === target);
                if (idx >= 0) this.userArrows.splice(idx, 1);
                else this.userArrows.push({ from: origin, to: target, color: "#f59e0b", opacity: 0.78 });
                this.renderUserArrows();
              } else if (target === origin) {
                this.userArrows = [];
                this.renderUserArrows();
              }
            }
            return;
          }
          endArrowMode();
        };

        this.boardEl.addEventListener("pointerup", onUpOrCancel, true);
        this.boardEl.addEventListener("pointercancel", onUpOrCancel, true);
      }
    }

    window.ChessBoardWidget = TouchBoardWidget;
  }

  // ---------------------------------------------------------------------------
  // 2. Phone layout + docked mobile workspace.
  // ---------------------------------------------------------------------------
  const phoneQuery = window.matchMedia("(max-width: 1199px)");
  const compactQuery = window.matchMedia("(max-width: 720px)");

  const topbarLeft = document.querySelector(".topbar-left");
  const settingsBtn = $("btnOpenSettings");
  const wsDot = $("wsStatus");
  const boardActions = $("boardTopbarActions");
  const workspace = $("boardWorkspace");
  const colCenter = workspace ? workspace.querySelector(".col-center") : null;

  const evalPanel = $("evalPanel");
  const linesPanel = document.querySelector(".lines-panel");
  const movesPanel = document.querySelector(".moves-panel");
  const movesNav = document.querySelector(".moves-nav");
  const matchProgressWrap = $("matchProgressWrap");
  const guidedPrompt = $("guidedPrompt");
  const gameStatusBanner = $("gameStatusBanner");
  const contextPanels = Array.from(document.querySelectorAll(".context-panel"));

  const anchor = (el) => {
    if (!el || !el.parentNode) return null;
    const c = document.createComment("cs-anchor");
    el.parentNode.insertBefore(c, el);
    return c;
  };
  const restoreAt = (el, c) => {
    if (el && c && c.parentNode) c.parentNode.insertBefore(el, c.nextSibling);
  };

  const settingsAnchor = anchor(settingsBtn);
  const wsAnchor = anchor(wsDot);
  const actionsAnchor = anchor(boardActions);
  const evalAnchor = anchor(evalPanel);
  const linesAnchor = anchor(linesPanel);
  const movesAnchor = anchor(movesPanel);
  const navAnchor = anchor(movesNav);
  const progressAnchor = anchor(matchProgressWrap);
  const guidedAnchor = anchor(guidedPrompt);
  const statusBannerAnchor = anchor(gameStatusBanner);
  const contextAnchors = contextPanels.map((p) => [p, anchor(p)]);

  const headerTools = document.createElement("div");
  headerTools.className = "cs-header-tools";
  if (topbarLeft && topbarLeft.parentNode) {
    topbarLeft.parentNode.insertBefore(headerTools, topbarLeft.nextSibling);
  }

  // Docked panel container used only on phones (< 1200px) so all controls and
  // lists stay reachable without scrolling the chessboard off screen.
  const subdock = document.createElement("div");
  subdock.className = "cs-subdock";

  const subtabsBar = document.createElement("div");
  subtabsBar.className = "cs-subtabs";
  subtabsBar.setAttribute("role", "tablist");

  const PANEL_TAB_LABELS = {
    analysis: "Import",
    play: "Play",
    eve: "Match",
    openings: "Openings",
    endgames: "Drills",
    mistakes: "Mistakes",
  };
  const BOARD_VIEWS = new Set(["analysis", "play", "eve", "openings", "endgames", "mistakes"]);

  const subtabDefs = [
    { id: "panel", label: "Tools" },
    { id: "moves", label: "Moves" },
    { id: "lines", label: "Best Lines" },
    { id: "eval", label: "Eval" },
  ];
  const subtabBtns = {};
  subtabDefs.forEach((def) => {
    const b = document.createElement("button");
    b.type = "button";
    b.className = "cs-subtab";
    b.dataset.subtab = def.id;
    b.textContent = def.label;
    b.addEventListener("click", () => setSubtab(def.id));
    subtabBtns[def.id] = b;
    subtabsBar.appendChild(b);
  });

  const dockBody = document.createElement("div");
  dockBody.className = "cs-dock-body";

  const dockFooter = document.createElement("div");
  dockFooter.className = "cs-dock-footer";

  const dockBanners = document.createElement("div");
  dockBanners.className = "cs-dock-banners";

  subdock.appendChild(subtabsBar);
  subdock.appendChild(dockBanners);
  subdock.appendChild(dockBody);
  subdock.appendChild(dockFooter);

  function setSubtab(id) {
    root.dataset.csSubtab = id;
    Object.entries(subtabBtns).forEach(([k, btn]) => {
      btn.classList.toggle("active", k === id);
    });
    dockBody.scrollTop = 0;
  }

  function defaultSubtabForView(view) {
    if (view === "analysis") return "lines";
    if (view === "play" || view === "eve" || view === "openings" || view === "endgames" || view === "mistakes") {
      return "panel";
    }
    return "lines";
  }

  function refreshSubtabChrome() {
    const view = root.dataset.csView || "analysis";
    const panelBtn = subtabBtns.panel;
    if (panelBtn) {
      panelBtn.textContent = PANEL_TAB_LABELS[view] || "Tools";
    }
    // Order tabs contextually: in Analysis, Best Lines comes first; outside Analysis,
    // the mode control tab (Play / Openings / Drills / Mistakes) comes first.
    const order = view === "analysis"
      ? ["lines", "moves", "panel", "eval"]
      : ["panel", "moves", "lines", "eval"];
    order.forEach((id) => {
      if (subtabBtns[id]) subtabsBar.appendChild(subtabBtns[id]);
    });
    const isBoardView = phoneQuery.matches && BOARD_VIEWS.has(view);
    const isMyGamesView = phoneQuery.matches && view === "mygames";
    root.classList.toggle("cs-phone-board-mode", isBoardView);
    root.classList.toggle("cs-phone-mygames-mode", isMyGamesView);
  }

  // Compact mobile labels for top tabs & 1-row board action buttons.
  const TAB_COMPACT_LABELS = {
    play: "Play Bot",
    eve: "Bot vs Bot",
    engines: "Engines",
  };
  const ACTION_SHORT_LABELS = {
    btnFlip: "Flip",
    btnClearBoard: "Clear",
    btnBoardEditor: "Editor",
    btnCopyFen: "FEN",
    btnCopyPgn: "PGN",
    btnReset: "Reset",
  };

  const syncCompactLabels = () => {
    const compact = compactQuery.matches;
    document.querySelectorAll(".mode-tab").forEach((btn) => {
      const view = btn.dataset.view || "";
      if (!btn.dataset.fullLabel) btn.dataset.fullLabel = btn.textContent.trim();
      btn.textContent = (compact && TAB_COMPACT_LABELS[view]) ? TAB_COMPACT_LABELS[view] : btn.dataset.fullLabel;
    });
    Object.entries(ACTION_SHORT_LABELS).forEach(([id, shortTxt]) => {
      const btn = $(id);
      if (!btn) return;
      if (id === "btnBoardEditor" && btn.classList.contains("btn-accent")) {
        btn.textContent = "Done";
        return;
      }
      if (!btn.dataset.fullLabel) btn.dataset.fullLabel = btn.textContent.trim();
      btn.textContent = compact ? shortTxt : btn.dataset.fullLabel;
    });
  };
  const editorBtnEl = $("btnBoardEditor");
  if (editorBtnEl) {
    new MutationObserver(() => syncCompactLabels()).observe(editorBtnEl, { attributes: true, attributeFilter: ["class"] });
  }

  const applyLayout = () => {
    syncCompactLabels();
    if (phoneQuery.matches) {
      if (wsDot) headerTools.appendChild(wsDot);
      if (settingsBtn) headerTools.appendChild(settingsBtn);
      if (boardActions && workspace) {
        boardActions.classList.add("cs-board-actions");
        workspace.insertBefore(boardActions, workspace.firstChild);
      }
      if (workspace) {
        if (colCenter && colCenter.nextSibling !== subdock) {
          workspace.insertBefore(subdock, colCenter.nextSibling);
        } else if (!colCenter) {
          workspace.appendChild(subdock);
        }
        if (linesPanel) dockBody.appendChild(linesPanel);
        if (movesPanel) dockBody.appendChild(movesPanel);
        if (evalPanel) dockBody.appendChild(evalPanel);
        contextPanels.forEach((p) => dockBody.appendChild(p));
        if (guidedPrompt) dockBanners.appendChild(guidedPrompt);
        if (gameStatusBanner) dockBanners.appendChild(gameStatusBanner);
        if (movesNav) dockFooter.appendChild(movesNav);
        if (matchProgressWrap) dockFooter.appendChild(matchProgressWrap);
      }
    } else {
      restoreAt(settingsBtn, settingsAnchor);
      restoreAt(wsDot, wsAnchor);
      if (boardActions) boardActions.classList.remove("cs-board-actions");
      restoreAt(boardActions, actionsAnchor);
      restoreAt(evalPanel, evalAnchor);
      restoreAt(linesPanel, linesAnchor);
      restoreAt(movesPanel, movesAnchor);
      restoreAt(guidedPrompt, guidedAnchor);
      restoreAt(gameStatusBanner, statusBannerAnchor);
      restoreAt(movesNav, navAnchor);
      restoreAt(matchProgressWrap, progressAnchor);
      contextAnchors.forEach(([p, c]) => restoreAt(p, c));
      if (subdock.parentNode) subdock.parentNode.removeChild(subdock);
    }
    refreshSubtabChrome();
  };

  if (compactQuery.addEventListener) compactQuery.addEventListener("change", syncCompactLabels);
  else if (compactQuery.addListener) compactQuery.addListener(syncCompactLabels);

  if (phoneQuery.addEventListener) phoneQuery.addEventListener("change", applyLayout);
  else if (phoneQuery.addListener) phoneQuery.addListener(applyLayout);

  const syncViewAttr = (isViewSwitch) => {
    const active = document.querySelector(".mode-tab.active");
    const nextView = active ? (active.dataset.view || "") : "";
    const changed = root.dataset.csView !== nextView;
    if (nextView) root.dataset.csView = nextView;
    if (isViewSwitch || changed || !root.dataset.csSubtab) {
      setSubtab(defaultSubtabForView(root.dataset.csView));
    }
    refreshSubtabChrome();
  };

  const tabs = document.querySelector(".mode-tabs");
  if (tabs) {
    new MutationObserver(() => {
      const prevView = root.dataset.csView;
      syncViewAttr(false);
      if (phoneQuery.matches && root.dataset.csView !== prevView) {
        window.scrollTo(0, 0);
      }
    }).observe(tabs, { subtree: true, attributes: true, attributeFilter: ["class"] });
  }

  // Starting a game or match in Play Bot / Bot vs Bot switches the bottom dock to
  // Moves so the sliders stay out of the way while playing.
  const autoShowMovesOnStart = (btnId) => {
    const btn = $(btnId);
    if (!btn) return;
    btn.addEventListener("click", () => {
      if (phoneQuery.matches) setSubtab("moves");
    });
  };
  autoShowMovesOnStart("btnStartPlay");
  autoShowMovesOnStart("btnResumePlay");
  autoShowMovesOnStart("btnStartEve");
  autoShowMovesOnStart("btnResumeEve");

  applyLayout();
  syncViewAttr(true);

  // ---------------------------------------------------------------------------
  // 2b. My Games mobile collapsible sections (Top Stats/Filters + Middle Map).
  // ---------------------------------------------------------------------------
  const myGamesPage = $("myGamesPage");
  const myGamesToolbar = myGamesPage ? myGamesPage.querySelector(".mygames-toolbar") : null;
  const myGamesHeaderPanel = myGamesPage ? myGamesPage.querySelector(".full-page-header") : null;
  const myGamesMapPanel = myGamesPage ? myGamesPage.querySelector(".mygames-map-panel") : null;
  const myGamesMapHead = myGamesMapPanel ? myGamesMapPanel.querySelector(".panel-head") : null;

  if (myGamesHeaderPanel && myGamesToolbar) {
    const titleBlock = myGamesToolbar.firstElementChild;
    if (titleBlock) titleBlock.classList.add("cs-mygames-title-row");
    const statsToggle = document.createElement("button");
    statsToggle.type = "button";
    statsToggle.className = "btn btn-xs btn-ghost cs-collapse-btn";
    const syncStatsToggle = () => {
      const collapsed = myGamesHeaderPanel.classList.contains("cs-collapsed");
      statsToggle.textContent = collapsed ? "Show Stats & Filters ▾" : "Hide Stats ▴";
    };
    statsToggle.addEventListener("click", () => {
      myGamesHeaderPanel.classList.toggle("cs-collapsed");
      syncStatsToggle();
    });
    if (titleBlock) {
      titleBlock.appendChild(statsToggle);
    } else {
      myGamesToolbar.insertBefore(statsToggle, myGamesToolbar.firstChild);
    }
    syncStatsToggle();
  }

  if (myGamesMapPanel && myGamesMapHead) {
    // Collapse the world map by default on mobile so synced matches have space.
    myGamesMapPanel.classList.add("cs-collapsed");
    const mapToggle = document.createElement("button");
    mapToggle.type = "button";
    mapToggle.className = "btn btn-xs btn-ghost cs-collapse-btn";
    const syncMapToggle = () => {
      const collapsed = myGamesMapPanel.classList.contains("cs-collapsed");
      mapToggle.textContent = collapsed ? "Expand Map ▾" : "Collapse ▴";
    };
    mapToggle.addEventListener("click", () => {
      myGamesMapPanel.classList.toggle("cs-collapsed");
      syncMapToggle();
    });
    const headTitleBlock = myGamesMapHead.firstElementChild;
    if (headTitleBlock) headTitleBlock.classList.add("cs-map-title-row");
    myGamesMapHead.appendChild(mapToggle);
    syncMapToggle();
  }

  // ---------------------------------------------------------------------------
  // 3. Clipboard: WebView blocks navigator.clipboard without HTTPS.
  // ---------------------------------------------------------------------------
  if (bridge && typeof bridge.copyText === "function") {
    const fallbackCopy = (text) => {
      bridge.copyText(String(text || ""));
      return Promise.resolve();
    };
    try {
      if (navigator.clipboard && typeof navigator.clipboard.writeText === "function") {
        navigator.clipboard.writeText = fallbackCopy;
      } else {
        Object.defineProperty(navigator, "clipboard", {
          configurable: true,
          value: { writeText: fallbackCopy },
        });
      }
    } catch {}
  }

  // ---------------------------------------------------------------------------
  // 4. Engines page wording (Android runs ELF engine binaries, not .exe files).
  // ---------------------------------------------------------------------------
  const setText = (sel, text) => {
    const el = document.querySelector(sel);
    if (el) el.textContent = text;
  };
  setText("#engineDropzone .dropzone-title", "Tap to add a UCI engine binary (Android ARM64) or Lc0 weights (.pb.gz)");
  setText("#engineDropzone .dropzone-sub", "The file is copied into the app's engines/custom folder");
  const pathInput = $("enginePathInput");
  if (pathInput) pathInput.placeholder = "Full path to an engine binary on this device";
  const addPanel = $("engineDropzone") && $("engineDropzone").closest(".engines-add-panel");
  if (addPanel) {
    const title = addPanel.querySelector(".panel-title");
    const sub = addPanel.querySelector(".panel-sub");
    if (title) title.textContent = "Add or Link Your Own Engine";
    if (sub) sub.textContent = "Pick an Android ARM64 UCI engine or .pb.gz weights (copied to engines/custom), or link a file path in place";
  }
  const fileInput = $("engineFileInput");
  if (fileInput) fileInput.removeAttribute("accept");

  const bundled = (() => {
    try { return bridge && bridge.bundledEngines ? String(bridge.bundledEngines()) : ""; } catch { return ""; }
  })();
  const sfBtnLabel = document.querySelector('[data-download="stockfish-latest"] .dl-btn-label');
  if (sfBtnLabel) {
    sfBtnLabel.textContent = bundled.split(",").includes("stockfish")
      ? "Stockfish · ~3600+ Elo (packaged with the app)"
      : "Stockfish 19 · ~3600+ Elo (~94 MiB download)";
  }
  const caissaBtnLabel = document.querySelector('[data-download="caissa-latest"] .dl-btn-label');
  if (caissaBtnLabel) caissaBtnLabel.textContent = "Caissa 2.0 · ~3550 Elo (~80 MiB download)";
  const berserkBtnLabel = document.querySelector('[data-download="berserk-latest"] .dl-btn-label');
  if (berserkBtnLabel) berserkBtnLabel.textContent = "Berserk 14 · ~3500 Elo (~27 MiB download)";
  const presets = document.querySelector(".preset-btns");
  if (presets && presets.parentNode) {
    const note = document.createElement("div");
    note.className = "cs-android-note";
    note.textContent = "Stockfish 19, Caissa, Berserk and Lc0 + Maia download ARM64 Android builds automatically. Obsidian upstream requires x86 CPU instructions and has no Android ARM64 build; add custom Android engines with \"Tap to add\" below.";
    presets.parentNode.insertBefore(note, presets.nextSibling);
  }

  // ---------------------------------------------------------------------------
  // 5. Android back button (called from MainActivity).
  // ---------------------------------------------------------------------------
  window.__csAndroidBack = () => {
    const open = (id) => {
      const el = $(id);
      return el && !el.classList.contains("hidden");
    };
    if (open("removeEngineModal")) { $("btnCancelRemove").click(); return true; }
    if (open("settingsModal")) { $("btnCloseSettings").click(); return true; }
    return false;
  };

  // ---------------------------------------------------------------------------
  // 6. World map: a tap shows the country tooltip that desktop shows on hover.
  // ---------------------------------------------------------------------------
  let mapTipTimer = null;
  document.addEventListener("pointerdown", (ev) => {
    if (ev.pointerType === "mouse") return;
    const el = ev.target && ev.target.closest ? ev.target.closest("#worldMapWrap [data-country]") : null;
    if (!el) return;
    el.dispatchEvent(new PointerEvent("pointermove", { clientX: ev.clientX, clientY: ev.clientY, bubbles: false }));
    clearTimeout(mapTipTimer);
    mapTipTimer = setTimeout(() => el.dispatchEvent(new PointerEvent("pointerleave", { bubbles: false })), 2600);
  }, true);

  // ---------------------------------------------------------------------------
  // 7. Pause analysis when backgrounded; resume cleanly on return.
  // ---------------------------------------------------------------------------
  document.addEventListener("visibilitychange", () => {
    if (document.hidden) {
      fetch("/api/board/stop", { method: "POST", headers: { "Content-Type": "application/json" }, body: "{}" }).catch(() => {});
      return;
    }
    const view = root.dataset.csView;
    if (view === "analysis" || view === "openings" || view === "endgames") {
      const limit = $("searchLimitSelect");
      if (limit) limit.dispatchEvent(new Event("change"));
    }
  });
})();
