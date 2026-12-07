// While the desktop shows (the taskbar's peek), windows fade out where they
// stand and fade back in place afterwards, as on Windows. KWin's own Window
// Aperture slides them off to the screen edges instead, which looks like
// they are going somewhere. Clicking the taskbar corner and Windows key + D
// minimise windows instead (the featheros_gestures effect).

"use strict";

const duration = animationTime(180);

function peeked(w) {
    return (w.normalWindow || w.dialog) && !w.desktopWindow && !w.dock;
}

function fade(w, opacity) {
    // A peek ended before its fade finished: the new fade replaces it.
    if (w.featherosPeekFade !== undefined) {
        cancel(w.featherosPeekFade);
    }
    opacity.type = Effect.Opacity;
    // Scripted effects take only Qt's named curves; OutQuint is the nearest to
    // FeatherOS's one ease out, cubic-bezier(.22, 1, .3, 1).
    opacity.curve = QEasingCurve.OutQuint;
    w.featherosPeekFade = animate({ window: w, duration: duration, animations: [opacity] });
}

effects.showingDesktopChanged.connect(showing => {
    for (const w of effects.stackingOrder) {
        if (!peeked(w)) {
            continue;
        }
        if (showing) {
            if (w.visible) {
                w.featherosPeeked = true;
                fade(w, { to: 0.0 });
            }
        } else if (w.featherosPeeked) {
            w.featherosPeeked = false;
            // Minimised during the peek, so it went to the taskbar and stays
            // there.
            if (!w.minimized) {
                fade(w, { from: 0.0 });
            }
        }
    }
});
