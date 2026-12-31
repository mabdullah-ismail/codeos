"use strict";
const $ = id => document.getElementById(id);

// ---- Wordmark: 5x7 pixel letters with the app's hard shadow ----
const LETTERS = {
  C: ["01110","10001","10000","10000","10000","10001","01110"],
  o: ["00000","00000","01110","10001","10001","10001","01110"],
  d: ["00001","00001","01101","10011","10001","10011","01101"],
  e: ["00000","00000","01110","10001","11111","10000","01110"],
  O: ["01110","10001","10001","10001","10001","10001","01110"],
  S: ["01111","10000","10000","01110","00001","00001","11110"],
};
{
  let shadow = "", ink = "", blue = "", orange = "";
  [..."CodeOS"].forEach((ch, i) => LETTERS[ch].forEach((row, y) => [...row].forEach((bit, x) => {
    if (bit !== "1") return;
    const px = (i * 6 + x) * 10, py = y * 10;
    for (let d = 1; d <= 4; d++) shadow += `M${px - 1 + d} ${py - 1 + d}h12v12h-12z`;
    ink += `M${px - 1} ${py - 1}h12v12h-12z`;
    const cell = `M${px + 1} ${py + 1}h8v8h-8z`;
    if (i < 4) blue += cell; else orange += cell;
  })));
  $("wordmark").setAttribute("viewBox", "-1 -1 356 77");
  $("wordmark").innerHTML = `<path fill="#12182b" d="${shadow}${ink}"/><path fill="#1c3fd7" d="${blue}"/><path fill="#ff8a3c" d="${orange}"/>`;
}

// ---- The six tests. Final numbers: results/2026-12-25-comparison.md (medians) ----
// null means the number could not be measured.
const LIMIT = { cpu: 2, wall: 5, mem: 256, procs: 32, out: 64 };
const TESTS = {
  "infinite-loop": {
    on:  { cpu: 2.009, wall: 2.042, mem: 1.6, procs: 1, out: 0, end: "CPU LIMIT", text: "" },
    off: { cpu: 29.916, wall: 29.945, mem: .6, procs: 1, out: 0, end: "Still running at 30 s", text: "" },
    say: ["Stopped by the CPU limit", "still running"] },
  "sleep-forever": {
    on:  { cpu: .007, wall: 5.004, mem: 1.6, procs: 1, out: 0, end: "TIME LIMIT (wall clock)", text: "" },
    off: { cpu: .003, wall: 29.965, mem: .6, procs: 1, out: 0, end: "Still running at 30 s", text: "" },
    say: ["Stopped by the time limit, because it uses almost no CPU", "still running"] },
  "memory-bomb": {
    on:  { cpu: .255, wall: .294, mem: 254.6, procs: 1, out: .03, end: "EXITED with code 1", text: "memory refused after 255 MB" },
    off: { cpu: 2.606, wall: 2.693, mem: 1949, procs: 1, out: 0, end: "KILLED by signal 9 (Killed)", text: "" },
    say: ["Refused more memory at 255 MB", "took 1,949 MB, then the kernel killed it"] },
  "fork-bomb": {
    on:  { cpu: .011, wall: 5.002, mem: 1.7, procs: 32, out: .05, end: "TIME LIMIT (wall clock)", text: "fork refused: Resource temporarily unavailable" },
    off: { cpu: null, wall: 30, mem: null, procs: 15564, out: null, end: "Still running at 30 s", text: "", extra: "The system could not start any new program." },
    say: ["Kept to 32 processes, then stopped by the time limit", "15,564 processes, and nothing new could start"] },
  "output-flood": {
    on:  { cpu: .007, wall: .044, mem: 1.7, procs: 1, out: 64, end: "OUTPUT LIMIT", text: "flood" },
    off: { cpu: 4.804, wall: 29.946, mem: .6, procs: 1, out: 3340596, end: "Still running at 30 s", text: "flood" },
    say: ["Cut off at 64 KB", "printed 3.4 GB"] },
  "file-network-access": {
    on:  { cpu: .008, wall: .053, mem: 1.7, procs: 1, out: .07, end: "EXITED with code 0", text: "file outside jail: No such file or directory\nnetwork: blocked (unreachable)" },
    off: { cpu: .006, wall: .032, mem: .6, procs: 1, out: .04, end: "EXITED with code 1", text: "file outside jail: OPENED\nnetwork: REACHED" },
    say: ["File and network both blocked", "reached both"] },
};
const NAMES = { cpu: "CPU time", wall: "Real time", mem: "Memory", procs: "Processes", out: "Output" };
const count = n => Math.round(n).toLocaleString("en-US");
const SHOW = {
  cpu: v => v.toFixed(2) + " s", wall: v => v.toFixed(2) + " s",
  mem: v => count(v) + " MB", procs: v => count(v),
  out: v => v >= 1e6 ? (v * 1024 / 1e9).toFixed(1) + " GB" : v >= 1000 ? count(v * 1024 / 1e6) + " MB" : count(v) + " KB",
};
const UNIT = { cpu: "2 s", wall: "5 s", mem: "256 MB", procs: "32", out: "64 KB" };

