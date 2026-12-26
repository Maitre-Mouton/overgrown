// Overgrown site: opening the shop, the before/after player, the sound garden and "fuck it up" mode.

// ---- Links. ----
// The free beta, for as long as the shop is closed.
const BETA = "https://github.com/Maitre-Mouton/overgrown/releases/download/v0.2.0-beta/Overgrown-0.2.0-beta-mac.dmg";
// Checkout links (Polar). Filling them in opens the shop: the page goes from "get the free beta" to "buy overgrown".
const CHECKOUT = { overgrown: "", generative: "" };
// The installers people can try for 7 days.
const TRIAL = { overgrown: "", generative: "" };
// Mailing list: the address its sign-up form posts to, and what it calls the email field. The form shows once it's filled.
const NEWSLETTER = { action: "", field: "email_address" };

const shopIsOpen = Object.values(CHECKOUT).some(Boolean);
document.documentElement.dataset.shop = shopIsOpen ? "open" : "closed";
document.querySelectorAll("[data-beta]").forEach((link) => { link.href = BETA; });

const letter = document.querySelector(".letter");
if (NEWSLETTER.action) {
  letter.action = NEWSLETTER.action;
  letter.querySelector("input").name = NEWSLETTER.field;
  letter.hidden = false;
}

// ---- Before / after: one track, three ways, always in the same place in the music. ----
// Files: hear/<name>-dry, -grown and -chaos.m4a, made with overgrow_render_clip (see the README), all the same length.
// stems: how loud the track is along the way, 0 to 9. blooms: how much Overgrown adds there.
const TAKES = [
  { name: "guitar", stems: "998877877566889877899877888865799986500000000000", blooms: "012677676567789667556886667876656766777654441110" },
  { name: "keys", stems: "888787765987777766987887877987777760000000000000", blooms: "002456867765668779666677679787778787776554433311" },
  { name: "beat", stems: "975786787778778777776887777798748767000000000000", blooms: "000275567777887899899787778678988788888777543335" },
];
const MODES = ["dry", "grown", "chaos"];
const GROWS_BY_ITSELF_AT = 4.5; // seconds into the first listen, so people hear the garden arrive

const hear = document.getElementById("hear");
const stems = hear.querySelector(".stems");
const playButton = hear.querySelector(".play");
const sets = {}; // name -> { dry, grown, chaos } audio elements
let take = TAKES[0];
let mode = "dry";
let chosen = false; // someone touched the switch: stop doing it for them
let fade = 0;

const svg = (tag, attributes, parent) => {
  const el = document.createElementNS("http://www.w3.org/2000/svg", tag);
  Object.entries(attributes).forEach(([k, v]) => el.setAttribute(k, v));
  if (parent) parent.append(el);
  return el;
};

// What can grow on a stem, drawn around its tip (0, 0).
const PETAL = "M0 0 C-9 -5 -8 -17 0 -19 C8 -17 9 -5 0 0 Z";
const daisy = (petals) => [0, 72, 144, 216, 288].map((a) => `<path class="${petals}" transform="rotate(${a})" d="${PETAL}"/>`).join("") + '<circle class="butter" r="6.5"/>';
const GROWTHS = [
  daisy("pink"),
  '<path class="leafy" d="M0 4 C-14 2 -20 -8 -21 -18 C-9 -18 0 -9 0 4 Z"/><path class="leafy" d="M0 4 C14 2 20 -8 21 -18 C9 -18 0 -9 0 4 Z"/>',
  daisy("lilac"),
  '<path class="peach" d="M-11 -20 L-5 -13 L0 -23 L5 -13 L11 -20 C15 -7 9 3 0 3 C-9 3 -15 -7 -11 -20 Z"/>',
  daisy("cream"),
  '<circle class="berry" cx="-6" cy="-6" r="7"/><circle class="berry" cx="7" cy="-9" r="7"/><circle class="berry" cx="1" cy="-18" r="7"/>',
];
const BIRD = '<path class="butter" d="M-18 -8 C-18 -22 -4 -26 6 -20 C13 -24 20 -21 21 -18 L14 -15 C15 -3 4 4 -6 3 C-13 1 -18 -2 -18 -8 Z"/><path class="lilac" d="M-8 -11 C-3 -15 4 -12 5 -8 C0 -5 -5 -7 -8 -11 Z"/><circle class="dot" cx="10" cy="-18" r="1.8"/>';

