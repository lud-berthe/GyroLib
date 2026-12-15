# The checked-in SDL must contain GyroLib's changes, not only its source tree: a
# patch that tools/build_sdl.ps1 fails to apply still yields a working SDL3.dll.
# Drivers need real hardware, so look for a literal that only each patch adds.
# (SDL3-steam-touchpads-upstream.patch adds none.)
foreach(marker IN ITEMS
    "Right grip click"               # SDL_hidapi_steam.c.origins.patch
    "Grip Sense R"                   # SDL_hidapi_steam_triton.c.origins.patch
    "gyrolib.output.right_pad_pulse" # SDL_hidapi_steam_triton.c.origins.patch
    "gyrolib.mouse.filter")          # SDL3-window-mouse-filter.patch
    file(STRINGS "${SDL_LIBRARY}" found REGEX "${marker}" LIMIT_COUNT 1)
    if(NOT found)
        message(SEND_ERROR "${SDL_LIBRARY} lacks '${marker}': rebuild it with tools/build_sdl.ps1")
    endif()
endforeach()

# SDL3-hidapi-wine-interface-number-upstream.patch adds a wide literal, L"&MI_".
file(STRINGS "${SDL_LIBRARY}" wine_marker ENCODING UTF-16LE REGEX "&MI_" LIMIT_COUNT 1)
if(NOT wine_marker)
    message(SEND_ERROR "${SDL_LIBRARY} lacks the Wine HID interface patch. Rebuild it with tools/build_sdl.ps1")
endif()
