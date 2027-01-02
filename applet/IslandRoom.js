/* SPDX-License-Identifier: GPL-2.0-or-later */
.pragma library

// How neighbour islands share the band. Each kind of activity is its own
// island. The newest has the room until urgency settles it; every island keeps
// its first piece, and the islands then take turns, one piece each per step in
// each island's own order, the island with the room first. An island stops at
// its first piece that does not fit. Names wait until every island has the
// rest, so they are the first to go; a song's title and artist are not names.
// An island that stopped takes no names that come after the piece it stopped
// at in its order; a name it ranks before that piece still takes its turn. A
// name that can be shortened takes what room is left rather than none.
// What cannot keep even its first piece folds into a counted bubble.
//
// Where a piece sits is the island's business, not its order here: what the
// island is, then its words, then its buttons last; music keeps its controls
// in the middle.

// Most urgent first.
// What a layout moved here waits a minute to be put back, after what is
// happening now.
// Core's suggestions are the least urgent of what comes and goes: they never
// take room from what is happening now. The quick note's island stays, a door
// rather than activity, and takes its turn after them all, then Layouts',
// then Show desktop's. A terminal put away only waits, after the music.
var URGENCY = { waiting: 6, screen: 5, drive: 4, arrived: 3, transfer: 2, media: 1, terminal: 0.9, moved: 0.75, core: 0.5, note: 0.25, layouts: 0.2, newterminal: 0.18, desktop: 0.15 };

// Each island's pieces in the order they drop, the last to go first. A piece
// with `needs` rides with that piece and takes no room of its own.
var PIECES = {
    media: [
        { id: "toggle" }, { id: "title" }, { id: "art" }, { id: "skip" },
        { id: "artist", needs: "title" }, { id: "time" }, { id: "duration" },
        { id: "player", name: true }, { id: "whole", name: true },
    ],
    transfer: [
        { id: "ring" }, { id: "percent", needs: "ring" }, { id: "name", name: true },
        { id: "bytes" }, { id: "source", name: true }, { id: "cancel" },
    ],
    arrived: [
        { id: "mark" }, { id: "show" }, { id: "name", name: true }, { id: "words" },
    ],
    screen: [
        { id: "stop" }, { id: "dot" }, { id: "quiet" }, { id: "who", name: true },
    ],
    waiting: [
        { id: "icon" }, { id: "name" }, { id: "question" },
    ],
    // The way to end it stands with it at any width.
    terminal: [
        { id: "icon" }, { id: "end", withFirst: true }, { id: "name", name: true }, { id: "detail", needs: "name" },
    ],
    drive: [
        { id: "icon" }, { id: "size" }, { id: "open" }, { id: "name", name: true },
    ],
    core: [
        { id: "icon" }, { id: "name" }, { id: "never" }, { id: "detail" },
    ],
    // Put back never stands without the words that say what it puts back.
    moved: [
        { id: "back" }, { id: "name", withFirst: true }, { id: "icon" }, { id: "detail" },
    ],
    // A door island's button joins the quick note's, as one row of actions:
    // Layouts' and Show desktop's discs stand before the note's +, in the
    // order set for them.
    note: [
        { id: "dot" }, { id: "door", withFirst: true }, { id: "desktop", withFirst: true }, { id: "window" },
        { id: "pinned" },
    ],
    layouts: [
        { id: "disc" },
    ],
    newterminal: [
        { id: "disc" },
    ],
    desktop: [
        { id: "disc" },
    ],
};

function turnOrder(kinds, room) {
    return kinds.slice().sort(function (a, b) {
        if (a === room) return -1;
        if (b === room) return 1;
        return (URGENCY[b] || 0) - (URGENCY[a] || 0);
    });
}

// The pieces of `kind` that stand on their own and can show now.
function own(kind, available) {
    return (PIECES[kind] || []).filter(function (p) {
        return !p.needs && available(kind, p.id);
    });
}

// What an island keeps whatever the room: its first piece, and any piece
// that stands with it, as a door's button stands with the note's.
function firstOf(pieces) {
    var ids = [pieces[0].id];
    for (var i = 1; i < pieces.length; ++i) if (pieces[i].withFirst) ids.push(pieces[i].id);
    return ids;
}

function withRiders(kind, items, available) {
    var all = items.slice();
    (PIECES[kind] || []).forEach(function (p) {
        if (p.needs && all.indexOf(p.needs) >= 0 && available(kind, p.id)) all.push(p.id);
    });
    return all;
}

