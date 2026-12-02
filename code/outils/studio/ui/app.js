/* 2pets studio -- moitie navigateur.
 *
 * Trois colonnes : les montres, l'ecran tel que la montre le dessine, les
 * reglages. Rien n'est invente ici : l'icone et le GIF viennent des memes
 * outils que le firmware (/api/icon.png et /api/pet.gif passent par
 * tama_icon.py et pet_gif.py), et les positions sont celles de
 * components/tamagoshi/tamagoshi_app.cpp.
 */
'use strict';

/* Relatif : la meme page est servie telle quelle par le studio autonome
 * (http://127.0.0.1:8099/) et par le panneau du harnais (/2pets/). */
const API = 'api';

const C = {
  text: '#F4E9FF',
  dim: '#9A8FB0',
  pink: '#FF6FA8',
  cyan: '#39E0C8',
  red: '#FF5A4A',
  yellow: '#FFC94A',
};

/* Les cinq tuiles de la page du compagnon : memes centres, meme ordre que
 * k_top_cx[] et k_icon_x[] dans le firmware (k_icon_x + 22). */
const TILES = [
  { cx: 137, y: 14, glyph: 1, tint: C.cyan, cap: 'Chercher' },
  { cx: 273, y: 14, glyph: 2, tint: C.pink, cap: 'Marier' },
  { cx: 68, y: 400, glyph: 3, tint: C.red, cap: 'Battre' },
  { cx: 205, y: 400, glyph: 4, tint: C.dim, cap: 'Divorcer' },
  { cx: 342, y: 400, glyph: 5, tint: C.yellow, cap: 'Bébé' },
];

const S = {
  variants: [],
  active: null,
  ports: [],
  portOk: true,
  busy: false,
  job: { id: 0, total: 0, running: false },
  timer: null,
  dirty: null,
};

const $ = (id) => document.getElementById(id);
const clamp = (v, a, b) => Math.min(b, Math.max(a, v));

/* ------------------------------------------------------------ reseau */
async function api(path, opts) {
  const r = await fetch(API + path, opts);
  let body = {};
  try { body = await r.json(); } catch { body = {}; }
  if (!r.ok) throw new Error(body.error || ('HTTP ' + r.status));
  return body;
}

function post(path, data) {
  return api(path, {
    method: 'POST',
    headers: { 'Content-Type': 'application/json' },
    body: JSON.stringify(data || {}),
  });
}

/* -------------------------------------------------------------- glyphes */
function glyphSvg(kind, tint) {
  const ring = (x, y, d, w = 3) =>
    `<circle cx="${x + d / 2}" cy="${y + d / 2}" r="${d / 2 - w / 2}" stroke-width="${w}"/>`;
  const dot = (x, y, s) =>
    `<rect x="${x}" y="${y}" width="${s}" height="${s}" rx="${s / 2}" fill="${tint}" stroke="none"/>`;

  let inner = '';
  switch (kind) {
    case 0: /* reseau : trois arcs + point (en sommeil) */
      inner = ring(1, 1, 42, 3) + ring(7, 7, 30, 3) + ring(13, 13, 18, 3) + dot(19, 31, 6);
      break;
    case 1: /* chercher : loupe */
      inner = ring(8, 8, 24) +
        `<line x1="27" y1="27" x2="36" y2="36" stroke-width="4"/>`;
      break;
    case 2: /* marier : deux anneaux */
      inner = ring(4, 12, 22) + ring(18, 12, 22);
      break;
    case 3: /* battre : deux lames */
      inner = `<line x1="9" y1="35" x2="33" y2="9" stroke-width="4"/>` +
        `<line x1="11" y1="9" x2="35" y2="35" stroke-width="4"/>`;
      break;
    case 4: /* divorcer : anneaux separes + trait */
      inner = ring(2, 14, 18) + ring(24, 14, 18) +
        `<line x1="13" y1="31" x2="31" y2="13" stroke-width="3"/>`;
      break;
    case 5: /* bebe : tete + yeux + bouche */
      inner = ring(8, 6, 28) + dot(15, 17, 4) + dot(25, 17, 4) +
        `<rect x="18" y="25" width="8" height="3" rx="1.5" fill="${tint}" stroke="none"/>`;
      break;
    default:
      break;
  }
  return `<svg viewBox="0 0 44 44" width="44" height="44" fill="none"
    stroke="${tint}" stroke-linecap="round">${inner}</svg>`;
}

