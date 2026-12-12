// Whitespace for poems and anything else. Write <gap=4/> in the HTML.
//
//   some text<gap=64/>oh<gap=256/>my    sideways: a line is 1024 wide, so 512 is half of it,
//                                       256 a quarter, 64 a sixteenth. It shrinks and grows
//                                       with the screen, so nothing scrolls sideways.
//   <gap=2>                             alone on its own line it goes downwards instead:
//                                       2 blank lines. That never changes with the screen.
//
// <gap=4/> and <gap=4> mean the same thing. Sizes are in style.css under "Gaps".
(function () {
    function size(el) {
        var m = /^gap=?([\d.]+)?$/.exec(el.localName);
        if (!m) return null;
        var n = m[1] || (el.attributes[0] && (el.attributes[0].value || el.attributes[0].name));
        n = parseFloat(n);
        return n > 0 ? n : null;
    }

    function isBreak(node) {
        return !node || (node.nodeType === 1 &&
            (node.localName === 'br' || /^(h[1-6]|p|div|section|hr)$/.test(node.localName) ||
             node.classList.contains('gap-v')));
    }

    // Nothing but spaces between the gap and the start of its line in the HTML source?
    function startsLine(node) {
        for (var p = node.previousSibling; ; p = p.previousSibling) {
            if (isBreak(p)) return true;
            if (p.nodeType === 8) continue;
            if (p.nodeType !== 3) return false;
            var tail = p.data.slice(p.data.lastIndexOf('\n') + 1);
            if (/\S/.test(tail)) return false;
            if (p.data.indexOf('\n') !== -1) return true;
        }
    }

    function endsLine(node) {
        for (var n = node.nextSibling; ; n = n.nextSibling) {
            if (isBreak(n)) return true;
            if (n.nodeType === 8) continue;
            if (n.nodeType !== 3) return false;
            var i = n.data.indexOf('\n');
            if (/\S/.test(i === -1 ? n.data : n.data.slice(0, i))) return false;
            if (i !== -1) return true;
        }
    }

    // The browser reads <gap=4/> as a tag that never closes, so it swallows whatever
    // comes after it. Swap each one for a plain spacer and put its contents back.
    var found = [];
    Array.prototype.forEach.call(document.body.getElementsByTagName('*'), function (el) {
        var n = size(el);
        if (n !== null) found.push([el, n]);
    });
    var spacers = found.map(function (pair) {
        var el = pair[0], spacer = document.createElement('span');
        spacer.style.setProperty('--n', pair[1]);
        spacer.setAttribute('aria-hidden', 'true');
        el.parentNode.insertBefore(spacer, el);
        while (el.firstChild) el.parentNode.insertBefore(el.firstChild, el);
        el.parentNode.removeChild(el);
        return spacer;
    });

    spacers.forEach(function (spacer) {
        if (!(startsLine(spacer) && endsLine(spacer))) {
            spacer.className = 'gap gap-h';
            return;
        }
        spacer.className = 'gap gap-v';
        // The gap replaces its own line: drop the spaces around it and its line ending.
        var p = spacer.previousSibling, n = spacer.nextSibling;
        if (p && p.nodeType === 3) p.data = p.data.replace(/[^\S\n]+$/, '');
        if (n && n.nodeType === 3) n.data = n.data.replace(/^[^\S\n]*\n?/, '');
    });
})();
