// SuperMedo God of War Collection PC - PC feature (no PS3 counterpart): the launcher's updater.
//
// When the launcher starts it asks GitHub for the latest release of Supermedo/gowc-pc, in the background. If that
// release is newer than this build (GOWC_VERSION), the launcher shows "Select = Update to <version>". Select
// downloads the release zip over a progress window, checks it (its size, GitHub's SHA-256 digest of it, every
// file's CRC), puts its files next to the exe and starts the new launcher.
// A file in use (this launcher) can't be overwritten but can be renamed, so every replaced file is renamed to
// <name>.old first; the next start removes the .old files. Only the files in the zip are written: gowc.ini,
// settings.ini, the saves and anything the player added (DLSS files, say) are left alone.
// Off with GOWC_NO_UPDATE=1, a line "updates=off" in gowc.ini, or when RecompLauncher started it. Development builds
// don't look unless GOWC_UPDATE_URL=<url> points at a release description to read instead of GitHub's (a test aid).
#pragma once
#include <string>

namespace gowc::updater {

const char* version();             // this build's version, like "0.1.1"
void clean_old();                  // removes the .old files an update left behind
void start_check();                // looks for a newer release in the background (once)
std::string newer_version();       // the newer release's version; empty while looking, when there is none or it failed
// downloads and installs the newer release over a progress window. On success it starts the new launcher and this
// process exits; it returns when it failed or the player cancelled (after saying why)
void install(void* owner_hwnd);

}  // namespace gowc::updater