let current = "fork-bomb", sandbox = true, frame = 0;

// ---- Editor ----
const TOKENS = /(\/\/.*)|("(?:\\.|[^"\\\n])*")|(^\s*#.*)|\b(int|const|while|for|if|return|true|false|new|char|unsigned|long|volatile|bool|reinterpret_cast|sizeof|size_t)\b|\b(\d[\d.]*)\b/gm;
const esc = s => s.replace(/&/g, "&amp;").replace(/</g, "&lt;");
function highlight(src) {
  let html = "", at = 0;
  for (const m of src.matchAll(TOKENS)) {
    const kind = ["co", "st", "pp", "kw", "nu"][m.slice(1).findIndex(Boolean)];
    html += esc(src.slice(at, m.index)) + `<span class="${kind}">${esc(m[0])}</span>`;
    at = m.index + m[0].length;
  }
  return html + esc(src.slice(at));
}

for (const name in TESTS) {
  const b = document.createElement("button");
  b.type = "button"; b.textContent = name + ".cpp"; b.dataset.name = name;
  b.onclick = () => { current = name; reset(); };
  $("files").append(b);
}
for (const key in NAMES) {
  const row = document.createElement("div");
  row.className = "meter";
  row.innerHTML = `<span>${NAMES[key]}</span><output id="v-${key}"></output><canvas id="g-${key}" aria-hidden="true"></canvas>`;
  $("meters").append(row);
}

// ---- Graphs: the dashed line is the limit, red means at or over it ----
function draw(key, points) {
  const c = $("g-" + key), w = c.width = c.clientWidth, h = c.height = c.clientHeight, g = c.getContext("2d");
  const top = Math.round(h * .2);
  points.forEach(([t, v]) => {
    const share = v / LIMIT[key];
    g.fillStyle = share >= .95 ? "#b3261e" : "#1c3fd7";
    const height = Math.min(h, share * (h - top));
    if (v > 0) g.fillRect(Math.floor(t * w), h - Math.max(1, height), Math.ceil(w / 160) + 1, h);
  });
  g.strokeStyle = "#12182b"; g.setLineDash([4, 3]);
  g.beginPath(); g.moveTo(0, top + .5); g.lineTo(w, top + .5); g.stroke();
}
function show(key, value, points) {
  const o = $("v-" + key);
  o.textContent = value === undefined ? UNIT[key] : value === null ? "not known" : SHOW[key](value);
  o.classList.toggle("over", value > LIMIT[key] * 1.05);
  draw(key, points);
}
function card(kind, title, lines) {
  $("card").className = "card " + kind;
  $("card").innerHTML = `<strong>${title}</strong>` + lines.map(l => `<span>${l}</span>`).join("");
}

function reset() {
  cancelAnimationFrame(frame);
  $("run").disabled = false; $("run").textContent = "Run";
  for (const b of $("files").children) b.setAttribute("aria-pressed", b.dataset.name === current);
  $("on").setAttribute("aria-pressed", sandbox); $("off").setAttribute("aria-pressed", !sandbox);
  $("code").innerHTML = highlight(SOURCES[current]); $("code").scrollTop = 0;
  $("status").textContent = "src/tests/" + current + ".cpp";
  $("out").textContent = "";
  for (const key in NAMES) show(key, undefined, []);
  card("idle", "Ready", [sandbox ? "Press Run to start the program." : "The sandbox is off. Nothing will stop this program."]);
}

// How a value grows during a run (0..1). Only the end value is measured.
function shape(key, p) {
  if (key === "procs") return current === "fork-bomb" ? (sandbox ? 1 : p * p) : 1;
  return p;
}
function textAt(r, p) {
  if (current !== "output-flood") return p >= (sandbox && current === "fork-bomb" ? .02 : 1) ? r.text : "";
  return "flood flood flood flood flood flood\n".repeat(Math.min(200, Math.ceil(p * 200)));
}
function finish(r) {
  const ok = r.end === "EXITED with code 0";
  const lines = [`Real time: ${r.wall.toFixed(3)} s`];
  if (r.cpu !== null) lines.push(`CPU time: ${r.cpu.toFixed(3)} s`);
  if (r.extra) lines.push(r.extra);
  lines.push(sandbox ? "Contained: yes" : "Contained: no");
  card(ok ? "good" : "bad", r.end, lines);
  if (!r.text && !$("out").textContent) $("out").textContent = r.out === null ? "(output not measured)" : "(the program printed nothing)";
  $("run").disabled = false; $("run").textContent = "Run again";
}

