// Input bindings, the input mixer, and per-game overrides.
#include "core/LibretroCore.h"
#include "core/Paths.h"
#include "input/GameOverrides.h"
#include "input/InputMap.h"
#include "input/InputMixer.h"

#include <QFile>
#include <QSettings>
#include <QTemporaryDir>
#include <QTest>

#include <libretro.h>

using namespace gt;

namespace {
struct NullFrontend : CoreFrontend {
    void videoFrame(const void *, unsigned, unsigned, size_t, retro_pixel_format) override {}
    size_t audioBatch(const int16_t *, size_t n) override { return n; }
    void inputPoll() override {}
    int16_t inputState(unsigned, unsigned, unsigned, unsigned) override { return 0; }
};
} // namespace

class TestInput : public QObject {
    Q_OBJECT

private slots:
    void initTestCase()
    {
        QVERIFY(m_data.isValid());
        paths::setDataRoot(m_data.path());
    }

    void defaults()
    {
        const InputMap map;
        QCOMPARE(map.key(Action::A), int(Qt::Key_X));
        QCOMPARE(map.key(Action::SaveState), int(Qt::Key_F2));
        QCOMPARE(map.key(Action::Rewind), int(Qt::Key_Backspace));
        QCOMPARE(map.actionForKey(Qt::Key_Z), std::optional<Action>(Action::B));
        QCOMPARE(map.actionForKey(Qt::Key_Enter), std::optional<Action>(Action::Start)); // keypad Enter
        QCOMPARE(map.actionForKey(Qt::Key_Escape), std::optional<Action>(Action::Quit));
        QVERIFY(!map.actionForKey(Qt::Key_M));

        // Pad buttons and pad hotkeys are separate: RB is R in the game and fast-forward with Back held.
        QCOMPARE(map.buttonForPad(PadControl::RightShoulder), std::optional<Action>(Action::R));
        QCOMPARE(map.hotkeyForPad(PadControl::RightShoulder), std::optional<Action>(Action::FastForward));
        QCOMPARE(map.buttonForPad(PadControl::South), std::optional<Action>(Action::B));
        QVERIFY(!map.hotkeyForPad(PadControl::Back)); // the hotkey button itself is never a hotkey
    }

    void actionTable()
    {
        for (int i = 0; i < kActionCount; ++i) {
            const ActionInfo &info = actionInfo(Action(i));
            QCOMPARE(actionFromId(QString::fromLatin1(info.id)), std::optional<Action>(Action(i)));
            QCOMPARE(info.hotkey, info.joypadId < 0);
        }
        for (int i = 0; i < kPadControlCount; ++i)
            QCOMPARE(padControlFromId(QString::fromLatin1(padControlId(PadControl(i)))), PadControl(i));
        QCOMPARE(padControlFromId(u"nonsense"), PadControl::None);
    }

    void rebindingMovesKeys()
    {
        InputMap map;
        // F2 already saves states; giving it to Pause takes it away from SaveState.
        QCOMPARE(map.setKey(Action::Pause, Qt::Key_F2), std::optional<Action>(Action::SaveState));
        QCOMPARE(map.key(Action::SaveState), 0);
        QCOMPARE(map.actionForKey(Qt::Key_F2), std::optional<Action>(Action::Pause));
        QVERIFY(!map.actionForKey(Qt::Key_P)); // the old pause key is free now

        // Unused key: nothing moves.
        QCOMPARE(map.setKey(Action::A, Qt::Key_K), std::nullopt);
        QCOMPARE(map.actionForKey(Qt::Key_K), std::optional<Action>(Action::A));
        QVERIFY(!map.actionForKey(Qt::Key_X));

        // Pads: conflicts only within buttons or within hotkeys.
        QCOMPARE(map.setPadControl(Action::A, PadControl::South), std::optional<Action>(Action::B));
        QCOMPARE(map.padControl(Action::B), PadControl::None);
        QCOMPARE(map.hotkeyForPad(PadControl::South), std::optional<Action>(Action::Pause)); // untouched
        QCOMPARE(map.setPadControl(Action::SaveState, PadControl::RightShoulder), std::optional<Action>(Action::FastForward));
        QCOMPARE(map.buttonForPad(PadControl::RightShoulder), std::optional<Action>(Action::R));
    }

    void persistence()
    {
        const QString file = m_data.filePath(QStringLiteral("input.ini"));
        InputMap map;
        map.setKey(Action::Rewind, Qt::Key_R); // takes R from R2
        map.setPadControl(Action::Rewind, PadControl::LeftTrigger);
        map.setKey(Action::L3, Qt::Key_1);
        {
            QSettings s(file, QSettings::IniFormat);
            map.save(s);
        }
        InputMap loaded;
        QVERIFY(!(loaded == map));
        {
            QSettings s(file, QSettings::IniFormat);
            loaded.load(s);
        }
        QVERIFY(loaded == map);
        QCOMPARE(loaded.key(Action::R2), 0);
        QCOMPARE(loaded.padControl(Action::Rewind), PadControl::LeftTrigger);

        // An older settings file without some entries keeps the defaults for them.
        {
            QSettings s(file, QSettings::IniFormat);
            s.remove(QStringLiteral("input/key_save_state"));
        }
        QSettings s(file, QSettings::IniFormat);
        loaded.load(s);
        QCOMPARE(loaded.key(Action::SaveState), int(Qt::Key_F2));
    }

