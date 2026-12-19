# Changelog

## Unreleased (1.0.0)
- Apply to every program by default, with an Excluded programs blacklist (blank entries tolerated, core shell processes pre-excluded).
- Keep fullscreen clean: the sizing border is no longer forced back when a program drops its title bar.
- Borderless windows are off by default.
- Configurable minimum width and height, scaled per monitor.
- Remove the sizing border again when the mod is turned off.
- Also hook the ANSI window functions.
- Safer load and unload (asynchronous frame change, second release pass).
- Unit tests in `tests/`.
