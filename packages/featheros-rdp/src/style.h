#pragma once

#include <QColor>

// The few FeatherOS.UI tokens the loading window needs, read the way
// featheros-ui's Theme reads them (kdeglobals, featherosrc and the theme's JSON),
// so the window matches the rest of the desktop without loading QML.
struct Style {
    bool dark = true;
    bool contrast = false;
    bool reducedMotion = false;
    // Style.glassWindow, Style.borderGlass and Style.ink.
    QColor glass;
    QColor border;
    QColor ink;
    QColor accent;

    static Style read();
};
