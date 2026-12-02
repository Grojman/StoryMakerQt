#pragma once

class QWidget;

// The "About StoryMaker" window: app icon, version, the third-party
// components the app is built on and their licenses (Qt and QuaZip are
// LGPL, which requires saying so to whoever receives the app), and where
// the app keeps its own files on this computer (logs, backups) -- what a
// writer needs to find when reporting a problem.
namespace AboutDialog {

void show(QWidget *parent);

}
