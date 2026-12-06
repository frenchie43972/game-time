// romcheck: does a game start and show a picture with a given core?
//
//   romcheck <core.dll> <game file> [frames] [bios dir]
//
// Loads the game (unpacking a .zip / .7z first), runs `frames` frames (default
// 1200, about 20 s of game time) as fast as possible with no input, and prints
// one line:
//   ok|blank|loadfail <frames run> <most colors seen on a frame> <message>
// "blank" means every sampled frame was a single color. Cores that render with
// OpenGL (N64) get an offscreen context, like in the app. A crash ends the
// process, so run one game per process (scripts/check-roms.ps1 does).
//
// Cheat check: set GT_CHEAT to a code (as stored in a .cht file, parts joined
// with '+') and GT_PEEK to a hex system-RAM offset; romcheck turns the cheat on
// before running and prints "peek <offset> <32-bit value>" at the end.
// Set GT_RELOAD to also shut the core down, start the game again in the same
// process and shut down again (what leaving a game and picking another does).
#include "cheats/Cheat.h"
#include "core/GlRenderer.h"
#include "core/LibretroCore.h"
#include "library/Archive.h"

#include <QDir>
#include <QFileInfo>
#include <QGuiApplication>
#include <QSet>
#include <QTemporaryDir>

#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace {

class Frontend : public gt::CoreFrontend {
public:
    int frames = 0;
    int maxColors = 0;
    bool sampleNext = false;
    gt::GlRenderer gl;

    void videoFrame(const void *data, unsigned width, unsigned height, size_t pitch, retro_pixel_format format) override
    {
        if (!data || !sampleNext || width == 0 || height == 0)
            return;
        sampleNext = false;
        QSet<quint32> colors;
        if (data == RETRO_HW_FRAME_BUFFER_VALID) {
            const QImage frame = gl.readFrame(width, height);
            if (frame.isNull())
                return;
            for (int y = 0; y < frame.height() && colors.size() < 64; y += std::max(1, frame.height() / 48))
                for (int x = 0; x < frame.width(); x += std::max(1, frame.width() / 64))
                    colors.insert(frame.pixel(x, y) & 0xffffffu);
            maxColors = std::max(maxColors, int(colors.size()));
            return;
        }
        const auto *bytes = static_cast<const uchar *>(data);
        const unsigned step = std::max(1u, width / 64);
        for (unsigned y = 0; y < height && colors.size() < 64; y += std::max(1u, height / 48)) {
            for (unsigned x = 0; x < width; x += step) {
                quint32 c = 0;
                if (format == RETRO_PIXEL_FORMAT_XRGB8888)
                    std::memcpy(&c, bytes + y * pitch + x * 4, 4), c &= 0xffffffu;
                else {
                    quint16 c16;
                    std::memcpy(&c16, bytes + y * pitch + x * 2, 2);
                    c = c16;
                }
                colors.insert(c);
            }
        }
        maxColors = std::max(maxColors, int(colors.size()));
    }
    size_t audioBatch(const int16_t *, size_t n) override { return n; }
    void inputPoll() override {}
    int16_t inputState(unsigned, unsigned, unsigned, unsigned) override { return 0; }

    bool hwRenderSupported(const retro_hw_render_callback &request) override
    {
        return request.context_type == RETRO_HW_CONTEXT_OPENGL || request.context_type == RETRO_HW_CONTEXT_OPENGL_CORE;
    }
    bool hwCreate(const retro_hw_render_callback &request, unsigned w, unsigned h, QString *error) override
    {
        return gl.create(request, w, h, error);
    }
    void hwMakeCurrent() override { gl.makeCurrent(); }
    void hwDestroy() override { gl.destroy(); }
    uintptr_t hwFramebuffer() override { return gl.framebuffer(); }
    retro_proc_address_t hwProcAddress(const char *symbol) override { return gl.procAddress(symbol); }
    void avInfoChanged(const retro_system_av_info &av) override
    {
        if (gl.isCreated())
            gl.resize(av.geometry.max_width, av.geometry.max_height);
    }
};

} // namespace