/* --------------------------------------------------------------- ecrans */
function buildPetPage() {
  const host = $('petDevice').querySelector('.petpage');
  for (const t of TILES) {
    const tile = document.createElement('div');
    tile.className = 'tile';
    tile.style.left = (t.cx - 39) + 'px';
    tile.style.top = t.y + 'px';
    tile.title = t.cap;
    const g = document.createElement('div');
    g.className = 'glyph';
    /* La bordure de la tuile est la teinte a 50 % d'opacite, comme dans
     * icon_tile() (LV_OPA_50 sur le liseré). */
    g.style.borderColor = t.tint + '80';
    g.innerHTML = glyphSvg(t.glyph, t.tint);
    const cap = document.createElement('div');
    cap.className = 'cap2';
    cap.textContent = t.cap;
    tile.append(g, cap);
    host.append(tile);
  }
}

function fitScreens() {
  const host = $('screens');
  const avail = host.clientWidth - 8;
  const stageW = 410 + 10;
  const s = clamp((avail - 28) / (stageW * 2), 0.45, 1);
  for (const id of ['stageLauncher', 'stagePet']) {
    const st = $(id);
    st.style.width = (stageW * s) + 'px';
    st.style.height = (502 + 10) * s + 'px';
    st.querySelector('.device').style.transform = `scale(${s})`;
  }
}

/* ------------------------------------------------------------- variantes */
function activeVariant() {
  return S.variants.find((v) => v.name === S.active) || null;
}

function renderVariants() {
  const host = $('variantList');
  host.innerHTML = '';
  for (const v of S.variants) {
    const b = document.createElement('button');
    b.className = 'variant' + (v.name === S.active ? ' on' : '');
    b.type = 'button';

    const thumb = document.createElement('div');
    thumb.className = 'thumb';
    thumb.style.backgroundImage = `url("${API}/icon.png?variant=${encodeURIComponent(v.name)}&t=${Date.now()}")`;

    const meta = document.createElement('div');
    meta.className = 'meta';
    const nm = document.createElement('div');
    nm.className = 'name';
    nm.textContent = v.name;
    const pet = document.createElement('div');
    pet.className = 'pet';
    pet.textContent = v.petName || 'nom automatique';
    const built = document.createElement('div');
    if (v.dist && v.dist.built) {
      built.className = 'built';
      built.textContent = `${v.dist.mb} Mo · ${v.dist.when}`;
    } else {
      built.className = 'notbuilt';
      built.textContent = 'pas encore compilée';
    }
    meta.append(nm, pet, built);
    b.append(thumb, meta);
    b.onclick = () => selectVariant(v.name);
    host.append(b);
  }
}

function renderFields() {
  const v = activeVariant();
  if (!v) return;

  /* Ne pas ecraser une saisie en cours : la relecture periodique de l'etat
   * ne doit pas reprendre la main sur le clavier. */
  if (document.activeElement !== $('name')) $('name').value = v.petName || '';
  $('mockName').textContent = $('name').value.trim() || 'Mochi';

  const t = Date.now();
  $('launcherIcon').src = `${API}/icon.png?variant=${encodeURIComponent(v.name)}&t=${t}`;
  $('petGif').src = `${API}/pet.gif?variant=${encodeURIComponent(v.name)}&t=${t}`;
  $('gifPic').style.backgroundImage = `url("${API}/pet.gif?variant=${encodeURIComponent(v.name)}&t=${t}")`;
  $('iconPic').style.backgroundImage = `url("${API}/icon.png?variant=${encodeURIComponent(v.name)}&t=${t}")`;

  $('gifFile').textContent = v.gifName || 'aucun';
  $('gifSub').textContent = v.gifExists ? 'déposer un autre GIF, ou cliquer' : 'choisir un GIF';
  $('iconFile').textContent = v.iconName || 'dessin par défaut';
  $('iconSub').textContent = v.iconExists ? 'déposer une autre image, ou cliquer' : 'choisir une image';

  /* Les trois animations d'action : meme chose pour chacune, seule la route
   * d'apercu change (l'outil du firmware les normalise pareil). */
  for (const kind of ['divorce', 'marry', 'fight']) {
    $(kind + 'Pic').style.backgroundImage =
      `url("${API}/${kind}.gif?variant=${encodeURIComponent(v.name)}&t=${t}")`;
    $(kind + 'File').textContent = v[kind + 'Name'] || 'animation par défaut';
    $(kind + 'Sub').textContent = v[kind + 'Exists']
      ? 'déposer un autre GIF, ou cliquer'
      : 'choisir un GIF (facultatif)';
  }

  renderPorts();

  /* Un binaire qui ne correspond plus a la fiche enverrait l'ancien
   * compagnon sur la montre : on refuse le flash et on dit pourquoi.
   * Meme logique pour le port : ecrire sur un port absent ne peut que
   * echouer, et un port present n'est pas forcement la bonne montre. */
  const bin = v.dist && v.dist.built;
  const stale = !!(v.dist && v.dist.stale);
  $('btnFlash').disabled = !bin || stale || S.busy || !S.portOk;
  $('btnReset').disabled = S.busy || !S.portOk;
  if (stale) {
    $('status').className = 'statusline warn';
    $('status').textContent =
      `binaire du ${v.dist.when} dépassé (${v.dist.staleReason}) — recompiler avant de flasher.`;
    return;
  }
  if (!bin) {
    $('status').className = 'statusline';
    $('status').textContent = 'pas encore compilée : « Compiler » d’abord.';
    return;
  }
  if (!S.portOk) {
    const p = $('port').value;
    $('status').className = 'statusline warn';
    $('status').textContent = p
      ? `${p} n’est pas branché — branche la montre de cette fiche, puis « relire ».`
      : 'aucun port série : branche une montre.';
    return;
  }
  $('status').className = 'statusline ok';
  $('status').textContent = `dist/${v.name}/montre.bin · ${v.dist.mb} Mo · ${v.dist.when}`;
}

