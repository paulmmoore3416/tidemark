// Tidemark companion: the same code runs served by the desktop (any browser)
// and bundled inside the Android app. It talks to the desktop's companion API,
// caches what it last saw so it opens instantly and works offline, and queues
// changes made offline until the desktop is reachable again.
(function () {
  "use strict";

  const $ = (s) => document.querySelector(s);
  const native = window.TidemarkNative || null;
  const store = {
    get: (k, d) => { try { const v = localStorage.getItem("tm." + k); return v === null ? d : JSON.parse(v); } catch (e) { return d; } },
    set: (k, v) => localStorage.setItem("tm." + k, JSON.stringify(v)),
  };

  // ---- connection
  function servedByDesktop() { return !native && /^https?:$/.test(location.protocol) && location.port !== ""; }
  function base() { return servedByDesktop() ? location.origin : store.get("base", ""); }
  function token() { return store.get("token", ""); }

  (function readHashToken() {
    const m = location.hash.match(/t=([^&]+)/);
    if (m) { store.set("token", decodeURIComponent(m[1])); history.replaceState(null, "", location.pathname); }
  })();

  let online = false;
  function setConn(state, text) {
    online = state === "ok";
    const el = $("#conn");
    el.className = "conn " + state;
    el.textContent = text;
  }

  async function api(path, body) {
    const opts = { headers: { Authorization: "Bearer " + token() } };
    if (body !== undefined) { opts.method = "POST"; opts.body = JSON.stringify(body); opts.headers["Content-Type"] = "application/json"; }
    const ctrl = new AbortController();
    const timer = setTimeout(() => ctrl.abort(), 8000);
    opts.signal = ctrl.signal;
    try {
      const r = await fetch(base() + path, opts);
      clearTimeout(timer);
      if (r.status === 401) { setConn("off", "Token rejected — pair again"); throw new Error("unauthorized"); }
      const data = await r.json();
      if (!r.ok) throw new Error(data.error || r.statusText);
      setConn("ok", "Linked to " + (store.get("name", "") || "desktop"));
      if (body === undefined) store.set("cache:" + path, data);
      return data;
    } catch (e) {
      clearTimeout(timer);
      if (e.message !== "unauthorized") setConn("off", "Offline — showing saved data");
      throw e;
    }
  }

  // Reads fall back to the cache; writes fall back to the outbox.
  async function read(path) {
    try { return await api(path); } catch (e) { return store.get("cache:" + path, null); }
  }
  async function write(path, body, label) {
    try { const r = await api(path, body); return r; }
    catch (e) {
      if (e.message === "unauthorized") throw e;
      const box = store.get("outbox", []);
      box.push({ path, body, label, at: Date.now() });
      store.set("outbox", box);
      toast("Saved offline — will sync: " + (label || ""));
      return null;
    }
  }
  async function flush() {
    const box = store.get("outbox", []);
    if (!box.length) return;
    const left = [];
    for (const item of box) {
      try { await api(item.path, item.body); } catch (e) { left.push(item); }
    }
    store.set("outbox", left);
    if (box.length !== left.length) toast("Synced " + (box.length - left.length) + " offline change(s)");
  }

  // ---- helpers
  const esc = (s) => String(s == null ? "" : s).replace(/[&<>"']/g, (c) => ({ "&": "&amp;", "<": "&lt;", ">": "&gt;", '"': "&quot;", "'": "&#39;" }[c]));
  const time = (iso) => (iso ? String(iso).substring(11, 16) : "");
  const moodFace = (n) => ["", "😞", "😕", "😐", "🙂", "😄"][n || 0] || "";
  const fmtDay = (iso) => new Date(String(iso).substring(0, 10) + "T12:00:00").toLocaleDateString(undefined, { weekday: "long", day: "numeric", month: "long" });
  function toast(t) { const el = $("#toast"); el.textContent = t; el.classList.add("show"); clearTimeout(toast.h); toast.h = setTimeout(() => el.classList.remove("show"), 2800); }
  function md(text) {
    // A small, safe Markdown subset: escape first, then add formatting.
    return esc(text)
      .replace(/^### (.*)$/gm, "<h3>$1</h3>").replace(/^## (.*)$/gm, "<h2>$1</h2>").replace(/^# (.*)$/gm, "<h1>$1</h1>")
      .replace(/\*\*(.+?)\*\*/g, "<b>$1</b>").replace(/\*(.+?)\*/g, "<i>$1</i>")
      .replace(/^&gt; (.*)$/gm, "<blockquote class='muted'>$1</blockquote>")
      .replace(/^- \[ \] (.*)$/gm, "☐ $1").replace(/^- \[x\] (.*)$/gim, "☑ $1").replace(/^- (.*)$/gm, "• $1")
      .replace(/\n\n/g, "</p><p>").replace(/\n/g, "<br>");
  }

  // ---- views
  let current = "today";
  function show(v) {
    current = v;
    document.querySelectorAll("main .view").forEach((s) => s.classList.add("hidden"));
    $("#v-" + v).classList.remove("hidden");
    document.querySelectorAll("#tabs button").forEach((b) => b.classList.toggle("on", b.dataset.v === v));
    render[v] && render[v]();
    window.scrollTo(0, 0);
  }

  function timelineRows(d) {
    const items = [];
    (d.events || []).forEach((e) => items.push({ start: e.start_at, end: e.end_at, title: e.title, sub: e.location || "", allDay: e.all_day == 1, plan: false }));
    (d.planned || []).forEach((p) => items.push({ start: p.start, end: p.end, title: p.title, sub: "Planned focus block", plan: true }));
    items.sort((a, b) => (a.allDay !== b.allDay ? (a.allDay ? -1 : 1) : a.start < b.start ? -1 : 1));
    return items.map((i) => `<div class="row"><span class="t">${i.allDay ? "all day" : time(i.start)}</span><span class="bar ${i.plan ? "plan" : ""}"></span>
      <div class="main"><div>${esc(i.title)}</div><div class="muted small">${i.allDay ? "" : time(i.start) + "–" + time(i.end)} ${esc(i.sub)}</div></div></div>`).join("");
  }
  function taskRows(list) {
    return list.map((t) => `<div class="row" data-task="${esc(t.id)}"><span class="check ${t.status === "done" ? "done" : ""}">${t.status === "done" ? "✓" : ""}</span>
      <div class="main"><div>${"!".repeat(t.priority || 0)} ${esc(t.title)}</div><div class="muted small">${t.due ? (t.overdue ? "⚠ " : "📅 ") + esc(String(t.due).replace("T", " ").substring(0, 16)) : ""} ${t.duration_min ? "~" + t.duration_min + "m" : ""} ${t.project ? "+" + esc(t.project) : ""}</div></div></div>`).join("");
  }
  function bindTasks(root) {
    root.querySelectorAll("[data-task]").forEach((row) => row.addEventListener("click", async () => {
      row.querySelector(".check").classList.toggle("done");
      await write("/api/task/toggle", { id: row.dataset.task }, "task");
      refresh();
    }));
  }

  const render = {
    async today() {
      const d = await read("/api/today");
      const el = $("#v-today");
      if (!d) { el.innerHTML = `<p class="muted">Nothing saved yet. Connect once to your computer.</p>`; return; }
      el.innerHTML = `
        <h1>${new Date().toLocaleDateString(undefined, { weekday: "long", day: "numeric", month: "long" })}</h1>
        <div class="grid2"><div class="card"><h2 style="margin-top:0">Streak</h2><div class="stat">${d.streak || 0}</div></div>
        <div class="card"><h2 style="margin-top:0">Open tasks</h2><div class="stat">${d.open_tasks || 0}</div></div></div>
        <h2>Today's flow</h2><div class="card">${timelineRows(d) || '<span class="muted">Nothing scheduled.</span>'}</div>
        ${(d.tasks || []).length ? `<h2>Due</h2><div class="card" id="todayTasks">${taskRows(d.tasks)}</div>` : ""}
        <h2>Prompt of the day</h2><div class="card"><div class="prompt">${esc(d.prompt)}</div><button id="writePrompt" style="margin-top:10px">Write about this</button></div>
        ${(d.habits || []).length ? `<h2>Habits</h2><div class="card">${d.habits.map((h) => `<div class="row" data-habit="${esc(h.id)}"><span class="check ${h.done_today ? "done" : ""}">${h.done_today ? "✓" : ""}</span><div class="main">${esc(h.name)}<div class="muted small">streak ${h.streak}</div></div></div>`).join("")}</div>` : ""}
        ${(d.on_this_day || []).length ? `<h2>On this day</h2><div class="card">${d.on_this_day.map((e) => `<div class="row" data-entry="${esc(e.id)}"><div class="main"><div>${esc(e.title)}</div><div class="muted small">${e.years_ago} year(s) ago</div></div></div>`).join("")}</div>` : ""}`;
      const tt = $("#todayTasks"); if (tt) bindTasks(tt);
      $("#writePrompt").onclick = () => editEntry(null, { title: d.prompt, body: "> " + d.prompt + "\n\n" });
      el.querySelectorAll("[data-habit]").forEach((r) => r.addEventListener("click", async () => { r.querySelector(".check").classList.toggle("done"); await write("/api/habit/toggle", { id: r.dataset.habit }, "habit"); }));
      el.querySelectorAll("[data-entry]").forEach((r) => r.addEventListener("click", () => openEntry(r.dataset.entry)));
    },
    async journal() {
      const el = $("#v-journal");
      el.innerHTML = `<div style="display:flex;gap:8px;margin:8px 0"><input id="jq" placeholder="Search" value="${esc(render.q || "")}"><button id="jnew" class="primary">New</button></div><div id="jlist" class="card"><span class="muted">Loading…</span></div>`;
      $("#jnew").onclick = () => editEntry(null, {});
      $("#jq").onchange = (e) => { render.q = e.target.value; render.journal(); };
      const list = (await read("/api/entries?limit=100" + (render.q ? "&q=" + encodeURIComponent(render.q) : ""))) || [];
      $("#jlist").innerHTML = list.length ? list.map((e) => `<div class="row" data-entry="${esc(e.id)}"><div class="main"><div>${e.favorite ? "★ " : ""}${e.locked ? "🔒 " : ""}${e.sealed ? "⏳ " : ""}${esc(e.title)} ${moodFace(e.mood)}</div>
        <div class="muted small">${esc(String(e.created).substring(0, 10))} · ${esc(e.excerpt)}</div></div></div>`).join("") : `<span class="muted">No entries.</span>`;
      el.querySelectorAll("[data-entry]").forEach((r) => r.addEventListener("click", () => openEntry(r.dataset.entry)));
    },
    async agenda() {
      const el = $("#v-agenda");
      el.innerHTML = `<p class="muted">Loading…</p>`;
      let html = "";
      for (let i = 0; i < 7; i++) {
        const d = new Date(); d.setDate(d.getDate() + i);
        const iso = d.toISOString().substring(0, 10);
        const local = new Date(d.getTime() - d.getTimezoneOffset() * 60000).toISOString().substring(0, 10);
        const a = await read("/api/agenda?date=" + (local || iso));
        if (!a) continue;
        const rows = timelineRows(a) + taskRows(a.tasks || []);
        html += `<h2>${fmtDay(a.date)}</h2><div class="card">${rows || '<span class="muted">Free</span>'}</div>`;
      }
      el.innerHTML = html || `<p class="muted">Connect to load your agenda.</p>`;
      bindTasks(el);
    },
    async tasks() {
      const el = $("#v-tasks");
      const f = render.tf || "open";
      el.innerHTML = `<div style="display:flex;gap:6px;overflow-x:auto;margin:8px 0">${["today", "upcoming", "someday", "open", "done"].map((k) => `<button data-f="${k}" class="${k === f ? "primary" : ""}">${k}</button>`).join("")}</div><div class="card" id="tlist"></div>`;
      el.querySelectorAll("[data-f]").forEach((b) => (b.onclick = () => { render.tf = b.dataset.f; render.tasks(); }));
      const list = (await read("/api/tasks?filter=" + f)) || [];
      $("#tlist").innerHTML = taskRows(list) || `<span class="muted">Nothing here.</span>`;
      bindTasks(el);
    },
    async habits() {
      const el = $("#v-habits");
      const list = (await read("/api/habits")) || [];
      el.innerHTML = `<h1>Habits</h1>` + (list.length ? list.map((h) => `<div class="card"><div style="display:flex;justify-content:space-between"><b>${esc(h.name)}</b><span class="muted small">${h.this_week}/${h.target} · streak ${h.streak}</span></div>
        <div class="week" style="margin-top:10px">${h.week.map((w) => `<span data-h="${esc(h.id)}" data-d="${w.date}" class="${w.done ? "on" : ""}">${new Date(w.date + "T12:00").toLocaleDateString(undefined, { weekday: "narrow" })}</span>`).join("")}</div></div>`).join("") : `<p class="muted">Add habits on the desktop.</p>`);
      el.querySelectorAll("[data-h]").forEach((s) => s.addEventListener("click", async () => { s.classList.toggle("on"); await write("/api/habit/toggle", { id: s.dataset.h, day: s.dataset.d }, "habit"); }));
    },
    async settings() {
      const el = $("#v-settings");
      const box = store.get("outbox", []);
      el.innerHTML = `<h1>More</h1>
        <div class="card"><b>Connection</b><p class="muted small">${esc(base() || "not linked")}<br>${esc(store.get("name", ""))}</p>
        <p class="small">${box.length ? `<span class="pending">${box.length} change(s) waiting to sync</span>` : "Everything synced."}</p>
        ${servedByDesktop() ? "" : '<button id="unpair">Unlink</button>'}</div>
        <div class="card"><b>Weekly digest</b><p id="digest" class="muted small">Loading…</p></div>
        <div class="card"><b>Quick add syntax</b><p class="muted small">tomorrow 3pm · for 45m · every weekday · by friday · #tag · +project · !high · ~30m · ^deep · @place · remind 15m · task: · note:</p></div>
        <p class="muted small">Tidemark companion · data stays between your devices.</p>`;
      const u = $("#unpair"); if (u) u.onclick = () => { store.set("base", ""); store.set("token", ""); boot(); };
      const d = await read("/api/digest");
      $("#digest").textContent = d ? d.text : "Unavailable offline.";
    },
  };

  async function openEntry(id) {
    const e = await read("/api/entry?id=" + encodeURIComponent(id));
    if (!e) return toast("Not available offline");
    const el = $("#v-entry");
    document.querySelectorAll("main .view").forEach((s) => s.classList.add("hidden"));
    el.classList.remove("hidden");
    el.innerHTML = `<button id="back" class="ghost">‹ Back</button><h1>${esc(e.title)}</h1>
      <p class="muted small">${esc(String(e.created).replace("T", " ").substring(0, 16))} ${moodFace(e.mood)} ${(e.tags || []).map((t) => `<span class="chip">#${esc(t)}</span>`).join("")}</p>
      ${e.sealed ? `<div class="card">⏳ Sealed until ${esc(String(e.capsule_until).substring(0, 10))}</div>` : e.locked ? `<div class="card">🔒 Encrypted. Unlock the vault on your computer to read it here.</div>` : `<div class="card md"><p>${md(e.body)}</p></div><button id="edit">Edit</button>`}`;
    $("#back").onclick = () => show("journal");
    const ed = $("#edit"); if (ed) ed.onclick = () => editEntry(e.id, e);
  }

  function editEntry(id, e) {
    const el = $("#v-entry");
    document.querySelectorAll("main .view").forEach((s) => s.classList.add("hidden"));
    el.classList.remove("hidden");
    let mood = e.mood || 0;
    el.innerHTML = `<button id="back" class="ghost">‹ Cancel</button>
      <input id="et" placeholder="Title" value="${esc(e.title || "")}" style="font-size:20px;margin:8px 0">
      <div class="moods">${[1, 2, 3, 4, 5].map((n) => `<button data-m="${n}" class="${n === mood ? "on" : ""}">${moodFace(n)}</button>`).join("")}</div>
      <textarea id="eb" placeholder="Write freely…">${esc(e.body || "")}</textarea>
      <input id="etags" placeholder="tags, comma separated" value="${esc((e.tags || []).join(", "))}" style="margin:8px 0">
      <button id="esave" class="primary" style="width:100%">Save</button>`;
    el.querySelectorAll("[data-m]").forEach((b) => (b.onclick = () => { mood = +b.dataset.m; el.querySelectorAll("[data-m]").forEach((x) => x.classList.toggle("on", +x.dataset.m === mood)); }));
    $("#back").onclick = () => show(id ? "journal" : current);
    $("#esave").onclick = async () => {
      const body = { title: $("#et").value, body: $("#eb").value, tags: $("#etags").value, mood };
      if (id) body.id = id;
      await write("/api/entry", body, "journal entry");
      toast("Saved");
      show("journal");
    };
    $("#eb").focus();
  }

  // ---- quick add
  $("#quick").addEventListener("submit", async (ev) => {
    ev.preventDefault();
    const text = $("#quickText").value.trim();
    if (!text) return;
    $("#quickText").value = "";
    const r = await write("/api/quick", { text }, text);
    if (r) toast(r.summary || "Added");
    refresh();
  });

  // ---- pairing
  function parsePairing(input, tokenInput) {
    const s = input.trim();
    if (s.startsWith("tidemark://")) {
      const q = new URLSearchParams(s.split("?")[1] || "");
      return { base: q.get("u"), token: q.get("t"), name: q.get("n") || "" };
    }
    const m = s.match(/^(https?:\/\/[^/#]+)(?:\/?#t=(.+))?/);
    if (m) return { base: m[1], token: m[2] ? decodeURIComponent(m[2]) : tokenInput.trim(), name: "" };
    if (/^[\w.-]+(:\d+)?$/.test(s)) return { base: "http://" + (s.includes(":") ? s : s + ":47390"), token: tokenInput.trim(), name: "" };
    return null;
  }
  async function pair(p) {
    store.set("base", p.base); store.set("token", p.token);
    try {
      const info = await api("/api/ping");
      store.set("name", p.name || info.name);
      toast("Linked to " + (p.name || info.name));
      boot();
    } catch (e) { $("#pairErr").textContent = "Couldn't reach " + p.base + ". Is the server on and the phone on the same network or tailnet?"; }
  }
  window.tidemarkPair = (u, t, n) => pair({ base: u, token: t, name: n || "" });
  window.tidemarkQuickText = (text) => { $("#quickText").value = text; $("#quickText").focus(); };
  $("#pairBtn").onclick = () => { const p = parsePairing($("#pairUrl").value, $("#pairToken").value); p ? pair(p) : ($("#pairErr").textContent = "That isn't a pairing link or address."); };
  if (native && native.scanQr) { $("#scanBtn").classList.remove("hidden"); $("#scanBtn").onclick = () => native.scanQr(); }

  // ---- reminders on Android
  async function scheduleNative() {
    if (!native || !native.scheduleReminders) return;
    const list = await read("/api/upcoming?hours=72");
    if (list) native.scheduleReminders(JSON.stringify(list));
  }

  async function refresh() { await flush(); render[current] && render[current](); scheduleNative(); }

  function boot() {
    const linked = base() && token();
    $("#pair").classList.toggle("hidden", !!linked);
    $("#app").classList.toggle("hidden", !linked);
    $("#tabs").classList.toggle("hidden", !linked);
    if (!linked) { setConn("off", "Not linked"); return; }
    setConn("off", "Connecting…");
    show(current);
    refresh();
  }

  document.querySelectorAll("#tabs button").forEach((b) => (b.onclick = () => show(b.dataset.v)));
  $("#syncBtn").onclick = () => refresh();
  window.addEventListener("online", refresh);
  document.addEventListener("visibilitychange", () => { if (!document.hidden) refresh(); });
  setInterval(() => { if (!document.hidden) flush(); }, 30000);
  boot();
})();
