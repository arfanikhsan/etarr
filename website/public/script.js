(function () {
  "use strict";

  var field = document.getElementById("field");
  var reduceMotion = window.matchMedia("(prefers-reduced-motion: reduce)").matches;

  var SWAP_EVERY = reduceMotion ? 8000 : 3200; // ms between one photo leaving and a new one arriving
  var FADE = reduceMotion ? 0 : 1200;          // must match the CSS transition
  var GAP = 24;                                 // minimum space between two photos, in px

  // Normalise the list from images/images.js
  var sources = (window.ETARR_IMAGES || []).map(function (item) {
    if (typeof item === "string") item = { src: item };
    return { src: "images/" + item.src, href: item.href || null, alt: item.alt || "" };
  });
  var usePlaceholders = sources.length === 0;

  var onScreen = []; // { el, box, src }
  var bag = [];      // shuffled queue so every photo is shown before any repeats

  function shuffle(list) {
    for (var i = list.length - 1; i > 0; i--) {
      var j = Math.floor(Math.random() * (i + 1));
      var t = list[i]; list[i] = list[j]; list[j] = t;
    }
    return list;
  }

  function rand(min, max) { return min + Math.random() * (max - min); }

  function howMany() {
    var w = field.clientWidth;
    if (usePlaceholders) return w < 600 ? 3 : 5;
    return Math.min(w < 600 ? 3 : 5, Math.max(1, sources.length - 1));
  }

  function nextSource() {
    if (usePlaceholders) return null;
    var showing = onScreen.map(function (p) { return p.src; });
    for (var tries = 0; tries < sources.length * 2; tries++) {
      if (!bag.length) bag = shuffle(sources.slice());
      var s = bag.shift();
      if (showing.indexOf(s.src) === -1) return s;
    }
    return sources[Math.floor(Math.random() * sources.length)];
  }

  function overlaps(a, b) {
    return a.x < b.x + b.w + GAP && a.x + a.w + GAP > b.x &&
           a.y < b.y + b.h + GAP && a.y + a.h + GAP > b.y;
  }

  // Pick a size and a spot that does not touch the other photos.
  function findBox(ratio) {
    var W = field.clientWidth, H = field.clientHeight;
    var small = W < 600;
    var best = null;
    for (var i = 0; i < 80; i++) {
      var w = W * (small ? rand(0.32, 0.55) : rand(0.12, 0.27));
      var h = w / ratio;
      if (h > H * 0.45) { h = H * 0.45; w = h * ratio; }
      var box = {
        x: Math.round(rand(0, W - w)),
        y: Math.round(rand(0, H - h)),
        w: Math.round(w),
        h: Math.round(h)
      };
      var hits = onScreen.filter(function (p) { return overlaps(box, p.box); }).length;
      if (hits === 0) return box;
      if (!best || hits < best.hits) { best = box; best.hits = hits; }
    }
    return best;
  }

  function place(source, ratio) {
    var box = findBox(ratio);
    var el = document.createElement(source && source.href ? "a" : "div");
    el.className = "photo";
    if (source && source.href) {
      el.href = source.href;
      el.target = "_blank";
      el.rel = "noopener";
      el.setAttribute("aria-label", "Lihat di Instagram" + (source.alt ? ": " + source.alt : ""));
    }
    el.style.left = box.x + "px";
    el.style.top = box.y + "px";
    el.style.width = box.w + "px";
    el.style.height = box.h + "px";

    if (source) {
      var img = document.createElement("img");
      img.src = source.src;
      img.alt = source.alt;
      el.appendChild(img);
    } else {
      var ph = document.createElement("div");
      ph.className = "placeholder";
      el.appendChild(ph);
    }

    field.appendChild(el);
    onScreen.push({ el: el, box: box, src: source ? source.src : null });
    requestAnimationFrame(function () {
      requestAnimationFrame(function () { el.classList.add("is-visible"); });
    });
  }

  // Load the photo first so we know its shape, then put it on the page.
  function addOne(attempt) {
    attempt = attempt || 0;
    if (usePlaceholders) {
      place(null, [4 / 3, 3 / 2, 1, 16 / 10, 1.25][Math.floor(Math.random() * 5)]);
      return;
    }
    var source = nextSource();
    var probe = new Image();
    probe.onload = function () {
      place(source, probe.naturalWidth / probe.naturalHeight || 1.5);
    };
    probe.onerror = function () {
      if (attempt < 5) addOne(attempt + 1); // skip broken files
    };
    probe.src = source.src;
  }

  function removeOldest() {
    var old = onScreen.shift();
    if (!old) return;
    old.el.classList.remove("is-visible");
    setTimeout(function () { old.el.remove(); }, FADE);
  }

  function fill() {
    var n = howMany();
    for (var i = onScreen.length; i < n; i++) addOne();
  }

  function reset() {
    onScreen.forEach(function (p) { p.el.remove(); });
    onScreen = [];
    fill();
  }

  // Swap one photo every few seconds; pause while the tab is hidden.
  var timer = null;
  function start() {
    if (timer) return;
    timer = setInterval(function () {
      removeOldest();
      setTimeout(addOne, FADE * 0.5);
    }, SWAP_EVERY);
  }
  function stop() { clearInterval(timer); timer = null; }

  document.addEventListener("visibilitychange", function () {
    document.hidden ? stop() : start();
  });

  var resizeTimer = null;
  var lastWidth = window.innerWidth;
  window.addEventListener("resize", function () {
    if (window.innerWidth === lastWidth) return; // ignore mobile toolbar height changes
    lastWidth = window.innerWidth;
    clearTimeout(resizeTimer);
    resizeTimer = setTimeout(reset, 250);
  });

  fill();
  start();
})();
