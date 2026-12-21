# Changelog

## 1.1.1
- Fix: the mod loads on Windows 7 and 8 again; the Windows 10 DPI functions are looked up when available.
- Fix: programs that rewrite their window style while creating the window no longer keep the added border after the mod is turned off.
- Fix: windows the mod cannot attach to are no longer kept in its list.
- Fix: with "Include borderless windows" on, a window gets the same border however often it writes its style, and small or overlay windows get none.
- Fix: unresponsive windows are skipped when the mod is turned on; the readme documents the remaining limits.
- Fix: hidden 1x1 helper windows are skipped, a huge minimum size setting is capped instead of ignored, and the window marker is set up before the hooks.

## 1.1.0
- The "Excluded programs" setting is gone: use the exclusion list in the mod's Advanced tab. The readme now sends anti-cheat protected programs to Windhawk's Process exclusion list.
- Readme compares the mod with similar ones.
- Fix: a program that allows windows larger than the screen keeps that maximum.
- Fix: the maximized size tolerance follows the monitor DPI, so programs that only trim the frame overhang are left alone on scaled screens.
- Drop the redundant -luser32 compiler option.
- Changing the size settings no longer reloads the mod in every program.
- Fix: hidden empty helper windows are no longer tracked, so they cannot delay turning the mod on or off.
- Turning the mod off releases the windows it tracked directly instead of walking every window on the desktop.
- Dialog boxes opened after the mod is turned on get the sizing border too, on 64-bit Windows 10 and later (window creation is hooked in win32u).

## 1.0.4
- Fix: a window the program later made resizable or fixed itself now keeps that choice when the mod is turned off.
- Fix: a small maximized size set by a program with a title bar is raised to the normal one.
- Fix: a window the mod fails to attach to no longer keeps the added border.
- Fix: "Include borderless windows" leaves overlay-style windows alone.
- Tests also run as 32-bit and cover later title bars, adopting open windows and borderless windows.

## 1.0.3
- Fix: the sizing border the mod added is removed when a program strips only the title bar to go fullscreen, or turns the window into a child window.
- Fix: turning the mod on no longer writes back an outdated window style if the program changes it at that moment.
- Fix: readme notes that a title bar added later is only picked up when the window's own thread adds it.

## 1.0.2
- Fix: a program could crash after the mod was turned off if it had moved one of its resizable windows inside another window or made it message-only; unloading now finds those windows too.
- Fix: the minimum size floor no longer raises the minimum of windows that allow smaller sizes; it only lowers larger minimums.
- Fix: unloading also blocks new tracking when Windhawk skips the before-unload step.
- Fix: readme notes that dialog boxes opened after the mod is turned on are not made resizable.
- Tests run as `windhawk.exe` so an installed copy of the mod stays out of them, and cover window release and the minimum size on real hidden windows.

## 1.0.1
- Apply to every program by default, with an Excluded programs blacklist (blank entries tolerated, core shell processes pre-excluded).
- Keep fullscreen clean: the sizing border is no longer forced back when a program drops its title bar.
- Borderless windows are off by default.
- Configurable minimum width and height, scaled per monitor.
- Remove the sizing border again when the mod is turned off.
- Also hook the ANSI window functions.
- Safer load and unload (asynchronous frame change, second release pass).
- Unit tests in `tests/`.
- Fix: windows created without an explicit title bar style (Windows adds the title bar itself) are now made resizable.
- Fix: windows that get their title bar after creation (for example a game leaving a fullscreen start) are now made resizable.
- Fix: the sizing border is no longer put back on a fullscreen window when the program changes its style again.
- Fix: a program could crash when the mod was turned off or its settings saved while one of its windows had a menu or dialog box open; unloading now waits for running calls.
- Fix: when enabled on running programs, owned windows are left alone and windows that are already resizable are not touched.
- Fix: a minimum size larger than the screen is capped to the system maximum.