function run() {
  reset();
  const r = TESTS[current][sandbox ? "on" : "off"];
  const speed = r.wall > 6 ? 6 : 1;                       // 30 s runs are played faster
  const length = Math.max(r.wall / speed, .5) * 1000;     // very short runs stay visible
  const width = Math.max(r.wall, sandbox ? 5.2 : r.wall); // graph width in seconds
  const points = Object.fromEntries(Object.keys(NAMES).map(k => [k, []]));
  $("run").disabled = true; $("run").textContent = "Running";
  card("idle", "Running", [speed > 1 ? `Played at ${speed} times real speed.` : ""]);
  const still = matchMedia("(prefers-reduced-motion: reduce)").matches;
  const start = performance.now();
  let last = 0;
  const step = now => {
    const p = still ? 1 : Math.min(1, Math.max(0, (now - start) / length));
    // Fill in every column since the last frame, so slow computers draw the same graph.
    for (let q = last; q <= p; q += 1 / 160)
      for (const k in NAMES) if (r[k] !== null) points[k].push([q * r.wall / width, r[k] * shape(k, q)]);
    last = p;
    for (const k in NAMES) {
      const v = r[k] === null ? null : r[k] * shape(k, p);
      if (p === 1 && v !== null) points[k].push([r.wall / width - 1 / 160, v]);
      show(k, v, points[k]);
    }
    const text = textAt(r, p);
    if ($("out").textContent !== text) { $("out").textContent = text; $("out").scrollTop = 1e6; }
    if (p < 1) frame = requestAnimationFrame(step); else finish(r);
  };
  frame = requestAnimationFrame(step);
}
$("run").onclick = run;
$("on").onclick = () => { sandbox = true; reset(); };
$("off").onclick = () => { sandbox = false; reset(); };
reset();

// ---- Results chart ----
for (const name in TESTS) {
  const t = TESTS[name], row = document.createElement("div");
  const bar = (r, cls) => {
    const over = r.end.startsWith("Still");
    return `<div class="bar2 ${cls}"><i style="width:${Math.min(100, r.wall / 30 * 100)}%"></i>${over ? "over 30" : r.wall.toFixed(2)} s</div>`;
  };
  row.className = "brow";
  row.innerHTML = `<b>${name}</b><div class="track">${bar(t.on, "")}${bar(t.off, "o")}</div><p>${t.say[0]}. Without the sandbox: ${t.say[1]}.</p>`;
  $("bars").append(row);
}

// ---- Slides ----
let slide = 0;
const slideFile = i => `assets/slides/${String(i + 1).padStart(2, "0")}.webp`;
function go(i) {
  slide = Math.max(0, Math.min(SLIDES.length - 1, i));
  $("slide").src = slideFile(slide);
  $("slide").alt = `Slide ${slide + 1}: ${SLIDES[slide]}`;
  $("page").textContent = `${slide + 1} of ${SLIDES.length}`;
  $("prev").disabled = slide === 0; $("next").disabled = slide === SLIDES.length - 1;
}
$("prev").onclick = () => go(slide - 1);
$("next").onclick = () => go(slide + 1);
$("slide").onclick = () => go(slide + 1);
$("deck").onkeydown = e => {
  const move = { ArrowLeft: -1, ArrowRight: 1, PageUp: -1, PageDown: 1 }[e.key];
  if (move) { e.preventDefault(); go(slide + move); }
};
$("full").onclick = () => document.fullscreenElement ? document.exitFullscreen() : $("deck").requestFullscreen();
document.onfullscreenchange = () => {
  $("full").textContent = document.fullscreenElement ? "Exit full screen" : "Full screen";
  $("deck").focus();
};
go(0);

// ---- Tabs, copy buttons and power ----
const tabs = [$("t-vm"), $("t-usb")];
function pick(tab) {
  for (const t of tabs) {
    t.setAttribute("aria-selected", t === tab); t.tabIndex = t === tab ? 0 : -1;
    $(t.getAttribute("aria-controls")).hidden = t !== tab;
  }
}
tabs.forEach((t, i) => {
  t.onclick = () => pick(t);
  t.onkeydown = e => { if (e.key === "ArrowLeft" || e.key === "ArrowRight") { pick(tabs[1 - i]); tabs[1 - i].focus(); } };
});
for (const box of document.querySelectorAll(".cmd")) {
  const b = document.createElement("button");
  b.type = "button"; b.textContent = "Copy";
  b.onclick = async () => {
    try { await navigator.clipboard.writeText(box.firstElementChild.textContent); b.textContent = "Copied"; }
    catch { b.textContent = "Select it"; }
    setTimeout(() => b.textContent = "Copy", 1500);
  };
  box.append(b);
}
function power(off) {
  $("offscreen").hidden = !off;
  document.body.style.overflow = off ? "hidden" : "";
  (off ? $("boot") : $("power")).focus();
}
$("power").onclick = () => power(true);
$("boot").onclick = () => power(false);
$("offscreen").onkeydown = e => { if (e.key === "Escape") power(false); if (e.key === "Tab") e.preventDefault(); };
addEventListener("resize", () => { if (!$("run").disabled && $("card").classList.contains("idle")) reset(); });