int main(int argc, char **argv)
{
    QGuiApplication app(argc, argv);
    const QStringList args = app.arguments();
    if (args.size() < 3) {
        std::fprintf(stderr, "usage: romcheck <core.dll> <game> [frames] [bios dir]\n");
        return 2;
    }
    const int total = args.size() > 3 ? args[3].toInt() : 1200;
    QTemporaryDir saves;
    QTemporaryDir unpacked;
    const QString bios = args.size() > 4 ? args[4] : saves.path();

    QString game = args[2];
    if (gt::isArchiveExtension(QFileInfo(game).suffix().toLower())) {
        QString error;
        if (!gt::extractArchive(game, unpacked.path(), &error)) {
            std::printf("loadfail 0 0 unpack failed: %s\n", qPrintable(error));
            return 1;
        }
        game = gt::pickGameFile(unpacked.path(), gt::inspectArchive(args[2]).member); // as the app does
        if (game.isEmpty()) {
            std::printf("loadfail 0 0 no game file in the archive\n");
            return 1;
        }
    }

    Frontend frontend;
    frontend.gl.prepareSurface();
    gt::LibretroCore core;
    if (!core.load(args[1]) || !core.initialize(&frontend, bios, saves.path()) || !core.loadGame(game)) {
        std::printf("loadfail 0 0 %s\n", qPrintable(core.errorString()));
        return 1;
    }
    const QString cheat = qEnvironmentVariable("GT_CHEAT");
    if (!cheat.isEmpty()) {
        const QList<QByteArray> codes = gt::planCheats({{QStringLiteral("check"), cheat, true}}).coreCodes; // as the app does
        for (int i = 0; i < codes.size(); ++i)
            core.cheatSet(unsigned(i), true, codes[i]);
    }
    for (int i = 0; i < total; ++i) {
        frontend.sampleNext = (i % 30) == 29; // look at two frames a second
        core.run();
        ++frontend.frames;
    }
    std::printf("%s %d %d\n", frontend.maxColors > 1 ? "ok" : "blank", frontend.frames, frontend.maxColors);
    bool peekOk = false;
    if (const uint offset = qEnvironmentVariable("GT_PEEK").toUInt(&peekOk, 16); peekOk) {
        const auto *ram = static_cast<const uchar *>(core.memoryData(RETRO_MEMORY_SYSTEM_RAM));
        const size_t size = core.memorySize(RETRO_MEMORY_SYSTEM_RAM);
        if (ram && offset + 4 <= size)
            std::printf("peek %X %08X\n", offset,
                        uint(ram[offset]) | uint(ram[offset + 1]) << 8 | uint(ram[offset + 2]) << 16 | uint(ram[offset + 3]) << 24);
        else
            std::printf("peek %X unavailable\n", offset);
    }
    // Multi-disc playlists: check the core sees every disc and can change to the next.
    if (const int discs = core.discCount(); discs > 1) {
        const bool switched = core.switchDisc(1);
        for (int i = 0; i < 600; ++i) // ~10 s on the new disc
            core.run();
        std::printf("discs %d switched %s current %d\n", discs, switched ? "yes" : "no", core.currentDisc() + 1);
    }
    std::fflush(stdout);
    // Leaving a game and starting another, as the app does: shut the core down,
    // load it again in the same process, play a little, shut it down again.
    if (qEnvironmentVariableIsSet("GT_RELOAD")) {
        core.unload();
        std::printf("unload ok\n");
        std::fflush(stdout);
        if (!core.load(args[1]) || !core.initialize(&frontend, bios, saves.path()) || !core.loadGame(game)) {
            std::printf("reload failed: %s\n", qPrintable(core.errorString()));
            return 1;
        }
        frontend.maxColors = 0;
        for (int i = 0; i < 600; ++i) {
            frontend.sampleNext = (i % 30) == 29;
            core.run();
        }
        core.unload();
        std::printf("reload ok %d\n", frontend.maxColors);
        std::fflush(stdout);
    }
    // Otherwise skip shutting the core down: the result is already printed.
    std::_Exit(0);
}
