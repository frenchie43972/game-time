#include "AppInfo.h"
#include "CrashHandler.h"
#include "GameController.h"
#include "GameSettingsController.h"
#include "InputController.h"
#include "LibraryController.h"
#include "core/LibretroCore.h"
#include "core/Paths.h"

#include <QCommandLineParser>
#include <QFont>
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQuickStyle>
#include <QQuickWindow>

#include <SDL3/SDL.h>

#include <cstdio>

#ifdef _WIN32
#  define WIN32_LEAN_AND_MEAN
#  include <windows.h>
#endif

namespace {

// Windowed (non-console) builds have no stdout. When run from a terminal,
// attach to it so command-line modes like --probe-core can print.
void attachParentConsole()
{
#ifdef _WIN32
    const HANDLE out = GetStdHandle(STD_OUTPUT_HANDLE);
    const bool hasStdout = out && out != INVALID_HANDLE_VALUE && GetFileType(out) != FILE_TYPE_UNKNOWN;
    if (!hasStdout && AttachConsole(ATTACH_PARENT_PROCESS)) {
        FILE *f = nullptr;
        freopen_s(&f, "CONOUT$", "w", stdout);
        freopen_s(&f, "CONOUT$", "w", stderr);
    }
#endif
}

int probeCore(const QString &path)
{
    gt::LibretroCore core;
    if (!core.load(path)) {
        std::fprintf(stderr, "error: %s\n", qPrintable(core.errorString()));
        return 1;
    }
    const gt::CoreInfo &info = core.info();
    std::printf("name:          %s\n", qPrintable(info.name));
    std::printf("version:       %s\n", qPrintable(info.version));
    std::printf("extensions:    %s\n", qPrintable(info.extensions.join(u", ")));
    std::printf("need_fullpath: %s\n", info.needFullPath ? "yes" : "no");
    std::printf("block_extract: %s\n", info.blockExtract ? "yes" : "no");
    std::printf("api_version:   %u\n", info.apiVersion);
    return 0;
}

struct SdlSession {
    SdlSession()
    {
        // Audio and gamepads only. Qt owns the window and rendering.
        if (!SDL_Init(SDL_INIT_AUDIO | SDL_INIT_GAMEPAD))
            qWarning("SDL_Init failed: %s", SDL_GetError());
    }
    ~SdlSession() { SDL_Quit(); }
};

} // namespace

int main(int argc, char *argv[])
{
    // Hardware-rendered cores (N64, PS1 HW) draw with OpenGL, so the UI uses it too.
    QQuickWindow::setGraphicsApi(QSGRendererInterface::OpenGL);

    QGuiApplication app(argc, argv);
    QGuiApplication::setOrganizationName(QStringLiteral("GameTime"));
    QGuiApplication::setApplicationName(QStringLiteral("Game Time"));
    QGuiApplication::setApplicationVersion(QStringLiteral(GAMETIME_VERSION));
    QGuiApplication::setFont(QFont(QStringLiteral("Segoe UI"), 10));

    QCommandLineParser parser;
    parser.setApplicationDescription(QStringLiteral("Game Time - retro game emulator"));
    parser.addHelpOption();
    parser.addVersionOption();
    const QCommandLineOption probeOption(
        QStringLiteral("probe-core"),
        QStringLiteral("Load a libretro core DLL, print its info, and exit."),
        QStringLiteral("dll"));
    const QCommandLineOption coreOption(
        QStringLiteral("core"),
        QStringLiteral("Use this core DLL for every game instead of picking one by file type."),
        QStringLiteral("dll"));
    const QCommandLineOption coresDirOption(
        QStringLiteral("cores-dir"),
        QStringLiteral("Look for core DLLs in this folder first."),
        QStringLiteral("dir"));
    const QCommandLineOption dataDirOption(
        QStringLiteral("data-dir"),
        QStringLiteral("Keep saves, states, and BIOS files here (default: %APPDATA%\\GameTime)."),
        QStringLiteral("dir"));
    const QCommandLineOption addFolderOption(
        QStringLiteral("add-folder"),
        QStringLiteral("Add a game folder to the library (can be given more than once)."),
        QStringLiteral("dir"));
    const QCommandLineOption manualOption(
        QStringLiteral("export-manual"),
        QStringLiteral("Save the user manual as a PDF file and exit."),
        QStringLiteral("file.pdf"));
    parser.addOptions({probeOption, coreOption, coresDirOption, dataDirOption, addFolderOption, manualOption});
    parser.addPositionalArgument(QStringLiteral("game"), QStringLiteral("Game file to start right away."), QStringLiteral("[game]"));
    parser.process(app);

    if (parser.isSet(probeOption)) {
        attachParentConsole();
        return probeCore(parser.value(probeOption));
    }
    if (parser.isSet(manualOption)) {
        attachParentConsole();
        const bool ok = AppInfo::exportManualPdf(parser.value(manualOption));
        std::fprintf(ok ? stdout : stderr, ok ? "Manual saved.\n" : "Couldn't save the manual.\n");
        return ok ? 0 : 1;
    }
    if (parser.isSet(dataDirOption))
        gt::paths::setDataRoot(parser.value(dataDirOption));
    installCrashHandler();

    SdlSession sdl;

    GameController controller(nullptr); // destroyed before SDL shuts down
    QStringList coreDirs = gt::CoreRegistry::defaultSearchDirs();
    if (parser.isSet(coresDirOption))
        coreDirs.prepend(parser.value(coresDirOption));
    controller.scanCores(coreDirs);
    if (parser.isSet(coreOption))
        controller.setCoreOverride(parser.value(coreOption));
    GameSettingsController gameSettings(&controller, nullptr); // filters, rewind, per-game overrides
    InputController input(&controller, nullptr);               // keyboard + gamepads, remapping

    LibraryController library(&controller, nullptr);
    QObject::connect(&library, &LibraryController::message, &controller,
                     [&controller](const QString &text) { controller.showToast(text, 4000); });
    library.open();
    for (const QString &folder : parser.values(addFolderOption))
        library.addFolder(folder);
    // Quitting mid-game: stop it while the library is still around to record playtime.
    QObject::connect(&app, &QCoreApplication::aboutToQuit, &controller, &GameController::closeGame);

    QQuickStyle::setStyle(QStringLiteral("Basic"));
    QQmlApplicationEngine engine;
    QObject::connect(
        &engine, &QQmlApplicationEngine::objectCreationFailed, &app,
        [] { QCoreApplication::exit(1); }, Qt::QueuedConnection);
    engine.loadFromModule("GameTime", "Main");

    if (!parser.positionalArguments().isEmpty())
        controller.openRom(parser.positionalArguments().constFirst());

    return app.exec();
}
