#include "cheats/CheatRuntime.h"

#include "core/EmulationSession.h"
#include "core/LibretroCore.h"

namespace gt {

void applyCheats(EmulationSession &session, const QList<Cheat> &cheats)
{
    const CheatPlan plan = planCheats(cheats);
    session.runOnCore([codes = plan.coreCodes](LibretroCore &core) {
        core.cheatReset();
        for (int i = 0; i < codes.size(); ++i)
            core.cheatSet(unsigned(i), true, codes[i]);
    });

    if (plan.ramWrites.isEmpty()) {
        session.setFrameHook(nullptr);
        return;
    }
    session.setFrameHook([writes = plan.ramWrites](LibretroCore &core) {
        applyRamWrites(writes, static_cast<uint8_t *>(core.memoryData(RETRO_MEMORY_SYSTEM_RAM)),
                       core.memorySize(RETRO_MEMORY_SYSTEM_RAM));
    });
}

QByteArray readSystemRam(LibretroCore &core)
{
    const auto *data = static_cast<const char *>(core.memoryData(RETRO_MEMORY_SYSTEM_RAM));
    const size_t size = core.memorySize(RETRO_MEMORY_SYSTEM_RAM);
    return data && size > 0 ? QByteArray(data, qsizetype(size)) : QByteArray();
}

} // namespace gt
