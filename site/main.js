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
