// ══════════════════════════════════════════════════
//  app.js — talks to the C++ backend over HTTP, and
//  renders a small force-directed graph in plain SVG
//  (no external libraries needed).
// ══════════════════════════════════════════════════
const API = ""; // same origin

// weight presets used by the tie-strength buttons (matches strengthClass thresholds)
const WEIGHTS = { weak: 1, medium: 5, strong: 9 };

let state = {
  users: [],
  nodes: [],        // {name, x, y, vx, vy}
  edges: [],        // {a, b, weight}
  selected: null,
  linkingFrom: null, // when set, next node click connects to this one
  filter: "",
  mouse: null,       // cursor pos inside svg (for the pending connect line)
};

const svg = document.getElementById("graphSvg");
const userListEl = document.getElementById("userList");
const inspector = document.getElementById("inspector");

// ── Small helpers ──
// escape user-provided text before putting it in innerHTML / attributes
const esc = (s) => String(s).replace(/[&<>"']/g, c =>
  ({ "&": "&amp;", "<": "&lt;", ">": "&gt;", '"': "&quot;", "'": "&#39;" }[c]));

// stable per-person avatar colour
const AVATAR_COLORS = ["#A78BFA", "#F472B6", "#818CF8", "#E879F9", "#C084FC", "#F9A8D4", "#7DD3FC"];
function avatarColor(name) {
  let h = 0;
  for (let i = 0; i < name.length; i++) h = (h * 31 + name.charCodeAt(i)) >>> 0;
  return AVATAR_COLORS[h % AVATAR_COLORS.length];
}
const initial = (name) => (name || "?").trim().charAt(0).toUpperCase() || "?";

// ── API helpers ──
async function api(path, opts) {
  const res = await fetch(API + path, opts);
  if (!res.ok) throw new Error((await res.json().catch(() => ({}))).error || res.statusText);
  return res.json();
}
const getJSON = (path) => api(path);
const postJSON = (path, body) => api(path, { method: "POST", headers: { "Content-Type": "application/json" }, body: JSON.stringify(body) });
const deleteJSON = (path, body) => api(path, { method: "DELETE", headers: { "Content-Type": "application/json" }, body: JSON.stringify(body) });

function toast(msg, type = "") {
  const t = document.getElementById("toast");
  t.textContent = msg;
  t.className = "toast show" + (type ? " " + type : "");
  clearTimeout(t._timer);
  t._timer = setTimeout(() => t.classList.remove("show"), 2400);
}

// ══════════════════════════════════════════════════
//  Load data
// ══════════════════════════════════════════════════
async function loadAll() {
  const [users, graph] = await Promise.all([getJSON("/api/users"), getJSON("/api/graph")]);
  state.users = users;

  const w = svg.clientWidth || 600, h = svg.clientHeight || 440;
  const existing = new Map(state.nodes.map(n => [n.name, n]));
  state.nodes = graph.nodes.map((name, i) => {
    if (existing.has(name)) return existing.get(name);
    const angle = (i / graph.nodes.length) * Math.PI * 2;
    return {
      name,
      x: w / 2 + Math.cos(angle) * Math.min(w, h) * 0.3,
      y: h / 2 + Math.sin(angle) * Math.min(w, h) * 0.3,
      vx: 0, vy: 0,
    };
  });
  state.edges = graph.edges;

  document.getElementById("statUsers").textContent = state.users.length;
  document.getElementById("statEdges").textContent = state.edges.length;

  renderUserList();
  if (state.selected && !state.users.some(u => u.name === state.selected)) state.selected = null;
  if (state.selected) selectUser(state.selected, false);
}

function friendCountOf(name) {
  return state.edges.filter(e => e.a === name || e.b === name).length;
}

function renderUserList() {
  userListEl.innerHTML = "";
  const q = state.filter.toLowerCase();
  const shown = state.users
    .filter(u => !q || u.name.toLowerCase().includes(q))
    .sort((a, b) => a.name.localeCompare(b.name));

  if (!shown.length) {
    userListEl.innerHTML = `<div class="userlist-empty">No people match.</div>`;
    return;
  }
  shown.forEach(u => {
    const chip = document.createElement("div");
    chip.className = "user-chip" + (state.selected === u.name ? " active" : "");
    chip.innerHTML = `
      <span class="user-avatar" style="background:${avatarColor(u.name)}">${esc(initial(u.name))}</span>
      <div class="user-chip-body">
        <div class="user-chip-name">${esc(u.name)}</div>
        <div class="user-chip-meta">${esc(u.age)} · ${esc(u.interests[0] || "—")}</div>
      </div>
      <span class="user-chip-badge">${friendCountOf(u.name)}</span>`;
    chip.onclick = () => selectUser(u.name);
    userListEl.appendChild(chip);
  });
}

document.getElementById("userSearch").addEventListener("input", (e) => {
  state.filter = e.target.value.trim();
  renderUserList();
});

// ══════════════════════════════════════════════════
//  Force-directed layout (simple spring simulation)
// ══════════════════════════════════════════════════
let dragging = null;
let dragMoved = 0;
let simRunning = false;

function tick() {
  const w = svg.clientWidth || 600, h = svg.clientHeight || 440;
  const nodes = state.nodes;

  // repulsion
  for (let i = 0; i < nodes.length; i++) {
    for (let j = i + 1; j < nodes.length; j++) {
      const a = nodes[i], b = nodes[j];
      let dx = a.x - b.x, dy = a.y - b.y;
      let dist2 = dx * dx + dy * dy || 0.01;
      let dist = Math.sqrt(dist2);
      const force = 2400 / dist2;
      dx /= dist; dy /= dist;
      a.vx += dx * force; a.vy += dy * force;
      b.vx -= dx * force; b.vy -= dy * force;
    }
  }
  // spring attraction along edges
  state.edges.forEach(e => {
    const a = nodes.find(n => n.name === e.a), b = nodes.find(n => n.name === e.b);
    if (!a || !b) return;
    let dx = b.x - a.x, dy = b.y - a.y;
    let dist = Math.sqrt(dx * dx + dy * dy) || 0.01;
    const target = 135;
    const force = (dist - target) * 0.02;
    dx /= dist; dy /= dist;
    a.vx += dx * force; a.vy += dy * force;
    b.vx -= dx * force; b.vy -= dy * force;
  });
  // center gravity + integrate
  nodes.forEach(n => {
    if (n === dragging) return;
    n.vx += (w / 2 - n.x) * 0.001;
    n.vy += (h / 2 - n.y) * 0.001;
    n.vx *= 0.82; n.vy *= 0.82;
    n.x += n.vx; n.y += n.vy;
    n.x = Math.max(34, Math.min(w - 34, n.x));
    n.y = Math.max(34, Math.min(h - 34, n.y));
  });

  draw();
  if (simRunning) requestAnimationFrame(tick);
}

function strengthClass(weight) {
  if (weight >= 8) return "strong";
  if (weight >= 4) return "medium";
  return "weak";
}

function draw() {
  const sel = state.selected;
  // friends of the selected node (for highlight/dim)
  const friendsOfSel = new Set();
  if (sel) state.edges.forEach(e => {
    if (e.a === sel) friendsOfSel.add(e.b);
    if (e.b === sel) friendsOfSel.add(e.a);
  });

  const svgW = svg.clientWidth || 600, svgH = svg.clientHeight || 440;
  const parts = [`
    <defs>
      <radialGradient id="nodeFill" cx="35%" cy="30%">
        <stop offset="0%" stop-color="#231F38"/>
        <stop offset="100%" stop-color="#151226"/>
      </radialGradient>
      <linearGradient id="nodeFillActive" x1="0%" y1="0%" x2="100%" y2="100%">
        <stop offset="0%" stop-color="#A78BFA"/>
        <stop offset="100%" stop-color="#EC4899"/>
      </linearGradient>
      <linearGradient id="edgeStrong" gradientUnits="userSpaceOnUse" x1="0" y1="0" x2="${svgW}" y2="${svgH}">
        <stop offset="0%" stop-color="#A78BFA"/>
        <stop offset="100%" stop-color="#EC4899"/>
      </linearGradient>
    </defs>`];

  state.edges.forEach(e => {
    const a = state.nodes.find(n => n.name === e.a), b = state.nodes.find(n => n.name === e.b);
    if (!a || !b) return;
    const touchesSel = sel && (e.a === sel || e.b === sel);
    const dim = sel && !touchesSel;
    parts.push(`<line class="edge ${strengthClass(e.weight)}${dim ? " dim" : ""}"
      x1="${a.x}" y1="${a.y}" x2="${b.x}" y2="${b.y}"
      stroke-width="${1 + e.weight / 3}"><title>${esc(e.a)} ↔ ${esc(e.b)} · weight ${e.weight}</title></line>`);
    // show the weight number on the selected node's edges
    if (touchesSel) {
      parts.push(`<text class="edge-weight" x="${(a.x + b.x) / 2}" y="${(a.y + b.y) / 2 - 5}">${e.weight}</text>`);
    }
  });

  // pending "connect" line follows the cursor
  if (state.linkingFrom && state.mouse) {
    const src = state.nodes.find(n => n.name === state.linkingFrom);
    if (src) parts.push(`<line class="edge pending" x1="${src.x}" y1="${src.y}" x2="${state.mouse.x}" y2="${state.mouse.y}" stroke-width="2"></line>`);
  }

  state.nodes.forEach(n => {
    const isActive = n.name === sel;
    const isFriend = friendsOfSel.has(n.name);
    const isLinking = n.name === state.linkingFrom;
    const dim = sel && !isActive && !isFriend && !isLinking;
    const friendCount = friendCountOf(n.name);
    const r = 17 + Math.min(friendCount, 6) * 1.6 + (isActive ? 8 : 0);
    parts.push(`
      <g class="node${isActive ? " sel" : ""}${dim ? " dim" : ""}" data-name="${esc(n.name)}">
        <circle class="node-circle${isActive ? " active" : ""}${isFriend ? " friend" : ""}${isLinking ? " linking" : ""}" cx="${n.x}" cy="${n.y}" r="${r}"></circle>
        <circle class="node-halo${isActive ? " on" : ""}" cx="${n.x}" cy="${n.y}" r="${r + 4}"></circle>
        <text class="node-label" x="${n.x}" y="${n.y + r + 16}">${esc(n.name)}</text>
      </g>`);
  });

  svg.innerHTML = parts.join("");
}

// ── Interaction: pointer events, delegated once (works for mouse + touch) ──
svg.addEventListener("pointerdown", (e) => {
  const g = e.target.closest(".node");
  if (!g) return;
  dragging = state.nodes.find(n => n.name === g.dataset.name);
  dragMoved = 0;
  svg.setPointerCapture(e.pointerId);
  e.preventDefault();
});

svg.addEventListener("pointermove", (e) => {
  const rect = svg.getBoundingClientRect();
  const x = e.clientX - rect.left, y = e.clientY - rect.top;
  if (state.linkingFrom) {
    state.mouse = { x, y };
    if (!simRunning) draw();
  }
  if (!dragging) return;
  dragMoved += Math.abs(e.movementX) + Math.abs(e.movementY);
  dragging.x = x;
  dragging.y = y;
  dragging.vx = 0; dragging.vy = 0;
  if (!simRunning) draw();
});

svg.addEventListener("pointerup", () => {
  const wasDragging = dragging;
  dragging = null;
  if (wasDragging && dragMoved < 6) {           // a click, not a drag
    onNodeClick(wasDragging.name);
  } else if (!wasDragging && state.linkingFrom) { // clicked empty background
    cancelLinking();
  }
});

function cancelLinking() {
  if (!state.linkingFrom) return;
  state.linkingFrom = null;
  state.mouse = null;
  toast("Connect cancelled");
  draw();
}

document.addEventListener("keydown", (e) => {
  if (e.key !== "Escape") return;
  cancelLinking();
  modalBackdrop.classList.remove("open");
});

function startSim() {
  if (simRunning) return;
  simRunning = true;
  requestAnimationFrame(tick);
  setTimeout(() => { simRunning = false; }, 2500); // settle then stop, saves CPU
}

// ══════════════════════════════════════════════════
//  Node click: select, or complete a pending connection
// ══════════════════════════════════════════════════
async function onNodeClick(name) {
  if (state.linkingFrom && state.linkingFrom !== name) {
    const from = state.linkingFrom;
    state.linkingFrom = null;
    state.mouse = null;
    try {
      await postJSON("/api/friendship", { a: from, b: name });
      toast(`Connected ${from} ↔ ${name}`, "success");
    } catch (err) { toast("Could not connect: " + err.message, "error"); }
    await loadAll();
    startSim();
    return;
  }
  if (state.linkingFrom === name) { cancelLinking(); return; }
  selectUser(name);
}

// ══════════════════════════════════════════════════
//  Inspector panel
// ══════════════════════════════════════════════════
async function selectUser(name, refresh = true) {
  state.selected = name;
  if (refresh) draw();
  renderUserList();

  let user, recs, bfs, weighted;
  try {
    [user, recs, bfs, weighted] = await Promise.all([
      getJSON(`/api/user/${encodeURIComponent(name)}`),
      getJSON(`/api/recommendations/${encodeURIComponent(name)}`),
      getJSON(`/api/bfs/${encodeURIComponent(name)}`),
      getJSON(`/api/weighted/${encodeURIComponent(name)}`),
    ]);
  } catch (err) {
    toast("Could not load profile: " + err.message, "error");
    return;
  }

  const segBtn = (friend, key) => {
    const on = strengthClass(friend.weight) === key;
    return `<button class="w-${key}${on ? " on" : ""}" data-action="weight" data-friend="${esc(friend.name)}" data-w="${WEIGHTS[key]}" title="Set ${key} tie">${key[0].toUpperCase()}</button>`;
  };

  inspector.innerHTML = `
    <div class="insp-header">
      <span class="insp-avatar" style="background:${avatarColor(user.name)}">${esc(initial(user.name))}</span>
      <div>
        <h3 class="insp-name">${esc(user.name)}</h3>
        <p class="insp-email">${esc(user.email)} · age ${esc(user.age)}</p>
      </div>
    </div>

    <div class="insp-cards">
      <div class="insp-card"><div class="insp-card-num">${weighted.length}</div><div class="insp-card-label">Friends</div></div>
      <div class="insp-card"><div class="insp-card-num">${bfs.length}<span style="font-size:12px;color:var(--paper-dim)">/${state.users.length}</span></div><div class="insp-card-label">BFS reach</div></div>
    </div>

    <div class="insp-section">
      <div class="insp-label">Interests</div>
      ${user.interests.map(i => `<span class="tag">${esc(i)}</span>`).join("") || '<span class="tag">none</span>'}
    </div>

    <div class="insp-section">
      <div class="insp-label"><span>Friends &amp; tie strength</span>
        <button class="mini-btn" data-action="link">+ connect</button>
      </div>
      ${weighted.map(f => `
        <div class="friend-row">
          <span class="friend-name" data-action="goto" data-friend="${esc(f.name)}" title="Open ${esc(f.name)}">${esc(f.name)}</span>
          <span class="seg">${segBtn(f, "weak")}${segBtn(f, "medium")}${segBtn(f, "strong")}</span>
          <button class="btn-x" data-action="unfriend" data-friend="${esc(f.name)}" title="Remove friendship">✕</button>
        </div>`).join("") || '<p class="muted-note">No friends yet — click <b>+ connect</b>, then a node.</p>'}
    </div>

    <div class="insp-section">
      <div class="insp-label">Recommended friends</div>
      ${recs.slice(0, 5).map(r => `
        <div class="rec-row">
          <span>${esc(r.name)}</span>
          <span class="rec-meta">
            <span class="rec-count">${r.mutualCount} mutual</span>
            <button class="mini-btn" data-action="befriend" data-friend="${esc(r.name)}">+ add</button>
          </span>
        </div>`).join("") || '<p class="muted-note">No recommendations yet.</p>'}
    </div>

    <div class="insp-section">
      <div class="insp-label">BFS traversal from here</div>
      <div class="bfs-order">
        ${bfs.map((n, i) => `<span class="bfs-step"><span class="idx">${i + 1}</span>${esc(n)}</span>`).join("")}
      </div>
    </div>
  `;
}

// one delegated handler for every inspector button
inspector.addEventListener("click", async (e) => {
  const el = e.target.closest("[data-action]");
  if (!el || !state.selected) return;
  const me = state.selected, other = el.dataset.friend;

  try {
    switch (el.dataset.action) {
      case "link":
        state.linkingFrom = me;
        toast(`Click another node to connect with ${me}`);
        draw();
        break;
      case "goto":
        selectUser(other);
        break;
      case "weight":
        await postJSON("/api/weight", { a: me, b: other, weight: parseInt(el.dataset.w, 10) });
        toast(`Tie ${me} ↔ ${other} updated`, "success");
        await loadAll(); startSim();
        break;
      case "unfriend":
        await deleteJSON("/api/friendship", { a: me, b: other });
        toast(`Removed ${me} ↔ ${other}`);
        await loadAll(); startSim();
        break;
      case "befriend":
        await postJSON("/api/friendship", { a: me, b: other });
        toast(`Connected ${me} ↔ ${other}`, "success");
        await loadAll(); startSim();
        break;
    }
  } catch (err) {
    toast("Action failed: " + err.message, "error");
  }
});

// ══════════════════════════════════════════════════
//  Add user modal
// ══════════════════════════════════════════════════
const modalBackdrop = document.getElementById("modalBackdrop");
document.getElementById("addUserBtn").onclick = () => {
  modalBackdrop.classList.add("open");
  document.getElementById("fName").focus();
};
document.getElementById("cancelAdd").onclick = () => modalBackdrop.classList.remove("open");
modalBackdrop.addEventListener("click", (e) => {
  if (e.target === modalBackdrop) modalBackdrop.classList.remove("open");
});

document.getElementById("addUserForm").addEventListener("submit", async (e) => {
  e.preventDefault();
  const name = document.getElementById("fName").value.trim();
  const email = document.getElementById("fEmail").value.trim();
  const age = parseInt(document.getElementById("fAge").value, 10);
  const interests = document.getElementById("fInterests").value.split(",").map(s => s.trim()).filter(Boolean);
  if (!name) { toast("Name is required", "error"); return; }

  try {
    await postJSON("/api/user", { name, email, age, interests });
    toast(`Added ${name}`, "success");
    modalBackdrop.classList.remove("open");
    e.target.reset();
    await loadAll();
    startSim();
    selectUser(name); // open the new person right away
  } catch (err) {
    toast("Could not add: " + err.message, "error");
  }
});

// ══════════════════════════════════════════════════
//  Init
// ══════════════════════════════════════════════════
window.addEventListener("resize", () => draw());
loadAll().then(() => { draw(); startSim(); }).catch(err => {
  inspector.innerHTML = `<div class="empty-state"><p class="empty-glyph">◈</p>
    <p>Could not reach the backend.<br>Is the C++ server running?<br><code>./server</code> (or <code>server.exe</code> on Windows)</p></div>`;
  toast("Backend not reachable: " + err.message, "error");
});
