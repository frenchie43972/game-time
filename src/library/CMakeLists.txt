# Game library: systems, ROM identification, SQLite storage, box art.
add_library(gametime_library STATIC
    Archive.h
    Archive.cpp
    Bios.h
    Bios.cpp
    BoxArtCache.h
    BoxArtCache.cpp
    DatDownloader.h
    DatDownloader.cpp
    DatFile.h
    DatFile.cpp
    DiscProbe.h
    DiscProbe.cpp
    DiscSet.h
    DiscSet.cpp
    GameNames.h
    GameNames.cpp
    LibraryDb.h
    LibraryDb.cpp
    LibraryScanner.h
    LibraryScanner.cpp
    Systems.h
    Systems.cpp)

target_include_directories(gametime_library PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/..)
target_link_libraries(gametime_library PUBLIC Qt6::Core Qt6::Gui Qt6::Sql Qt6::Network)
