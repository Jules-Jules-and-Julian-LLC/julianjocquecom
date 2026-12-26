// Videos on the Projects and Research pages show a picture first and only load YouTube when clicked.
// Markup: <a class="facade" href="the youtube link" data-yt="VIDEO ID" data-title="TITLE"><img ...><span class="play">▶ play</span></a>
(function () {
  if (location.protocol === 'file:') return; /* opened from disk: the link just opens YouTube */
  document.addEventListener('click', function (e) {
    var a = e.target.closest ? e.target.closest('a.facade[data-yt]') : null;
    if (!a || e.button !== 0 || e.ctrlKey || e.metaKey || e.shiftKey) return;
    e.preventDefault();
    var f = document.createElement('iframe');
    f.className = 'yt';
    f.src = 'https://www.youtube-nocookie.com/embed/' + encodeURIComponent(a.getAttribute('data-yt')) + '?autoplay=1';
    f.title = a.getAttribute('data-title') || 'YouTube video';
    f.allow = 'autoplay; encrypted-media; picture-in-picture; fullscreen';
    f.setAttribute('allowfullscreen', '');
    a.replaceWith(f);
    f.focus();
  });
})();
