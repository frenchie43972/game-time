# Developer tools (not shipped).

# romcheck: loads one game with a core, runs it headless, reports whether it shows a picture.
qt_add_executable(romcheck romcheck/romcheck.cpp)
target_link_libraries(romcheck PRIVATE gametime_core gametime_library gametime_cheats)

# cheatcoverage: how many games in a library get cheats from the cheat library.
qt_add_executable(cheatcoverage cheatcoverage/cheatcoverage.cpp)
target_link_libraries(cheatcoverage PRIVATE gametime_cheats gametime_library Qt6::Sql)