    void mixerCombinesSources()
    {
        InputMixer mixer;
        InputState state;
        mixer.setButton(InputMixer::Keyboard, 0, RETRO_DEVICE_ID_JOYPAD_A, true);
        mixer.setButton(InputMixer::FirstPad, 0, RETRO_DEVICE_ID_JOYPAD_A, true);
        mixer.setButton(InputMixer::FirstPad + 1, 1, RETRO_DEVICE_ID_JOYPAD_START, true);
        mixer.apply(state);
        QVERIFY(state.button(0, RETRO_DEVICE_ID_JOYPAD_A));
        QVERIFY(state.button(1, RETRO_DEVICE_ID_JOYPAD_START));
        QVERIFY(!state.button(0, RETRO_DEVICE_ID_JOYPAD_START));

        // Letting go of the key keeps A held: the pad still presses it.
        mixer.setButton(InputMixer::Keyboard, 0, RETRO_DEVICE_ID_JOYPAD_A, false);
        mixer.apply(state);
        QVERIFY(state.button(0, RETRO_DEVICE_ID_JOYPAD_A));

        // A pad unplugged releases everything it held.
        mixer.releaseSource(InputMixer::FirstPad);
        mixer.releaseSource(InputMixer::FirstPad + 1);
        mixer.apply(state);
        QCOMPARE(state.buttons(0), uint16_t(0));
        QCOMPARE(state.buttons(1), uint16_t(0));

        // State cleared elsewhere (new game) is put back in line on the next apply.
        mixer.setButton(InputMixer::Keyboard, 0, RETRO_DEVICE_ID_JOYPAD_B, true);
        mixer.apply(state);
        state.clear();
        mixer.apply(state);
        QVERIFY(state.button(0, RETRO_DEVICE_ID_JOYPAD_B));
    }

    void overridesResolve()
    {
        GlobalGameSettings global;
        global.scaleMode = 0;
        global.filter = 1;
        global.rewind = true;
        global.rewindSeconds = 20;

        GameOverrides none;
        const GlobalGameSettings same = resolveGameSettings(global, none);
        QCOMPARE(same.scaleMode, 0);
        QCOMPARE(same.filter, 1);
        QVERIFY(same.rewind);

        GameOverrides game;
        game.filter = 2;
        game.rewind = false;
        const GlobalGameSettings r = resolveGameSettings(global, game);
        QCOMPARE(r.filter, 2);          // overridden
        QVERIFY(!r.rewind);             // overridden
        QCOMPARE(r.scaleMode, 0);       // follows global
        QCOMPARE(r.rewindSeconds, 20);  // follows global

        game.rewindSeconds = 9999;      // clamped
        QCOMPARE(resolveGameSettings(global, game).rewindSeconds, kMaxRewindSeconds);
    }

    void overridesPersist()
    {
        const QString rom = m_data.filePath(QStringLiteral("roms/Super Game (USA).sfc"));
        const QString file = GameOverrides::fileFor(rom);
        QVERIFY(file.endsWith(QStringLiteral("/overrides/Super Game (USA).ini")));
        QVERIFY(GameOverrides::load(file).isEmpty()); // no file yet

        GameOverrides o;
        o.scaleMode = 2;
        o.rewind = false;
        o.coreOptions.insert("snes9x_overclock", "Light (8.4Mhz)");
        QVERIFY(o.save(file));
        QVERIFY(QFile::exists(file));
        QCOMPARE(GameOverrides::load(file), o);

        // Clearing everything deletes the file.
        QVERIFY(GameOverrides().save(file));
        QVERIFY(!QFile::exists(file));
    }

    void coreOptionOverridesReachTheCore()
    {
        LibretroCore core;
        NullFrontend frontend;
        QVERIFY2(core.load(QStringLiteral(DUMMY_CORE_PATH)), qPrintable(core.errorString()));
        core.setVariableOverrides({{"dummy_speed", "fast"}, {"unknown_key", "x"}});
        QVERIFY(core.initialize(&frontend, m_data.path(), m_data.path()));
        const QString rom = m_data.filePath(QStringLiteral("game.nes"));
        QFile f(rom);
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write("NES\x1a");
        f.close();
        QVERIFY(core.loadGame(rom));

        QCOMPARE(core.variable("dummy_speed"), QByteArray("fast")); // override instead of the default
        const QList<CoreOption> options = core.options();
        QCOMPARE(options.size(), 1);
        QCOMPARE(options[0].description, QStringLiteral("Speed"));
        QCOMPARE(options[0].values, (QList<QByteArray>{"normal", "fast"}));
        QCOMPARE(options[0].value, QByteArray("fast"));

        QVERIFY(core.setVariable("dummy_speed", "normal"));
        QVERIFY(!core.setVariable("dummy_speed", "warp"));   // not one of its values
        QVERIFY(!core.setVariable("missing", "normal"));
        QCOMPARE(core.variable("dummy_speed"), QByteArray("normal"));
    }

private:
    QTemporaryDir m_data;
};

QTEST_GUILESS_MAIN(TestInput)
#include "tst_input.moc"
