# Cheats: code lists, .cht import, per-game storage, memory search. No UI.
add_library(gametime_cheats STATIC
    Cheat.h
    Cheat.cpp
    CheatLibrary.h
    CheatLibrary.cpp
    CheatRuntime.h
    CheatRuntime.cpp
    CheatStore.h
    CheatStore.cpp
    ChtFile.h
    ChtFile.cpp
    MemorySearch.h
    MemorySearch.cpp)

target_include_directories(gametime_cheats PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/..)
target_link_libraries(gametime_cheats PUBLIC Qt6::Core gametime_core)