function renderPorts() {
  const sel = $('port');
  const v = activeVariant();
  const chosen = sel.value || (v && v.port) || '';
  const want = chosen || (v && v.port) || '';
  const present = [...S.ports];
  const list = [...present];
  /* Le port note dans la fiche reste visible meme si la montre est
     debranchee : on le marque, et on refuse d'ecrire dessus. Une montre a la
     fois, c'est la regle de la paire. */
  if (want && !present.includes(want)) list.unshift(want);
  if (!list.length) list.push('');

  sel.innerHTML = '';
  for (const p of list) {
    const o = document.createElement('option');
    const ok = present.includes(p);
    o.value = p;
    o.textContent = p ? (ok ? p : `${p} — débranché`) : '(aucun port détecté)';
    sel.append(o);
  }
  sel.value = list.includes(want) ? want : (present.find(Boolean) || '');
  sel.disabled = S.busy || !present.length;
  S.portOk = present.includes(sel.value);
}

function selectVariant(name) {
  S.active = name;
  renderVariants();
  renderFields();
}

/* ------------------------------------------------------------------ etat */
async function refresh() {
  const st = await api('/state');
  S.variants = st.variants;
  S.ports = st.ports;
  if (!S.active || !S.variants.some((v) => v.name === S.active)) {
    S.active = st.variants[0] ? st.variants[0].name : null;
  }
  $('rootPath').textContent = st.root;
  S.job = st.job;
  setBusy(st.job.running, st.job.title, st.job.elapsed);
  renderVariants();
  renderFields();
  if (st.job.running && !S.timer) startPolling();
  return st;
}

/* --------------------------------------------------------------- journal */
function logLine(text) {
  const pre = $('log');
  const el = document.createElement('div');
  let cls = '';
  if (/^\$ /.test(text)) cls = 'l-dim';
  else if (/^==>/.test(text)) cls = 'l-step';
  else if (/^-- /.test(text)) cls = 'l-end';
  else if (/^\s+ok\b/.test(text)) cls = 'l-ok';
  else if (/^\s+!\s/.test(text)) cls = 'l-warn';
  else if (/(erreur|error|failed|FAILED|Traceback|introuvable|refus)/.test(text)) cls = 'l-err';
  if (cls) el.className = cls;
  el.textContent = text === '' ? '\u00a0' : text;
  pre.append(el);
  if (pre.scrollHeight - pre.scrollTop - pre.clientHeight < 120) {
    pre.scrollTop = pre.scrollHeight;
  }
}

