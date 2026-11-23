# Package descriptor for deki-engine auto-discovery
set(PACKAGE_DISPLAY_NAME "SDL3")
set(PACKAGE_PREFIX "DekiSDL3")
set(PACKAGE_UPPER "SDL3")
set(PACKAGE_TARGET "deki-sdl3")
set(PACKAGE_FILE_PREFIX "SDL3")
set(PACKAGE_SOURCES
    SDL3DisplaySetup.cpp
    SDL3InputSetup.cpp
    SDL3Display.cpp
    SDL3GLDisplay.cpp
    SDL3Input.cpp
    SDL3Gamepad.cpp
    SDL3Audio.cpp
    SDL3AudioSetup.cpp
    SDL3SampleOutput.cpp
)
set(PACKAGE_ENTRY SDL3Package.cpp)
# deki-audio links only when the project has it: see the audio feature.
set(PACKAGE_LINK_DEPS deki-input deki-audio)
