// Overgrown site: the sound garden and "fuck it up" mode.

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
toggle.addEventListener("click", () => setChaos(!document.body.classList.contains("chaos")));

// ---- Buying: every "buy" button opens the edition chooser over the blurred page. ----
// Checkout links (Lemon Squeezy or other). While one is empty, its button says "coming soon".
const CHECKOUT = {
  overgrown: "",
  generative: "",
};

const chooser = document.getElementById("buy");
const videos = [];

function openChooser() {
  if (chooser.open) return;
  stopCurrent();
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
if (location.hash === "#buy") openChooser();

document.querySelectorAll("[data-checkout]").forEach((button) => {
  const url = CHECKOUT[button.dataset.checkout];
  const label = button.querySelector("span");
  if (url) {
    button.href = url;
    label.textContent = "buy " + button.dataset.price;
  } else {
    button.removeAttribute("href");
    button.setAttribute("aria-disabled", "true");
    label.textContent = "coming soon";
  }
});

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
