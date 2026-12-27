// Selling: the checkout links, the edition chooser and its demo videos.
// The shop is closed for now. While CHECKOUT is empty the page only has the free beta, and tools/make_site.py leaves
// this file, the prices and every "buy" button out of the site it makes.

// Checkout links (Polar). Filling them in opens the shop: the page goes from "get the free beta" to "buy overgrown".
const CHECKOUT = { overgrown: "", generative: "" };
// The installers people can try for 7 days.
const TRIAL = { overgrown: "", generative: "" };

const shopIsOpen = Object.values(CHECKOUT).some(Boolean);
document.documentElement.dataset.shop = shopIsOpen ? "open" : "closed";

// ---- Buying: every "buy" button opens the edition chooser over the blurred page. ----
const chooser = document.getElementById("buy");
const videos = [];

function openChooser() {
  if (chooser.open) return;
  stopCurrent();
  stopHearing();
  hushFilm();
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
if (location.hash === "#updates") document.getElementById("updates").open = true;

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