function drawStems() {
  stems.replaceChildren();
  const ground = 182, step = 960 / take.stems.length;
  const quiet = take.stems.lastIndexOf(take.stems.match(/[1-9]0*$/)[0][0]) + 1;
  [...take.stems].forEach((digit, i) => {
    const height = 10 + digit * 13.5, bloom = +take.blooms[i];
    const x = (i + 0.5) * step, lean = ((i * 37) % 13) - 6, side = i % 2 ? 1 : -1;
    const stem = svg("g", { class: "stem", transform: `translate(${x.toFixed(1)} ${ground})`, style: `--late:${i * 22}ms` }, stems);
    svg("path", { class: "stalk", d: `M0 0 Q${-lean} ${-height / 2} ${lean} ${-height}` }, stem);
    if (height > 60) {
      svg("path", { class: "leafy grows", d: `M0 ${-height * 0.4} q${side * 4} -11 ${side * 17} -12 q${-side * 2} 13 ${-side * 17} 12 Z` }, stem);
    }
    // Past the end of the track only its garden is left: small things on the ground.
    const kind = i >= quiet ? (i % 3 ? 1 : 0) : (i * 5 + (i >> 2)) % GROWTHS.length;
    const size = (0.45 + bloom * 0.075).toFixed(2);
    const tip = svg("g", { transform: `translate(${lean} ${-height}) rotate(${lean * 2}) scale(${size})` }, stem);
    const bird = i === 13 || i === 31;
    if (bloom > 1) svg("g", { class: "grows" }, tip).innerHTML = bird ? BIRD : GROWTHS[kind];
    else svg("circle", { class: "bud", r: 5 }, tip);
  });
  svg("path", { class: "ground", d: "M4 183 C160 177 300 189 480 183 S800 178 956 184" }, stems);
}

const playing = () => sets[take.name] && !sets[take.name].dry.paused;

function audioFor(t) {
  return (sets[t.name] ??= Object.fromEntries(MODES.map((m) => {
    const audio = new Audio(`hear/${t.name}-${m}.m4a`);
    audio.preload = "auto";
    if (m === "dry") audio.addEventListener("ended", () => stopHearing(true));
    return [m, audio];
  })));
}

/** Slides to the chosen version. iPhones ignore the volume, hence muting too. */
function mix(now = false) {
  const set = sets[take.name];
  if (!set) return;
  const wanted = set[mode], leader = MODES.map((m) => set[m]).find((a) => !a.muted && !a.paused) || set.dry;
  if (wanted !== leader && Math.abs(wanted.currentTime - leader.currentTime) > 0.04) wanted.currentTime = leader.currentTime + 0.02;
  wanted.muted = false;
  cancelAnimationFrame(fade);
  const start = performance.now(), from = MODES.map((m) => set[m].volume);
  const slide = (t) => {
    const along = now ? 1 : Math.min(1, Math.max(0, (t - start) / 180));
    MODES.forEach((m, i) => { set[m].volume = from[i] + ((m === mode ? 1 : 0) - from[i]) * along; });
    if (along < 1) fade = requestAnimationFrame(slide);
    else MODES.forEach((m) => { set[m].muted = m !== mode; });
  };
  if (now) slide(start); else fade = requestAnimationFrame(slide);
}

function setMode(next) {
  mode = next;
  hear.querySelector(`input[value="${mode}"]`).checked = true;
  hear.classList.toggle("grown", mode !== "dry");
  setChaos(mode === "chaos");
  mix(!playing());
}

