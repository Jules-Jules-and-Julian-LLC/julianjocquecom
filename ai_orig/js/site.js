/* Julian Jocque: the site's only script. Every page reads completely without it.
   1. YouTube facades: a thumbnail link becomes the player (youtube-nocookie.com) only when clicked.
   2. Cabinets: a demo's poster becomes the demo in a frame only when Play is pressed.
   3. Loop videos: silent loops play while on screen, unless the visitor prefers reduced motion.
   No storage, no network requests of its own, no timers, no keyboard shortcuts. */
(function () {
  'use strict';

  var reduceMotion = window.matchMedia
    ? window.matchMedia('(prefers-reduced-motion: reduce)')
    : { matches: false };

  /* 1. YouTube facades: <a class="yt__link" href="https://www.youtube.com/watch?v=ID" data-yt="ID"> */
  function videoTitle(link) {
    if (link.getAttribute('data-yt-title')) return link.getAttribute('data-yt-title');
    var label = link.querySelector('.yt__play');
    var m = label && label.textContent.match(/“(.+)”/);
    return m ? m[1] : 'Video';
  }

  document.querySelectorAll('a.yt__link[data-yt]').forEach(function (link) {
    link.addEventListener('click', function (event) {
      var id = link.getAttribute('data-yt');
      if (!/^[A-Za-z0-9_-]{6,20}$/.test(id)) return; // unexpected id: the plain link still works
      event.preventDefault();
      var frame = document.createElement('iframe');
      frame.className = 'yt__frame';
      frame.src = 'https://www.youtube-nocookie.com/embed/' + id + '?autoplay=1';
      frame.title = videoTitle(link) + ', YouTube video';
      frame.setAttribute('allow', 'autoplay; encrypted-media; picture-in-picture; fullscreen');
      frame.setAttribute('allowfullscreen', '');
      frame.setAttribute('loading', 'lazy');
      link.replaceWith(frame);
      frame.focus();
    });
  });

  /* 2. Cabinets: <section class="cabinet" data-demo="app/index.html" data-demo-title="..." [data-needs="webgpu http"]> */
  function startCabinet(cabinet, start) {
    var src = cabinet.getAttribute('data-demo');
    var frame = document.createElement('iframe');
    frame.className = 'cabinet__frame';
    frame.src = src;
    frame.title = cabinet.getAttribute('data-demo-title') || 'Demo';
    frame.setAttribute('allow', 'fullscreen; autoplay; gamepad');
    frame.addEventListener('load', function () {
      try {
        // Arrow keys and Space steer the demo; without this they would also scroll this page.
        frame.contentWindow.addEventListener('keydown', function (e) {
          var t = e.target, typing = t && (t.isContentEditable || /^(INPUT|TEXTAREA|SELECT)$/.test(t.tagName));
          if (!typing && /^(ArrowUp|ArrowDown|ArrowLeft|ArrowRight| )$/.test(e.key)) e.preventDefault();
        }, true);
        // Hand keyboard focus to the demo itself once it has loaded, unless the visitor moved on.
        if (document.activeElement === frame) frame.contentWindow.focus();
      } catch (e) { /* not same-origin: the frame keeps focus and the demo handles its own keys */ }
    });
    var poster = cabinet.querySelector('.cabinet__poster');
    if (poster) poster.replaceWith(frame);
    else cabinet.insertBefore(frame, cabinet.firstChild);

    var restart = document.createElement('button');
    restart.type = 'button';
    restart.className = 'button';
    restart.textContent = 'Restart';
    restart.addEventListener('click', function () {
      frame.src = src; // setting src again reloads the demo from the start
      frame.focus();
    });
    start.replaceWith(restart);
    frame.focus();
  }

  function noWebGPU(cabinet, start) {
    var hadFocus = document.activeElement === start;
    start.hidden = true;
    var fallback = cabinet.querySelector('.cabinet__fallback');
    if (!fallback) return;
    fallback.hidden = false;
    if (hadFocus) { fallback.tabIndex = -1; fallback.focus(); }
  }

  document.querySelectorAll('.cabinet[data-demo]').forEach(function (cabinet) {
    var start = cabinet.querySelector('.cabinet__start');
    if (!start) return;
    var needs = (cabinet.getAttribute('data-needs') || '').split(/\s+/);
    var needsGPU = needs.indexOf('webgpu') !== -1;

    if (needsGPU && !navigator.gpu) { noWebGPU(cabinet, start); return; }
    if (needs.indexOf('http') !== -1 && location.protocol === 'file:') {
      start.setAttribute('aria-disabled', 'true');
      start.removeAttribute('href');
      return;
    }
    start.addEventListener('click', function (event) {
      event.preventDefault();
      if (!needsGPU) { startCabinet(cabinet, start); return; }
      // Some browsers expose WebGPU but have no usable graphics adapter: ask only once Play is pressed.
      navigator.gpu.requestAdapter().then(function (adapter) {
        if (adapter) startCabinet(cabinet, start);
        else noWebGPU(cabinet, start);
      }, function () { noWebGPU(cabinet, start); });
    });
  });

  /* 3. Loop videos: <video class="loop" controls muted loop playsinline preload="none"> */
  var loops = document.querySelectorAll('video.loop');
  if (loops.length && 'IntersectionObserver' in window) {
    var observer = new IntersectionObserver(function (entries) {
      entries.forEach(function (entry) {
        var video = entry.target;
        if (entry.isIntersecting) {
          if (reduceMotion.matches || video.dataset.userPaused || !video.paused) return;
          video.dataset.auto = '1';
          var playing = video.play();
          if (playing && playing.catch) playing.catch(function () { delete video.dataset.auto; });
        } else if (!video.paused) {
          video.dataset.auto = '1';
          video.pause();
        }
      });
    }, { threshold: 0.5 });

    loops.forEach(function (video) {
      // Tell the script's own play/pause apart from the visitor's, so a loop the visitor paused stays paused.
      video.addEventListener('play', function () {
        if (video.dataset.auto) delete video.dataset.auto;
        else delete video.dataset.userPaused;
      });
      video.addEventListener('pause', function () {
        if (video.dataset.auto) delete video.dataset.auto;
        else video.dataset.userPaused = '1';
      });
      observer.observe(video);
    });
  }
})();
