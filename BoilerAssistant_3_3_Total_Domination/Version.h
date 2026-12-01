/*
 * Boiler Assistant - Version
 * Maintainer: Karl (Embedded Systems Architect)
 * License: CC BY-NC-SA 4.0
 */

#ifndef VERSION_H
#define VERSION_H

// Homesteader Controls development versions: YY.M.B (year, month, build).
// 26.12.1 is the first build of December 2026; the build number restarts at
// 1 each month. Bump it for every release: OTA compares only these three
// numbers against firmware-releases/version.txt (any suffix is ignored), and
// any year sorts above the upstream 3.x line, so the two never collide.
#define FW_VERSION "26.12.1"

// Development series, named after firewood in alphabetical order:
// ASH, BIRCH, CHERRY, ELM, HICKORY, ... with OAK kept for the first stable
// release. Shown beside the version; it does not affect update checks.
#define FW_CODENAME "ASH"

// After changing either value, run python tools/make_dashboard_gz.py
// (the dashboard's What's new card shows them).

#endif // VERSION_H