// Lays the islands out in `width`. `measure(kind, pieces)` is an island's
// whole width showing those pieces, and `available(kind, piece)` says what
// can show; `gap` separates islands and `bubble` is the fold's size.
// `shortest(kind, items, piece)`, if given, is the island's width with that
// name added at its shortest, or 0 where it cannot be shortened. Returns
// { shown: {kind: [piece ids]}, folded: [kinds], used, shortBy: {kind: pixels} },
// `shortBy` saying how much narrower than its whole a shortened name is.
function layout(kinds, room, width, measure, available, gap, bubble, shortest) {
    var order = turnOrder(kinds, room);
    var shown = []; var folded = []; var used = 0; var i, s;
    for (i = 0; i < order.length; ++i) {
        var k = order[i];
        var pieces = own(k, available);
        if (!pieces.length) continue;
        var first = firstOf(pieces);
        var cost = measure(k, first) + (shown.length ? gap : 0);
        if (used + cost <= width) { shown.push({ kind: k, items: first }); used += cost; }
        else folded.push(k);
    }
    if (folded.length) {
        while (shown.length && used + (shown.length ? gap : 0) + bubble > width) {
            var last = shown.pop();
            used -= measure(last.kind, last.items) + (shown.length ? gap : 0);
            folded.unshift(last.kind);
        }
        used += (shown.length ? gap : 0) + bubble;
    }
    var cut = {};
    var rank = function (kind, p) { return (PIECES[kind] || []).indexOf(p); };
    for (i = 0; i < shown.length; ++i) shown[i].stoppedAt = -1;
    function turns(names) {
        for (i = 0; i < shown.length; ++i) {
            s = shown[i];
            var at = s.stoppedAt;
            s.stopped = false;
            s.queue = own(s.kind, available).slice(1).filter(function (p) {
                return !p.withFirst && !!p.name === names && (at < 0 || rank(s.kind, p) < at);
            });
        }
        for (;;) {
            var any = false;
            for (i = 0; i < shown.length; ++i) {
                s = shown[i];
                if (s.stopped || !s.queue.length) continue;
                var p = s.queue.shift();
                any = true;
                var more = measure(s.kind, s.items.concat([p.id])) - measure(s.kind, s.items);
                if (used + more <= width) { s.items.push(p.id); used += more; continue; }
                var least = names && shortest ? shortest(s.kind, s.items, p.id) : 0;
                if (least > 0 && used + least - measure(s.kind, s.items) <= width) {
                    cut[s.kind] = used + more - width;
                    s.items.push(p.id);
                    used = width;
                }
                s.stopped = true;
                if (s.stoppedAt < 0) s.stoppedAt = rank(s.kind, p);
            }
            if (!any) break;
        }
    }
    turns(false);
    turns(true);
    var result = { shown: {}, folded: folded, used: used, shortBy: cut };
    for (i = 0; i < shown.length; ++i)
        result.shown[shown[i].kind] = withRiders(shown[i].kind, shown[i].items, available);
    return result;
}

// The pieces of `kind` that stand on their own, the last to go first: the
// steps a person sizes it by.
function steps(kind) {
    var standing = (PIECES[kind] || []).filter(function (p) { return !p.needs; });
    return standing.filter(function (p) { return !p.name; })
        .concat(standing.filter(function (p) { return p.name; })).map(function (p) { return p.id; });
}

// The step `by` further along those `can` show from `at`, which is one of
// them; "" past the last, for as much as there is room for.
function stepped(kind, at, by, can) {
    var all = steps(kind).filter(function (id) { return id === at || can(kind, id); });
    var next = Math.max(0, all.indexOf(at) + by);
    return next < all.length - 1 ? all[next] : "";
}

// Drops `kind`'s pieces, names first and then the last in its order, until
// what is left measures no more than `allowance`; its first piece always
// stays, and riders go with what they ride on.
function trim(kind, items, allowance, measure) {
    var pieces = PIECES[kind] || [];
    var find = function (id) { return pieces.filter(function (p) { return p.id === id; })[0] || { id: id }; };
    var kept = items.slice();
    var standing = function () { return kept.filter(function (id) { return !find(id).needs; }); };
    while (standing().length > 1 && measure(kind, kept) > allowance) {
        var drop = standing().slice(1).sort(function (a, b) {
            var pa = find(a), pb = find(b);
            if (!!pa.name !== !!pb.name) return pa.name ? -1 : 1;
            return pieces.indexOf(pb) - pieces.indexOf(pa);
        })[0];
        kept = kept.filter(function (id) { return id !== drop && find(id).needs !== drop; });
    }
    return kept;
}

// The least the band needs: each island's first piece and its shell.
function minimumWidth(kinds, measure, available, gap) {
    var total = 0; var count = 0;
    for (var i = 0; i < kinds.length; ++i) {
        var pieces = own(kinds[i], available);
        if (!pieces.length) continue;
        total += measure(kinds[i], firstOf(pieces)) + (count ? gap : 0);
        ++count;
    }
    return Math.ceil(total);
}
