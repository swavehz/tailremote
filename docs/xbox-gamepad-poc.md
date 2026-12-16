# Xbox gamepad passthrough (Windows x64 PoC)

Unofficial Xbox-enabled build based on TailRemote v2.1.0 (`b553371740ef42e4b035d7133d76ef01510dd582`). It is not an official or vendor-signed TailRemote release. No code was submitted upstream.

## Build

Use the normal upstream Windows CMake/MSVC build and its pinned Mbed TLS dependency. Set `TAILREMOTE_VIGEM_SOURCE` to a separate checkout of `nefarius/ViGEmClient` at `v1.21.222.0` (`9e842ba1c3a6efbb90d9b7e9346a55b1a3d10494`). An empty value disables host gamepad support. Enable `TAILREMOTE_BUILD_TESTS` for `test_gamepad_state` and the manual `gamepad_vigem_smoke` target. The build links the ViGEm client statically; it does not include, install, or update the kernel driver. Upstream app updates are disabled in Xbox builds to prevent replacing the fork. On an existing service-managed installation, use an administrator-protected install directory, retain the original files for rollback, and use Windows Service Control Manager auto-start; do not point a LocalSystem service at a user-writable build directory.

## Test on Windows

1. Close active games and end game-streaming sessions before testing. The smoke program creates a system-visible virtual Xbox controller and briefly sends test inputs. Do not run it while a game is active. Do not force an XInput slot or disable another controller automatically.
2. With the existing driver running, execute `gamepad_vigem_smoke.exe`. It records which slots were already occupied, verifies A + D-pad Up, analog triggers, and signed stick values through `XInputGetState`, then waits for the virtual pad to disappear after the heartbeat stops.
3. To test the viewer, run the portable host instead of the original host during an agreed test window. The original and portable hosts share the normal TailRemote singleton, settings and ports, so do not launch them side by side. No service installation or autostart change is needed. Keep the original binary intact for rollback.
4. Connect the Xbox controller to the **viewer**, not the Windows host. Open the private HTTPS TailRemote URL in the foreground with `?gamepad=1` on the initial page (`&gamepad=1` if there is a query already). Click the viewer and press a controller button if the browser does not expose the device initially. Check the virtual controller in `joy.cpl` or an XInput tester before opening a game. Close the viewer and confirm the virtual pad disappears. Reopen the original TailRemote to roll back.

## Scope and behavior

One standard-mapped controller per opted-in viewer; use one viewer for testing. Button and full analog state share the low-latency mouse data channel. A numbered neutral detach is also sent over the reliable channel when possible; stale reports are dropped and a 350 ms watchdog expires active reports. No rumble, Guide button, relative mouse, multiplayer slot management, driver changes, or public exposure. ViGEmBus is retired upstream; treat this as a PoC rather than a maintained production dependency.

## Evidence

- RED: browser test import and C++ test compilation failed before the new module/header existed.
- GREEN: `node --test tests/*.test.mjs` passed 78 tests. The gamepad viewer module measured 100% line, 88.14% branch and 88.89% function coverage. The C++ packet/sequence/timeout test passed under GCC on Linux and MSVC on Windows.
- Windows x64 build succeeded using MSVC. CTest: 12/13 passed; the existing keyboard translation test failed because the Spanish keyboard layout handle (`0000040A`) did not load in that run. The isolated Windows HTTP contract fixture passed 35 tests.
- Windows XInput smoke passed for buttons, analog triggers, both stick axes and timeout cleanup. The physical browser-to-host path was also reported working by a tester using the HTTPS viewer with gamepad opt-in.