function follow() {
  if (!playing()) return;
  const { dry } = sets[take.name];
  const at = dry.duration ? (dry.currentTime / dry.duration) * take.stems.length : 0;
  stems.querySelectorAll(".stem").forEach((stem, i) => stem.classList.toggle("past", i <= at));
  if (!chosen && dry.currentTime > GROWS_BY_ITSELF_AT) { chosen = true; setMode("grown"); }
  requestAnimationFrame(follow);
}

function startHearing(at = 0) {
  stopCurrent();
  const set = audioFor(take);
  MODES.forEach((m) => { set[m].currentTime = at; set[m].muted = m !== mode; set[m].volume = m === mode ? 1 : 0; });
  hear.classList.add("playing");
  playButton.setAttribute("aria-label", "Pause");
  Promise.all(MODES.map((m) => set[m].play())).then(() => { mix(true); follow(); }, () => stopHearing());
}

function stopHearing(rewind = false) {
  const set = sets[take.name];
  if (set) MODES.forEach((m) => { set[m].pause(); if (rewind) set[m].currentTime = 0; });
  hear.classList.remove("playing");
  playButton.setAttribute("aria-label", "Play");
  if (rewind) stems.querySelectorAll(".past").forEach((stem) => stem.classList.remove("past"));
}

TAKES.forEach((t, i) => {
  const label = document.createElement("label");
  label.innerHTML = `<input type="radio" name="take" value="${t.name}"${i ? "" : " checked"}><span>${t.name}</span>`;
  label.querySelector("input").addEventListener("change", () => {
    const wasPlaying = playing();
    stopHearing(true);
    take = t;
    drawStems();
    if (wasPlaying) startHearing();
  });
  hear.querySelector(".takes").append(label);
});
hear.querySelectorAll('input[name="mode"]').forEach((input) =>
  input.addEventListener("change", () => { chosen = true; setMode(input.value); }));
playButton.addEventListener("click", () => {
  if (playing()) stopHearing();
  else startHearing(sets[take.name] ? sets[take.name].dry.currentTime : 0);
});
stems.addEventListener("click", (event) => {
  const box = stems.getBoundingClientRect(), { duration } = audioFor(take).dry;
  startHearing(duration ? ((event.clientX - box.left) / box.width) * duration : 0);
});
drawStems();

// ---- The sound garden: tap a critter to hear it, tap again to stop. ----
let current = null; // { button, audio }

function stopCurrent() {
  if (!current) return;
  current.audio.pause();
  current.button.classList.remove("playing");
  current.button.setAttribute("aria-pressed", "false");
  current = null;
}

document.querySelectorAll(".critter").forEach((button) => {
  button.setAttribute("aria-pressed", "false");
  button.addEventListener("click", () => {
    const wasThis = current && current.button === button;
    stopCurrent();
    stopHearing();
    if (wasThis) return;
    const audio = new Audio(button.dataset.sound);
    if (document.body.classList.contains("chaos")) {
      audio.preservesPitch = false;
      audio.playbackRate = 0.55 + Math.random() * 1.1; // tape gone wrong
    }
    audio.addEventListener("ended", () => { if (current && current.audio === audio) stopCurrent(); });
    current = { button, audio };
    button.classList.add("playing");
    button.setAttribute("aria-pressed", "true");
    audio.play().catch(stopCurrent);
  });
});

// ---- Fuck it up: every hand-drawn line boils and the screenshot goes wild. ----
const toggle = document.getElementById("chaos-toggle");
const shot = document.getElementById("shot");
const noise = document.getElementById("wobble-noise");
const map = document.getElementById("wobble-map");
const calmMotion = window.matchMedia("(prefers-reduced-motion: reduce)");
let boil = null;

