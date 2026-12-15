# Altered SDL dependency for physical control metadata

The default x64 dependency is the altered `SDL3-3.4.22-gyrolib` package. It retains
SDL's zlib license (`LICENSE.txt`) and vendored HIDAPI notices; it is **not an
unmodified SDL binary**. Only this development package is retained; the original
SDL source archive is fetched and verified when reconstructing it.

Windows SDK installations using this dependency include the complete relocatable
package under `third_party/SDL3`. Requesting GyroLib's `SDL` CMake component finds
it automatically; Core-only consumers do not discover SDL. Builds that use an
external SDL development package retain that external dependency.

Rebuild with `tools/build_sdl.ps1`. That script verifies the official source
archive SHA256 `60311D7EB782BA4DB8DCF29C01C25E04071973A464A31DD96016DCDBE3EC9427`,
then applies the retained patches in order:

1. SDL's upstream [touchpad correction](https://github.com/libsdl-org/SDL/commit/74a746281f2208e07a7680560fcb7ec57565228e),
   which is missing from the stable 3.4 branch: genuine left/right finger contacts
   and coordinates on the Steam Controller 2015, through the normal SDL API.
2. Physical-origin metadata for the legacy Steam controller driver: one real
   stick; right logical axes remain available to games as pad output, but are
   identified separately from a physical stick.
3. Physical-origin metadata for the Triton driver: two sticks and its existing
   genuine stick/grip contacts, plus verified button names.

4. A Windows per-window mouse filter for the optional SDL input bridge. It runs
   before SDL mouse state/events, including buffered Raw Input, and leaves the
   host's event filter and message hook in place. The callback's property lock
   synchronizes detachment with SDL's raw-input thread. Attached windows keep SDL
   Raw Input active for cursor views too; regular SDL mouse delivery still follows
   SDL's relative-mode state. Attached windows use window-wide confinement in
   relative mode instead of SDL's one-pixel center lock, so injected mouse
   movement can be identified before any menu opens. Explicit host mouse
   rectangles are retained; detachment restores SDL's usual center-lock policy.
   The private contract is `gyrolib_mouse.h` (MIT).
5. SDL's upstream [HID interface number under Wine](https://github.com/libsdl-org/SDL/commit/2784dd35cd6628d80dc80932870b2545574e5226)
   (SDL 3.6.0, missing from the stable 3.4 branch). Wine older than 11.16 (Proton)
   reports no USB bus for HID devices, so HIDAPI left their interface number at -1
   and the Steam Controller (2026) driver rejected its wireless puck: no gyro under
   Proton. The number is now read from the device path.

The two physical-origin patches add **descriptive joystick properties**, not packet decoders
or controller configuration writes. Their helper is `gyrolib_controls.h` (MIT).
Both acquisition paths consume the same property contract. GyroLib's processing,
capability aggregation and menus contain no model-specific topology decisions.
Drivers without metadata still expose only what SDL can read; no hidden hardware
feature is invented from a controller's commercial name.

The private property prefix is `gyrolib.controls.`: `authority` is a bitmask of
physical families; `sticks` is the physical left/right mask; `left.x_axis`,
`left.y_axis`, `right.x_axis`, `right.y_axis` identify raw SDL joystick axes.
`button.N.name`, `button.N.stick_touch` and `button.N.grip_touch` describe raw
button origins. The adapter resolves them through the current SDL bindings.
`gyrolib.output.right_pad_pulse` separately describes the existing optional
output backend; it is not evidence of a sensor or input capability.

No Steam SDK or proprietary Valve binary is included. This backport and metadata
are tested on Windows x64. Linux/Proton and other transports remain unvalidated.
