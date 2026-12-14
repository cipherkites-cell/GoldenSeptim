/* The Golden Septim: translations for the pages (0.1.43, his wish: "there will be many people who translate").
   The DLL sends the lines of the language file once the page has loaded: window.gsLang([[english, translated], ...],
   logMissing). From then on every text the page shows is translated as it appears (a MutationObserver): exact lines,
   and lines with {} holes (the pieces in the holes translated too) - the same rules as the DLL (lang.cpp) and his
   Cloud District Hold'em page. Nothing sent = English, the page as it was. With LangLogMissing=1 in GoldenSeptim.ini
   the texts the file lacks go to the DLL (console "GSLANGMISS:"), which writes them to Lang\_missing.txt. */
(function () {
  "use strict";
  var LEX = {}, LPAT = [], MEMO = {}, MEMON = 0, ON = false, LOG = false, SEEN = {};
  var SRC = new WeakMap();   // text node -> { en: its English, out: what we put there }
  var SKIP = { SCRIPT: 1, STYLE: 1, TEXTAREA: 1, INPUT: 1 };

  function splitHoles(s) {
    var parts = [""];
    for (var i = 0; i < s.length; i++) {
      if (s[i] === "{" && s[i + 1] !== "{") { var c = s.indexOf("}", i); if (c < 0) { parts[parts.length - 1] += s.slice(i); break; } parts.push(""); i = c; continue; }
      parts[parts.length - 1] += s[i];
    }
    return parts;
  }
  function lmatch(s, p) {
    var P = p.parts, last = P[P.length - 1];
    if (s.length < p.lit || s.indexOf(P[0]) !== 0 || s.length < last.length || s.slice(s.length - last.length) !== last) return null;
    var caps = [], pos = P[0].length, end = s.length - last.length;
    for (var k = 1; k + 1 < P.length; k++) {
      if (pos + 1 > end) return null;
      var at = P[k] === "" ? pos + 1 : s.indexOf(P[k], pos + 1);
      if (at < 0 || at + P[k].length > end) return null;
      caps.push(s.slice(pos, at)); pos = at + P[k].length;
    }
    if (pos + 1 > end) return null;
    caps.push(s.slice(pos, end));
    return caps;
  }
  function lfill(to, caps) {
    var next = 0;
    return to.replace(/\{(\d{0,2})\}/g, function (m, d) { var k = d ? parseInt(d, 10) - 1 : next++; return k < caps.length ? caps[k] : ""; });
  }
  // returns [text, found]
  function trIn(s, depth) {
    if (!s || depth > 3) return [s, false];
    if (Object.prototype.hasOwnProperty.call(LEX, s)) return [LEX[s], true];
    for (var i = 0; i < LPAT.length; i++) {
      var c = lmatch(s, LPAT[i]);
      if (c) return [lfill(LPAT[i].to, c.map(function (x) { return trIn(x, depth + 1)[0]; })), true];
    }
    var f = s.charAt(0);
    if (f >= "A" && f <= "Z" && depth < 3) {
      var low = f.toLowerCase() + s.slice(1), r = trIn(low, depth + 1);
      if (r[1]) return [r[0].charAt(0).toUpperCase() + r[0].slice(1), true];
    }
    return [s, false];
  }
  // a line the pages build from pieces ("Find the Septim  ·  25 gold", "E: pick it   1-3: a cup"): each piece by itself
  var SEP = /(\s+·\s+|\s{3,}|\s+\|\s+)/;
  function report(s) { if (LOG && /[A-Za-z]/.test(s) && !SEEN[s]) { SEEN[s] = 1; try { console.log("GSLANGMISS:" + s); } catch (e) { } } }
  function tr(s) {
    if (Object.prototype.hasOwnProperty.call(MEMO, s)) return MEMO[s];
    var bits = s.split(SEP), r;
    if (bits.length > 1 && !(ON && Object.prototype.hasOwnProperty.call(LEX, s))) r = [s, false];   // the pieces first (a {} hole would swallow them)
    else r = ON ? trIn(s, 0) : [s, false];
    if (!r[1]) {
      if (bits.length > 1) {
        r = [bits.map(function (x, i) {
          if (i % 2 || !/[A-Za-z]/.test(x)) return x;
          var t = ON ? trIn(x, 0) : [x, false];
          if (!t[1]) report(x);
          return t[0];
        }).join(""), true];
      } else report(s);
    }
    if (++MEMON > 8000) { MEMO = {}; MEMON = 0; }   // (lines with numbers are all different: a long visit must not grow it for ever)
    MEMO[s] = r[0];
    return r[0];
  }
  // a text: the words translated, the spaces around them kept
  function trText(v) {
    var m = /^(\s*)([\s\S]*?)(\s*)$/.exec(v);
    if (!m || !m[2] || !/[A-Za-z]/.test(m[2])) return v;
    return m[1] + tr(m[2]) + m[3];
  }
  function doNode(n) {
    if (n.nodeType === 3) {
      var p = n.parentNode;
      if (p && SKIP[p.nodeName]) return;
      var v = n.nodeValue, rec = SRC.get(n);
      if (rec && v === rec.out) v = rec.en;   // ours: translate its English again (a new language)
      var out = trText(v);
      SRC.set(n, { en: v, out: out });
      if (out !== n.nodeValue) n.nodeValue = out;
      return;
    }
    if (n.nodeType !== 1 || SKIP[n.nodeName]) return;
    ["title", "placeholder"].forEach(function (a) {
      if (!n.hasAttribute || !n.hasAttribute(a)) return;
      var key = "gsLang_" + a, v = n.getAttribute(a);
      if (n[key] && v === n[key].out) v = n[key].en;
      var out = trText(v);
      n[key] = { en: v, out: out };
      if (out !== n.getAttribute(a)) n.setAttribute(a, out);
    });
    for (var c = n.firstChild; c; c = c.nextSibling) doNode(c);
  }
  var busy = false;
  var obs = new MutationObserver(function (list) {
    if (busy || (!ON && !LOG)) return;
    busy = true;
    try {
      list.forEach(function (m) {
        if (m.type === "characterData") doNode(m.target);
        else if (m.type === "attributes") doNode(m.target);
        else m.addedNodes.forEach(function (n) { doNode(n); });
      });
      obs.takeRecords();   // (our own changes: nothing more to do)
    } finally { busy = false; }
  });
  window.gsLang = function (pairs, logMissing) {
    if (typeof pairs === "string") { try { pairs = JSON.parse(pairs); } catch (e) { pairs = []; } }
    LEX = {}; LPAT = []; MEMO = {}; MEMON = 0;
    (pairs || []).forEach(function (p) {
      if (!p || p.length < 2 || !p[1] || p[0] === p[1]) return;
      var parts = splitHoles(p[0]);
      if (parts.length === 1) { LEX[p[0]] = p[1]; return; }
      if (!/[A-Za-z]/.test(parts.join(""))) return;
      LPAT.push({ parts: parts, to: p[1], lit: parts.join("").length });
    });
    LPAT.sort(function (a, b) { return b.lit - a.lit; });
    ON = !!(pairs && pairs.length);
    LOG = !!logMissing;
    obs.disconnect();
    if (!ON && !LOG) return;
    if (document.body) { busy = true; try { doNode(document.body); } finally { busy = false; } }
    obs.observe(document.documentElement, { childList: true, subtree: true, characterData: true, attributes: true, attributeFilter: ["title", "placeholder"] });
  };
  window.gsTr = function (s) { return ON ? tr(String(s)) : s; };   // (for a page's own script, if it needs one)
})();
