"use strict";
// Adaptive Windows resolution/DPI scaling and light/dark theme for WSM Manager & Setup.
// Syncs with native WsmManager.exe (DWM titlebar, Mica, WebView2 zoom) and wsmd /api/settings/appearance.
(() => {
  const THEME_KEY = "wsm.theme";
  const ZOOM_KEY = "wsm.zoom";
  const ZOOM_STEPS = [75, 85, 90, 100, 110, 125, 150, 175, 200];
  const VALID_THEMES = new Set(["auto", "light", "dark"]);
  const API = location.origin.startsWith("http") ? location.origin : "http://127.0.0.1:17421";
  const hasNativeHost = () => Boolean(window.chrome?.webview?.postMessage);

  const mediaDark = window.matchMedia ? window.matchMedia("(prefers-color-scheme: dark)") : null;

  const state = {
    themeMode: "auto",
    systemTheme: mediaDark && !mediaDark.matches ? "light" : "dark",
    zoomMode: "auto",
    zoomPercent: 100,
    recommendedZoom: 100,
    dpi: 96,
    dpiScale: Math.round((window.devicePixelRatio || 1) * 100),
    workWidth: Math.round((window.screen?.availWidth || window.innerWidth || 1920) * (window.devicePixelRatio || 1)),
    workHeight: Math.round((window.screen?.availHeight || window.innerHeight || 1080) * (window.devicePixelRatio || 1)),
    logicalWidth: Math.round(window.screen?.availWidth || window.innerWidth || 1920),
    logicalHeight: Math.round(window.screen?.availHeight || window.innerHeight || 1080),
  };

  function readSavedTheme() {
    try {
      const v = (localStorage.getItem(THEME_KEY) || "").trim().toLowerCase();
      return VALID_THEMES.has(v) ? v : "auto";
    } catch { return "auto"; }
  }

  function readSavedZoom() {
    try {
      const v = (localStorage.getItem(ZOOM_KEY) || "").trim().toLowerCase();
      if (!v || v === "auto") return { mode: "auto", percent: 100 };
      const n = Number(v);
      if (Number.isInteger(n) && n >= 75 && n <= 200) return { mode: "custom", percent: n };
    } catch {}
    return { mode: "auto", percent: 100 };
  }

  function recommendZoom(logicalW, logicalH) {
    if (!logicalW || !logicalH) return 100;
    if (logicalW < 960 || logicalH < 600) return 85;
    if (logicalW < 1120 || logicalH < 700) return 90;
    if (logicalW >= 3200 && logicalH >= 1700) return 125;
    if (logicalW >= 2400 && logicalH >= 1300) return 110;
    return 100;
  }

  function computeBrowserMetrics() {
    const dpr = Math.max(0.5, window.devicePixelRatio || 1);
    const logicalW = Math.max(320, Math.round(window.screen?.availWidth || window.innerWidth || 1280));
    const logicalH = Math.max(240, Math.round(window.screen?.availHeight || window.innerHeight || 720));
    state.dpi = Math.round(dpr * 96);
    state.dpiScale = Math.round(dpr * 100);
    state.logicalWidth = logicalW;
    state.logicalHeight = logicalH;
    state.workWidth = Math.round(logicalW * dpr);
    state.workHeight = Math.round(logicalH * dpr);
    state.recommendedZoom = recommendZoom(logicalW, logicalH);
    if (state.zoomMode === "auto") state.zoomPercent = state.recommendedZoom;
  }

  function effectiveTheme() {
    return state.themeMode === "auto" ? state.systemTheme : state.themeMode;
  }

  // Apply theme attribute immediately (before first paint) to avoid light/dark flash.
  state.themeMode = readSavedTheme();
  const initialZoom = readSavedZoom();
  state.zoomMode = initialZoom.mode;
  state.zoomPercent = initialZoom.percent;
  computeBrowserMetrics();
  document.documentElement.dataset.theme = effectiveTheme();
  document.documentElement.dataset.themeMode = state.themeMode;

  const THEME_ICONS = {
    auto: `<svg viewBox="0 0 20 20" aria-hidden="true"><circle cx="10" cy="10" r="7"/><path d="M10 3a7 7 0 0 1 0 14z" fill="currentColor" stroke="none"/></svg>`,
    light: `<svg viewBox="0 0 20 20" aria-hidden="true"><circle cx="10" cy="10" r="3.6"/><path d="M10 2.2v2.1M10 15.7v2.1M17.8 10h-2.1M4.3 10H2.2M15.5 4.5l-1.5 1.5M6 14l-1.5 1.5M15.5 15.5L14 14M6 6L4.5 4.5"/></svg>`,
    dark: `<svg viewBox="0 0 20 20" aria-hidden="true"><path d="M15.8 12.6A6.4 6.4 0 0 1 7.4 4.2a6.6 6.6 0 1 0 8.4 8.4Z"/></svg>`,
  };

  function applyDom() {
    const eff = effectiveTheme();
    document.documentElement.dataset.theme = eff;
    document.documentElement.dataset.themeMode = state.themeMode;

    // Native WebView2 applies zoom via ICoreWebView2Controller::put_ZoomFactor; in a normal
    // browser fallback, use CSS zoom so controls still work when previewing in Edge/Chrome.
    if (!hasNativeHost()) {
      const pct = state.zoomMode === "auto" ? state.recommendedZoom : state.zoomPercent;
      state.zoomPercent = pct;
      document.documentElement.style.zoom = pct === 100 ? "" : String(pct / 100);
    } else {
      document.documentElement.style.zoom = "";
    }

    // Quick theme toggle button (header / setup rail)
    const toggle = document.getElementById("theme-toggle");
    if (toggle) {
      toggle.innerHTML = THEME_ICONS[state.themeMode] || THEME_ICONS.auto;
      const modeDesc = state.themeMode === "auto"
        ? `Theme: Auto (${eff === "light" ? "Light mode" : "Dark mode"}) · click to switch`
        : state.themeMode === "light"
          ? "Theme: Light mode · click to switch"
          : "Theme: Dark mode · click to switch";
      toggle.title = modeDesc;
      toggle.setAttribute("aria-label", modeDesc);
      toggle.dataset.mode = state.themeMode;
    }

    // Quick zoom controls (header / setup rail)
    const zoomReset = document.getElementById("zoom-reset");
    const zoomOut = document.getElementById("zoom-out");
    const zoomIn = document.getElementById("zoom-in");
    if (zoomReset) {
      zoomReset.textContent = state.zoomMode === "auto"
        ? (state.zoomPercent === 100 ? "Auto" : `Auto · ${state.zoomPercent}%`)
        : `${state.zoomPercent}%`;
      const tip = state.zoomMode === "auto"
        ? `Adaptive display scale (${state.zoomPercent}% for ${state.workWidth} × ${state.workHeight} at ${state.dpiScale}% Windows scaling)`
        : `Custom display scale (${state.zoomPercent}%) · click to reset to Auto`;
      zoomReset.title = tip;
      zoomReset.setAttribute("aria-label", tip);
      zoomReset.dataset.auto = String(state.zoomMode === "auto");
    }
    if (zoomOut) zoomOut.disabled = state.zoomPercent <= ZOOM_STEPS[0];
    if (zoomIn) zoomIn.disabled = state.zoomPercent >= ZOOM_STEPS[ZOOM_STEPS.length - 1];

    // Settings > General > Appearance segmented buttons
    document.querySelectorAll(".theme-seg button[data-theme-choice]").forEach((btn) => {
      const on = btn.dataset.themeChoice === state.themeMode;
      btn.classList.toggle("on", on);
      btn.setAttribute("aria-pressed", String(on));
    });
    const themeNote = document.getElementById("theme-note");
    if (themeNote) {
      const winLabel = state.systemTheme === "light" ? "Light mode" : "Dark mode";
      themeNote.textContent = state.themeMode === "auto"
        ? `Automatically matches Windows (${winLabel} on this PC).`
        : "Choose Auto to follow Windows, or lock WSM Manager to Light mode or Dark mode.";
    }

    // Settings > General > Display scale controls
    const sel = document.getElementById("manager-zoom-select");
    if (sel) {
      const want = state.zoomMode === "auto" ? "auto" : String(state.zoomPercent);
      if (![...sel.options].some((o) => o.value === want)) {
        const opt = document.createElement("option");
        opt.value = want;
        opt.textContent = `${want}%`;
        sel.appendChild(opt);
      }
      sel.value = want;
    }
    const sOut = document.getElementById("manager-zoom-out");
    const sIn = document.getElementById("manager-zoom-in");
    if (sOut) sOut.disabled = state.zoomPercent <= ZOOM_STEPS[0];
    if (sIn) sIn.disabled = state.zoomPercent >= ZOOM_STEPS[ZOOM_STEPS.length - 1];

    const zoomNote = document.getElementById("manager-zoom-note");
    if (zoomNote) {
      zoomNote.textContent = state.zoomMode === "auto"
        ? `Adapts WSM Manager to this PC's display (${state.workWidth} × ${state.workHeight}, ${state.dpiScale}% Windows scaling · ${state.zoomPercent}%).`
        : `Custom zoom (${state.zoomPercent}%) on ${state.workWidth} × ${state.workHeight} (${state.dpiScale}% Windows scaling).`;
    }

    const fitBtn = document.getElementById("manager-fit-window");
    if (fitBtn) fitBtn.hidden = !hasNativeHost();
  }

  function persistTheme(mode) {
    if (!VALID_THEMES.has(mode)) return;
    state.themeMode = mode;
    try { localStorage.setItem(THEME_KEY, mode); } catch {}
    applyDom();
    if (hasNativeHost()) {
      window.chrome.webview.postMessage(`appearance:theme:${mode}`);
    } else {
      fetch(`${API}/api/settings/appearance`, {
        method: "POST",
        body: JSON.stringify({ theme: mode }),
      }).catch(() => {});
    }
  }

  function persistZoom(value) {
    const raw = String(value).trim().toLowerCase();
    if (raw === "auto") {
      state.zoomMode = "auto";
      state.zoomPercent = state.recommendedZoom;
      try { localStorage.setItem(ZOOM_KEY, "auto"); } catch {}
    } else {
      const n = Math.max(75, Math.min(200, Math.round(Number(raw) || 100)));
      state.zoomMode = "custom";
      state.zoomPercent = n;
      try { localStorage.setItem(ZOOM_KEY, String(n)); } catch {}
    }
    applyDom();
    const wire = state.zoomMode === "auto" ? "auto" : String(state.zoomPercent);
    if (hasNativeHost()) {
      window.chrome.webview.postMessage(`appearance:zoom:${wire}`);
    } else {
      fetch(`${API}/api/settings/appearance`, {
        method: "POST",
        body: JSON.stringify({ zoom: wire }),
      }).catch(() => {});
    }
  }

  function stepZoom(dir) {
    const cur = state.zoomPercent;
    if (dir > 0) {
      const next = ZOOM_STEPS.find((v) => v > cur) ?? ZOOM_STEPS[ZOOM_STEPS.length - 1];
      persistZoom(next);
    } else {
      const prev = [...ZOOM_STEPS].reverse().find((v) => v < cur) ?? ZOOM_STEPS[0];
      persistZoom(prev);
    }
  }

  function cycleTheme() {
    const order = ["auto", "light", "dark"];
    const next = order[(order.indexOf(state.themeMode) + 1) % order.length];
    persistTheme(next);
  }

  function applyHostPayload(data) {
    if (!data || typeof data !== "object") return;
    if (VALID_THEMES.has(data.themeMode || data.theme_mode)) {
      state.themeMode = data.themeMode || data.theme_mode;
      try { localStorage.setItem(THEME_KEY, state.themeMode); } catch {}
    }
    const sys = data.systemTheme || data.system_theme;
    if (sys === "light" || sys === "dark") state.systemTheme = sys;
    const zm = data.zoomMode || data.zoom_mode;
    if (zm === "auto" || zm === "custom") state.zoomMode = zm;
    const zp = data.zoomPercent ?? data.zoom_percent;
    if (typeof zp === "number" && zp >= 75 && zp <= 200) state.zoomPercent = zp;
    const rec = data.recommendedZoom ?? data.recommended_zoom;
    if (typeof rec === "number" && rec >= 75 && rec <= 200) state.recommendedZoom = rec;
    if (typeof data.dpi === "number" && data.dpi > 0) state.dpi = data.dpi;
    const ds = data.dpiScale ?? data.dpi_scale;
    if (typeof ds === "number" && ds > 0) state.dpiScale = ds;
    const ww = data.workWidth ?? data.work_width;
    const wh = data.workHeight ?? data.work_height;
    if (typeof ww === "number" && ww > 0) state.workWidth = ww;
    if (typeof wh === "number" && wh > 0) state.workHeight = wh;
    const lw = data.logicalWidth ?? data.logical_width;
    const lh = data.logicalHeight ?? data.logical_height;
    if (typeof lw === "number" && lw > 0) state.logicalWidth = lw;
    if (typeof lh === "number" && lh > 0) state.logicalHeight = lh;
    try { localStorage.setItem(ZOOM_KEY, state.zoomMode === "auto" ? "auto" : String(state.zoomPercent)); } catch {}
    applyDom();
  }

  function bindControls() {
    const toggle = document.getElementById("theme-toggle");
    if (toggle) toggle.addEventListener("click", cycleTheme);

    const zoomOut = document.getElementById("zoom-out");
    if (zoomOut) zoomOut.addEventListener("click", () => stepZoom(-1));

    const zoomIn = document.getElementById("zoom-in");
    if (zoomIn) zoomIn.addEventListener("click", () => stepZoom(1));

    const zoomReset = document.getElementById("zoom-reset");
    if (zoomReset) zoomReset.addEventListener("click", () => persistZoom("auto"));

    document.querySelectorAll(".theme-seg button[data-theme-choice]").forEach((btn) => {
      btn.addEventListener("click", () => persistTheme(btn.dataset.themeChoice));
    });

    const sel = document.getElementById("manager-zoom-select");
    if (sel) sel.addEventListener("change", () => persistZoom(sel.value));

    const sOut = document.getElementById("manager-zoom-out");
    if (sOut) sOut.addEventListener("click", () => stepZoom(-1));

    const sIn = document.getElementById("manager-zoom-in");
    if (sIn) sIn.addEventListener("click", () => stepZoom(1));

    const fitBtn = document.getElementById("manager-fit-window");
    if (fitBtn) {
      fitBtn.addEventListener("click", () => {
        if (hasNativeHost()) window.chrome.webview.postMessage("appearance:fit");
      });
    }

    document.addEventListener("keydown", (e) => {
      if (!e.ctrlKey || e.altKey || e.metaKey) return;
      if (e.key === "+" || e.key === "=") { e.preventDefault(); stepZoom(1); }
      else if (e.key === "-") { e.preventDefault(); stepZoom(-1); }
      else if (e.key === "0") { e.preventDefault(); persistZoom("auto"); }
    });

    if (mediaDark?.addEventListener) {
      mediaDark.addEventListener("change", (ev) => {
        if (!hasNativeHost()) {
          state.systemTheme = ev.matches ? "dark" : "light";
          applyDom();
        }
      });
    }

    window.addEventListener("resize", () => {
      if (!hasNativeHost()) {
        computeBrowserMetrics();
        applyDom();
      }
    });

    if (hasNativeHost()) {
      window.chrome.webview.addEventListener("message", (e) => {
        if (e.data?.type === "hostAppearance") applyHostPayload(e.data);
      });
      window.chrome.webview.postMessage("appearance:get");
    } else {
      fetch(`${API}/api/settings/appearance`)
        .then((r) => (r.ok ? r.json() : null))
        .then((data) => { if (data) applyHostPayload(data); })
        .catch(() => {});
    }

    applyDom();
  }

  window.WsmAppearance = {
    getState: () => ({ ...state, effectiveTheme: effectiveTheme() }),
    setTheme: persistTheme,
    setZoom: persistZoom,
    stepZoom,
    cycleTheme,
    refresh: () => {
      if (hasNativeHost()) window.chrome.webview.postMessage("appearance:get");
      else {
        computeBrowserMetrics();
        applyDom();
      }
    },
  };

  if (document.readyState === "loading") {
    document.addEventListener("DOMContentLoaded", bindControls);
  } else {
    bindControls();
  }
})();
