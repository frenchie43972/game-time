# Emulation core hosting (libretro API). No UI dependencies, so it can be unit tested.
add_library(gametime_core STATIC
    AudioSink.h
    CoreRegistry.h
    CoreRegistry.cpp
    EmulationSession.h
    EmulationSession.cpp
    GlRenderer.h
    GlRenderer.cpp
    InputState.h
    LibretroCore.h
    LibretroCore.cpp
    Paths.h
    Paths.cpp
    Rewind.h
    Rewind.cpp)

target_include_directories(gametime_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/..)
target_link_libraries(gametime_core PUBLIC Qt6::Core Qt6::Gui libretro_api)
if(WIN32)
    target_link_libraries(gametime_core PRIVATE winmm) # timeBeginPeriod
endif()