function setChaos(on) {
  document.body.classList.toggle("chaos", on);
  toggle.setAttribute("aria-pressed", String(on));
  toggle.querySelector("span").textContent = on ? "ok, calm down" : "fuck it up";
  shot.src = on ? "img/editor_chaos.jpg" : "img/editor.jpg";
  map.setAttribute("scale", on ? "9" : "3.5");
  clearInterval(boil);
  boil = null;
  if (on && !calmMotion.matches) {
    let seed = 4;
    boil = setInterval(() => noise.setAttribute("seed", String(++seed % 50)), 110);
  } else {
    noise.setAttribute("seed", "4");
  }
}

// Preload the wild screenshot so the swap is instant.
new Image().src = "img/editor_chaos.jpg";
toggle.addEventListener("click", () => {
  chosen = true;
  setMode(mode === "chaos" ? "grown" : "chaos");
});

// ---- Buying: every "buy" button opens the edition chooser over the blurred page. ----
const chooser = document.getElementById("buy");
const videos = [];

function openChooser() {
  if (chooser.open) return;
  stopCurrent();
  stopHearing();
  chooser.showModal();
  history.replaceState(null, "", "#buy");
}

function stopVideos() {
  videos.forEach(({ video, media }) => {
    video.pause();
    video.currentTime = 0;
    media.classList.remove("playing");
  });
}

document.querySelectorAll("[data-buy]").forEach((el) =>
  el.addEventListener("click", (event) => {
    event.preventDefault();
    openChooser();
  }));
chooser.querySelector("[data-close]").addEventListener("click", () => chooser.close());
// A click on the empty space around the cards closes it too (Escape as well, built in).
chooser.addEventListener("click", (event) => { if (event.target === chooser) chooser.close(); });
chooser.addEventListener("close", () => {
  stopVideos();
  if (location.hash === "#buy") history.replaceState(null, "", location.pathname + location.search);
});
if (location.hash === "#buy" && shopIsOpen) openChooser();

// The checkout (Polar) opens over the page, so nobody leaves it to pay. Without its script, the link still works.
function offer(selector, links, onClick) {
  document.querySelectorAll(`[${selector}]`).forEach((button) => {
    const url = links[button.getAttribute(selector)];
    if (!url) {
      button.setAttribute("aria-disabled", "true");
      button.querySelector("span").textContent = "coming soon";
      return;
    }
    button.href = url;
    if (onClick) button.addEventListener("click", (event) => onClick(event, url));
  });
}

offer("data-checkout", CHECKOUT, (event, url) => {
  const checkout = window.Polar && window.Polar.EmbedCheckout;
  if (!checkout) return;
  event.preventDefault();
  chooser.close(); // it sits above everything else, the checkout included
  checkout.create(url, { theme: "light" });
});
offer("data-trial", TRIAL);

if (shopIsOpen) {
  const script = document.createElement("script");
  script.src = "https://cdn.jsdelivr.net/npm/@polar-sh/checkout@0.6.2/dist/embed.global.js";
  document.head.append(script);
}

// ---- Demo videos: hovering a card plays its video (a tap on a phone), with sound when the browser allows. ----
document.querySelectorAll(".media").forEach((media) => {
  const src = media.dataset.video;
  if (!src) return;
  const video = document.createElement("video");
  video.src = src;
  video.loop = true;
  video.playsInline = true;
  video.preload = "metadata";
  video.setAttribute("aria-hidden", "true");
  media.appendChild(video);
  media.classList.add("has-video");
  videos.push({ video, media });

  const card = media.closest(".ed");
  const play = () => {
    stopVideos();
    media.classList.add("playing");
    video.muted = false;
    video.play().catch(() => {
      video.muted = true; // no sound allowed yet: play it silently
      video.play().catch(() => media.classList.remove("playing"));
    });
  };
  const stop = () => {
    video.pause();
    video.currentTime = 0;
    media.classList.remove("playing");
  };
  card.addEventListener("pointerenter", (event) => { if (event.pointerType === "mouse") play(); });
  card.addEventListener("pointerleave", (event) => { if (event.pointerType === "mouse") stop(); });
  media.addEventListener("click", () => (media.classList.contains("playing") ? stop() : play()));
});
