// Dark is the default. Only the front page toggle writes this cookie.
if (/(?:^|; )theme=light/.test(document.cookie)) {
  document.documentElement.classList.add('light');
}
