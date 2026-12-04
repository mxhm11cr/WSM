"use strict";
// WSM's interface translations.
//
// No build step and no framework: a language is one flat JSON map in ui/locales/, and the English
// text stays in the markup and the code as both the default and the fallback. A missing key, a
// locale that has not been written yet, or a failed fetch therefore falls back to English instead
// of leaving a blank label behind.
//
//   WSM.i18n.t("settings.title", "Settings")        -> translated, else the English default
//   WSM.i18n.t("toast.uninstalled", "Uninstalled {name}.", { name: app.name })
//   <h2 data-i18n="settings.title">Settings</h2>    -> static markup, translated in place
//   <input data-i18n-placeholder="password.hidden" placeholder="Hidden">
//
// The catalog is fetched from the same static folder the UI already loads from, so there is
// nothing to serve differently or to package separately.
(function () {
  const STORAGE_KEY = "wsm.lang";
  const FALLBACK = "en";
  // Language name in its own language, so the picker is readable whatever the current one is.
  const LANGUAGES = [
    ["en", "English"],
    ["zh-CN", "简体中文"],
    ["zh-TW", "繁體中文"],
    ["ja", "日本語"],
    ["ko", "한국어"],
    ["es", "Español"],
    ["fr", "Français"],
    ["de", "Deutsch"],
    ["it", "Italiano"],
    ["pt-BR", "Português (Brasil)"],
    ["ru", "Русский"],
  ];

  const i18n = {
    lang: FALLBACK,
    languages: LANGUAGES,
    catalog: {},
    ready: Promise.resolve(),
  };

  function available(code) {
    return LANGUAGES.some(([c]) => c === code);
  }

  // "zh-Hans-CN" -> "zh-CN" -> "zh", most specific match first.
  function resolve(preferred) {
    for (const candidate of preferred) {
      if (!candidate) continue;
      if (available(candidate)) return candidate;
      const lower = String(candidate).toLowerCase();
      for (const [code] of LANGUAGES) {
        if (code.toLowerCase() === lower) return code;
      }
      const primary = lower.split("-")[0];
      const match = LANGUAGES.find(([code]) => code.toLowerCase().split("-")[0] === primary);
      if (match) return match[0];
    }
    return FALLBACK;
  }

  function detect() {
    let stored = null;
    try { stored = localStorage.getItem(STORAGE_KEY); } catch { /* private mode */ }
    if (stored && available(stored)) return stored;
    const nav = Array.isArray(navigator.languages) && navigator.languages.length
      ? navigator.languages
      : [navigator.language || FALLBACK];
    return resolve(nav);
  }

  function interpolate(text, vars) {
    if (!vars) return text;
    return text.replace(/\{(\w+)\}/g, (all, name) => (vars[name] === undefined ? all : String(vars[name])));
  }

  function t(key, fallback, vars) {
    const text = i18n.catalog[key];
    return interpolate(typeof text === "string" ? text : (fallback !== undefined ? fallback : key), vars);
  }

  // Static markup: only text the catalog actually has is replaced, so English needs no catalog.
  function apply(root) {
    const scope = root || document;
    for (const el of scope.querySelectorAll("[data-i18n]")) {
      const text = i18n.catalog[el.dataset.i18n];
      if (typeof text === "string") el.textContent = text;
    }
    // Only for sentences that must keep inline markup (<kbd>, <b>, <a>); a translation is the same
    // trusted file the rest of the page comes from, so innerHTML here adds no new origin.
    for (const el of scope.querySelectorAll("[data-i18n-html]")) {
      const html = i18n.catalog[el.dataset.i18nHtml];
      if (typeof html === "string") el.innerHTML = html;
    }
    for (const [attr, suffix] of [["title", "i18nTitle"], ["aria-label", "i18nAriaLabel"], ["placeholder", "i18nPlaceholder"]]) {
      const selector = `[data-i18n-${attr}]`;
      for (const el of scope.querySelectorAll(selector)) {
        const text = i18n.catalog[el.dataset[suffix]];
        if (typeof text === "string") el.setAttribute(attr, text);
      }
    }
    if (scope === document) document.documentElement.lang = i18n.lang;
  }

  async function load(lang) {
    if (lang === FALLBACK) return {};
    const response = await fetch(`/ui/locales/${lang}.json`, { cache: "no-cache" });
    if (!response.ok) throw new Error(`${lang}: HTTP ${response.status}`);
    return response.json();
  }

  // Switches language, re-renders the static markup and notifies listeners that draw dynamic text.
  async function setLanguage(code) {
    const lang = available(code) ? code : FALLBACK;
    let catalog = {};
    if (lang !== FALLBACK) {
      try { catalog = await load(lang); } catch { catalog = {}; }
    }
    i18n.lang = lang;
    i18n.catalog = catalog;
    try { localStorage.setItem(STORAGE_KEY, lang); } catch { /* private mode */ }
    apply(document);
    document.dispatchEvent(new CustomEvent("wsm:language", { detail: lang }));
    return lang;
  }

  i18n.t = t;
  i18n.apply = apply;
  i18n.setLanguage = setLanguage;
  i18n.detect = detect;

  const start = setLanguage(detect());
  i18n.ready = start;

  // Pages call WSM.i18n.ready before drawing text of their own; the static markup is translated
  // here as soon as the catalog is in, without waiting for anything else.
  window.WSM = window.WSM || {};
  window.WSM.i18n = i18n;
})();
