qt_add_executable(GameTime main.cpp)

# Debug builds keep a console window for log output; other builds are windowed only.
if(NOT CMAKE_BUILD_TYPE STREQUAL "Debug")
    set_target_properties(GameTime PROPERTIES WIN32_EXECUTABLE ON)
endif()

set_source_files_properties(
    qml/Theme.qml
    qml/SystemCatalog.qml
    PROPERTIES QT_QML_SINGLETON_TYPE TRUE)

qt_add_qml_module(GameTime
    URI GameTime
    QML_FILES
        qml/Main.qml
        qml/Theme.qml
        qml/SystemCatalog.qml
        qml/TopBar.qml
        qml/Sidebar.qml
        qml/SidebarItem.qml
        qml/SectionLabel.qml
        qml/LibraryView.qml
        qml/GamePage.qml
        qml/Toast.qml
        qml/AppButton.qml
        qml/GameTile.qml
        qml/GameDetails.qml
        qml/SettingsPage.qml
        qml/CheatsPanel.qml
        qml/PictureFilter.qml
        qml/GameSettingsPanel.qml
        qml/ControlsSettings.qml
        qml/CouchView.qml
        qml/HelpPage.qml
    SOURCES
        AppInfo.h
        AppInfo.cpp
        CheatController.h
        CheatController.cpp
        CrashHandler.h
        CrashHandler.cpp
        GameController.h
        GameController.cpp
        GameListModel.h
        GameListModel.cpp
        LibraryController.h
        LibraryController.cpp
        InputController.h
        InputController.cpp
        GameSettingsController.h
        GameSettingsController.cpp
        ../input/Gamepads.h
        ../input/Gamepads.cpp
        ../video/GameView.h
        ../video/GameView.cpp
        ../audio/SdlAudioSink.h
        ../audio/SdlAudioSink.cpp)

# The user manual, shown on the Help page and saved as PDF (qrc:/gametime/MANUAL.md).
qt_add_resources(GameTime "gametime_manual"
    PREFIX "/gametime"
    BASE ../../docs
    FILES ../../docs/MANUAL.md)

# Picture filters (compiled to .qsb, loaded from qrc:/gametime/shaders/).
qt_add_shaders(GameTime "gametime_shaders"
    PREFIX "/gametime"
    FILES
        shaders/scanlines.frag
        shaders/crt.frag)

target_include_directories(GameTime PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/../video
    ${CMAKE_CURRENT_SOURCE_DIR}/../audio)

target_compile_definitions(GameTime PRIVATE GAMETIME_VERSION="${PROJECT_VERSION}")
target_link_libraries(GameTime PRIVATE
    Qt6::Quick
    Qt6::QuickControls2
    gametime_core
    gametime_library
    gametime_cheats
    gametime_input
    SDL3::SDL3-static)
if(WIN32)
    target_link_libraries(GameTime PRIVATE dbghelp)
endif()