function setBusy(busy, title, elapsed) {
  S.busy = busy;
  const dot = $('logDot');
  dot.className = 'dot' + (busy ? ' run' : '');
  if (title) $('logTitle').textContent = title;
  $('logElapsed').textContent = busy && elapsed ? `${elapsed} s` : '';
  for (const id of ['btnApply', 'btnBuild', 'btnReset']) $(id).disabled = busy;
  $('btnPorts').disabled = busy;
  $('btnJournal').disabled = busy;
  const v = activeVariant();
  $('btnFlash').disabled =
    busy || !(v && v.dist && v.dist.built) || !!(v && v.dist && v.dist.stale) ||
    !S.portOk;
  $('btnReset').disabled = busy || !S.portOk;
  if (!busy && dot.className === 'dot run') dot.className = 'dot';
}

async function startJob(promise, label) {
  try {
    const res = await promise;
    $('log').innerHTML = '';
    logLine(`==> ${label}`);
    setBusy(true, res && res.variant ? `${label} · ${res.variant}` : label, 0);
    S.job = { id: res.job, total: 0, running: true };
    $('logDot').className = 'dot run';
    startPolling();
  } catch (err) {
    note(err.message, 'err');
    setBusy(false);
  }
}

function startPolling() {
  if (S.timer) return;
  const tick = async () => {
    try {
      const job = await api('/job?since=' + S.job.total);
      if (job.id !== S.job.id && S.job.id !== 0) {
        /* une autre tache a demarre : on repart du debut */
        S.job.total = 0;
        return;
      }
      S.job.id = job.id;
      for (const line of job.lines) logLine(line);
      S.job.total = job.total;

      const dot = $('logDot');
      if (job.running) {
        dot.className = 'dot run';
        $('logElapsed').textContent = `${job.elapsed} s`;
      } else {
        dot.className = 'dot' + (job.code === 0 ? ' ok' : ' err');
        $('logElapsed').textContent = `${job.elapsed} s`;
        $('logTitle').textContent = job.title + (job.code === 0 ? ' · terminé' : ' · échec');
        clearInterval(S.timer);
        S.timer = null;
        setBusy(false);
        await refresh();
        if (job.code === 0) note('terminé.', 'ok');
      }
    } catch (err) {
      clearInterval(S.timer);
      S.timer = null;
      setBusy(false);
      note(err.message, 'err');
    }
  };
  S.timer = setInterval(tick, 450);
  tick();
}

function note(text, kind) {
  const el = $('status');
  el.className = 'statusline' + (kind ? ' ' + kind : '');
  el.textContent = text;
}

/* ---------------------------------------------------------------- upload */
async function upload(kind, file) {
  if (!file) return;
  const v = activeVariant();
  if (!v) return;
  note(`envoi de ${file.name}…`);
  try {
    const q = `?kind=${kind}&name=${encodeURIComponent(file.name)}&variant=${encodeURIComponent(v.name)}`;
    const res = await api('/upload' + q, {
      method: 'POST',
      headers: { 'Content-Type': 'application/octet-stream' },
      body: await file.arrayBuffer(),
    });
    const patch = { variant: v.name };
    patch[kind] = res.path;
    await post('/save', patch);
    await refresh();
    note(`${file.name} retenu. « Écrire dans le firmware » l’installe.`, 'ok');
  } catch (err) {
    note(err.message, 'err');
  }
}

/* --------------------------------------------------------------- actions */
function wireDrop(id, kind) {
  const el = $(id);
  const input = $({ gif: 'fileGif', icon: 'fileIcon', divorce: 'fileDivorce',
                   marry: 'fileMarry', fight: 'fileFight' }[kind]);
  el.onclick = () => input.click();
  input.onchange = () => { upload(kind, input.files[0]); input.value = ''; };
  for (const ev of ['dragenter', 'dragover']) {
    el.addEventListener(ev, (e) => { e.preventDefault(); el.classList.add('over'); });
  }
  for (const ev of ['dragleave', 'drop']) {
    el.addEventListener(ev, (e) => { e.preventDefault(); el.classList.remove('over'); });
  }
  el.addEventListener('drop', (e) => {
    const f = e.dataTransfer.files && e.dataTransfer.files[0];
    if (f) upload(kind, f);
  });
}

