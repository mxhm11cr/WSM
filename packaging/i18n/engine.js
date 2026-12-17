  const supported = new Set(LANGS.map(([code]) => code));
  // English text (spaces around it ignored) -> its translation, per language, made when first used.
  const maps = {};
  const tableOf = (loc) => {
    if (!maps[loc]) {
      const m = new Map();
      KEYS.forEach((k, i) => m.set(k.trim(), TABLES[loc][i].trim()));
      maps[loc] = m;
    }
    return maps[loc];
  };
  // Optional per-language extras (<code>.extra.json): more exact strings, and patterns for text
  // with numbers in it. A text that matches nothing whole is also tried one sentence at a time.
  const extras = {};
  const extraOf = (loc) => {
    if (!extras[loc]) {
      const x = EXTRA[loc] || { keys: [], pats: [] };
      extras[loc] = { map: new Map(x.keys.map(([k, v]) => [k.trim(), v.trim()])), pats: x.pats.map(([p, r]) => [new RegExp(p), r]) };
    }
    return extras[loc];
  };
  const lookup = (loc, body) => {
    const m = tableOf(loc), x = extraOf(loc);
    if (m.has(body)) return m.get(body);
    if (x.map.has(body)) return x.map.get(body);
    for (let i = 0; i < PATTERNS.length; i++)
      if (PATTERNS[i].test(body)) return body.replace(PATTERNS[i], DYNAMIC[loc][i]);
    for (const [re, r] of x.pats) if (re.test(body)) return body.replace(re, r);
    return null;
  };
  let locale = "en";
  const translate = (value) => {
    if (locale === "en" || !TABLES[locale]) return value;
    const leading = value.match(/^\s*/)[0];
    const body = value.trim();
    const trailing = body ? value.match(/\s*$/)[0] : "";
    if (!body) return value;
    const whole = lookup(locale, body);
    if (whole !== null) return leading + whole + trailing;
    if (EXTRA[locale]) {
      let hit = false;
      const parts = body.split(/(\n+|(?<=[.!?])[ ]+)/).map((part, i) => {
        const text = part.trim();
        const found = i % 2 || !text ? null : lookup(locale, text);
        if (found === null) return part;
        hit = true;
        return found;
      });
      if (hit) return leading + parts.join("") + trailing;
    }
    return value;
  };
  // confirm() boxes are not on the page: translate their text too.
  const nativeConfirm = window.confirm.bind(window);
  window.confirm = (message) => nativeConfirm(translate(String(message)));

  const textSource = new WeakMap();
  const textRendered = new WeakMap();
  const attrSource = new WeakMap();
  const attrRendered = new WeakMap();

  function localizeText(node) {
    if (node.nodeType !== Node.TEXT_NODE || !node.parentElement) return;
    if (node.parentElement.closest(".i18n-language, script, style")) return;   // language names stay
    const current = node.nodeValue;
    if (!textSource.has(node) || textRendered.get(node) !== current) textSource.set(node, current);
    const value = translate(textSource.get(node));
    textRendered.set(node, value);
    if (node.nodeValue !== value) node.nodeValue = value;
  }

  function localizeElement(el) {
    if (!(el instanceof Element)) return;
    for (const attr of ["title", "aria-label", "placeholder"]) {
      if (!el.hasAttribute(attr)) continue;
      const current = el.getAttribute(attr);
      let values = attrSource.get(el);
      if (!values) { values = {}; attrSource.set(el, values); }
      let rendered = attrRendered.get(el);
      if (!rendered) { rendered = {}; attrRendered.set(el, rendered); }
      if (!Object.prototype.hasOwnProperty.call(values, attr) || rendered[attr] !== current) values[attr] = current;
      const value = translate(values[attr]);
      rendered[attr] = value;
      if (value !== current) el.setAttribute(attr, value);
    }
  }

  function walk(root) {
    if (root.nodeType === Node.TEXT_NODE) { localizeText(root); return; }
    if (!(root instanceof Element)) return;
    localizeElement(root);
    const walker = document.createTreeWalker(root, NodeFilter.SHOW_TEXT);
    let node;
    while ((node = walker.nextNode())) localizeText(node);
    root.querySelectorAll("*").forEach(localizeElement);
  }

  // Every language picker lists the languages in their own names.
  function fillPickers() {
    document.querySelectorAll("select.i18n-language").forEach((select) => {
      if (select.options.length !== LANGS.length) {
        select.textContent = "";
        for (const [code, name] of LANGS) select.add(new Option(name, code));
      }
      select.value = locale;
    });
  }

  function setLocale(value) {
    locale = supported.has(value) ? value : "en";
    document.documentElement.lang = locale;
    try { localStorage.setItem("wsm.locale", locale); } catch {}
    fillPickers();
    if (document.body) walk(document.body);
  }

  // The saved choice, else Windows' display languages in order: exact (pt-BR), then by language
  // (de-AT -> de, zh-TW -> zh-CN, pt-PT -> pt-BR), else English.
  const selectLocale = () => {
    let saved = "";
    try { saved = localStorage.getItem("wsm.locale") || ""; } catch {}
    if (supported.has(saved)) return saved;
    const wanted = (navigator.languages && navigator.languages.length ? navigator.languages : [navigator.language || "en"]);
    for (const tag of wanted) {
      const exact = LANGS.find(([code]) => code.toLowerCase() === String(tag).toLowerCase());
      if (exact) return exact[0];
      const base = String(tag).toLowerCase().split("-")[0];
      const same = LANGS.find(([code]) => code.toLowerCase().split("-")[0] === base);
      if (same) return same[0];
    }
    return "en";
  };

  document.addEventListener("change", (event) => {
    if (event.target.matches?.(".i18n-language")) setLocale(event.target.value);
  });
  const observer = new MutationObserver((records) => {
    for (const record of records) {
      if (record.type === "characterData") localizeText(record.target);
      else for (const node of record.addedNodes) walk(node);
    }
  });
  observer.observe(document.documentElement, { subtree: true, childList: true, characterData: true });
  setLocale(selectLocale());
