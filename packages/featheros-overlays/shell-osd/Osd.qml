// Plasma 6.3 loads the on-screen display only from the shell package, not
// from the look-and-feel package, so this stands in for the shell's own
// Osd.qml (diverted by featheros-overlays' preinst) and loads the FeatherOS one.
import QtQuick
import "file:///usr/share/plasma/look-and-feel/org.featheros.desktop/contents/osd" as FeatherOS

FeatherOS.Osd {}
