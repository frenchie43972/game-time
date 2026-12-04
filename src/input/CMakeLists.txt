# Input bindings (keyboard + gamepad) and per-game settings. No SDL or QML here,
# so it can be unit tested; the SDL gamepad reader lives in the app.
add_library(gametime_input STATIC
    InputMap.h
    InputMap.cpp
    InputMixer.h
    InputMixer.cpp
    GameOverrides.h
    GameOverrides.cpp)

target_link_libraries(gametime_input PUBLIC gametime_core Qt6::Gui)