function wire() {
  wireDrop('gifDrop', 'gif');
  wireDrop('iconDrop', 'icon');
  wireDrop('divorceDrop', 'divorce');
  wireDrop('marryDrop', 'marry');
  wireDrop('fightDrop', 'fight');

  let nameTimer = null;
  $('name').oninput = () => {
    const v = activeVariant();
    if (!v) return;
    const val = $('name').value.trim();
    $('mockName').textContent = val || 'Mochi';
    clearTimeout(nameTimer);
    nameTimer = setTimeout(async () => {
      const cur = activeVariant();
      if (!cur) return;
      try {
        await post('/save', { variant: cur.name, petName: val });
        cur.petName = val;
        renderVariants();
        note('nom enregistré dans la fiche.', 'ok');
      } catch (err) {
        note(err.message, 'err');
      }
    }, 420);
  };

  $('btnPorts').onclick = async () => { await refresh(); note('ports relus.'); };
  $('btnJournal').onclick = () => {
    const v = activeVariant();
    if (!v) return;
    startJob(post('/journal', { variant: v.name, port: $('port').value || '' }),
             'journal série (25 s)');
  };  $('port').onchange = () => { renderFields(); };

  $('btnApply').onclick = () => {
    const v = activeVariant();
    if (!v) return;
    startJob(post('/apply', {
      variant: v.name,
      petName: $('name').value.trim(),
      gif: v.gif || '',
      icon: v.icon || '',
      port: $('port').value || '',
    }), 'écrire dans le firmware');
  };

  $('btnBuild').onclick = () => {
    const v = activeVariant();
    if (!v) return;
    startJob(post('/build', { variant: v.name }), 'compiler');
  };

  $('btnFlash').onclick = () => {
    const v = activeVariant();
    if (!v) return;
    if (v.dist && v.dist.stale) {
      note(`binaire du ${v.dist.when} dépassé (${v.dist.staleReason}) : compile d’abord.`, 'err');
      return;
    }
    if (!S.portOk) {
      note(`${$('port').value || 'ce port'} n’est pas branché : rien n’a été écrit.`, 'err');
      return;
    }
    const qui = v.petName ? `${v.name} (${v.petName})` : v.name;
    if (!confirm(`Flasher ${qui} sur ${$('port').value} ?\nLa montre redémarre à la fin.`)) return;
    startJob(post('/flash', { variant: v.name, port: $('port').value || '' }), 'flasher');
  };

  $('btnReset').onclick = () => {
    const port = $('port').value || '';
    if (!port) { note('choisis un port.', 'err'); return; }
    if (!S.portOk) { note(`${port} n’est pas branché : rien n’a été effacé.`, 'err'); return; }
    if (!confirm(`Effacer la mémoire de la montre branchée sur ${port} ?\n\n` +
      'Le compagnon, le nom, le mariage, le bébé : tout repart à zéro.')) return;
    startJob(post('/reset', { port, confirm: true }), 'effacer la mémoire');
  };

  $('btnDist').onclick = async () => {
    const v = activeVariant();
    if (!v) return;
    try { await post('/open', { variant: v.name }); } catch (err) { note(err.message, 'err'); }
  };

  $('btnFolder').onclick = () => post('/open', { variant: S.active || 'montre1' })
    .catch((e) => note(e.message, 'err'));

  $('btnClearLog').onclick = () => { $('log').innerHTML = ''; };

  window.addEventListener('resize', fitScreens);
}

/* Au chargement, reprendre le journal de la derniere tache : on rouvre le
 * panneau sans perdre le compte rendu de la compilation precedente. */
async function loadLastLog() {
  if (S.timer) return;
  try {
    const job = await api('/job?since=0');
    if (!job.lines || !job.lines.length) return;
    $('log').innerHTML = '';
    for (const l of job.lines) logLine(l);
    S.job = { id: job.id, total: job.total, running: false };
    $('logTitle').textContent = job.title + (job.code === 0 ? ' · terminé' : ' · échec');
    $('logDot').className = 'dot' + (job.code === 0 ? ' ok' : ' err');
    $('logElapsed').textContent = `${job.elapsed} s`;
    $('log').scrollTop = $('log').scrollHeight;
  } catch { /* serveur sans tache : rien a reprendre */ }
}

/* ---------------------------------------------------------------- demarrage */
(async function main() {
  buildPetPage();
  wire();
  fitScreens();
  try {
    await refresh();
    await loadLastLog();
    note('prêt.');
  } catch (err) {
    note('serveur injoignable : ' + err.message, 'err');
  }
  setInterval(async () => {
    /* quand une tache tourne, c'est le poll du journal qui rafraichit ;
     * sinon on relit l'etat de temps en temps (dist, ports). */
    if (S.busy || S.timer) return;
    try { await refresh(); } catch { /* serveur arrete */ }
  }, 15000);
})();
