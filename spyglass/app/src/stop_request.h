#pragma once

namespace spyglass::app {

/// Has Ctrl+C, and closing the window or signing out where the system tells a program of it, ask the app to
/// stop, in place of ending it on the spot: it then gives the camera back. Call `watchForStop` once, before
/// the camera can be held. Returns whether the system took it.
bool watchForStop();

/// Asks the app to stop, as closing the terminal does. For any thread.
void requestStop();

/// Whether the app was asked to stop.
bool stopRequested();

}  // namespace spyglass::app
