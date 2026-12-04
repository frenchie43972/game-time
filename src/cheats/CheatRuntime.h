#pragma once

#include "cheats/Cheat.h"

#include <QByteArray>
#include <QList>

namespace gt {

class EmulationSession;
class LibretroCore;

// Hands the enabled cheats to the running game: codes go to the core through
// retro_cheat_reset / retro_cheat_set (one index per '+' part), and RAM writes
// are installed as the session's per-frame hook. Safe to call from the UI thread.
void applyCheats(EmulationSession &session, const QList<Cheat> &cheats);

// Copy of RETRO_MEMORY_SYSTEM_RAM; empty if the core doesn't expose it.
// Emulation thread only.
QByteArray readSystemRam(LibretroCore &core);

} // namespace gt
