#include "CrashHandler.h"

#include "core/Paths.h"

#include <QDir>

#include <cstdio>

#ifdef _WIN32
#  define WIN32_LEAN_AND_MEAN
#  include <windows.h>
#  include <dbghelp.h>

namespace {

wchar_t g_dumpPath[MAX_PATH] = {};

void printStack(CONTEXT context)
{
    HANDLE process = GetCurrentProcess();
    HANDLE thread = GetCurrentThread();
    SymSetOptions(SYMOPT_LOAD_LINES | SYMOPT_UNDNAME | SYMOPT_DEFERRED_LOADS);
    SymInitialize(process, nullptr, TRUE);

    STACKFRAME64 frame{};
    frame.AddrPC.Offset = context.Rip;
    frame.AddrFrame.Offset = context.Rbp;
    frame.AddrStack.Offset = context.Rsp;
    frame.AddrPC.Mode = frame.AddrFrame.Mode = frame.AddrStack.Mode = AddrModeFlat;

    alignas(SYMBOL_INFO) char symbolBuffer[sizeof(SYMBOL_INFO) + 256];
    auto *symbol = reinterpret_cast<SYMBOL_INFO *>(symbolBuffer);

    for (int i = 0; i < 48; ++i) {
        if (!StackWalk64(IMAGE_FILE_MACHINE_AMD64, process, thread, &frame, &context, nullptr,
                         SymFunctionTableAccess64, SymGetModuleBase64, nullptr)
            || frame.AddrPC.Offset == 0)
            break;

        const DWORD64 address = frame.AddrPC.Offset;
        char module[MAX_PATH] = "?";
        if (const DWORD64 base = SymGetModuleBase64(process, address)) {
            char path[MAX_PATH];
            if (GetModuleFileNameA(HMODULE(base), path, MAX_PATH)) {
                const char *name = strrchr(path, '\\');
                strncpy_s(module, name ? name + 1 : path, _TRUNCATE);
            }
        }

        ZeroMemory(symbolBuffer, sizeof(symbolBuffer));
        symbol->SizeOfStruct = sizeof(SYMBOL_INFO);
        symbol->MaxNameLen = 255;
        DWORD64 displacement = 0;
        const bool haveSymbol = SymFromAddr(process, address, &displacement, symbol);

        IMAGEHLP_LINE64 line{};
        line.SizeOfStruct = sizeof(line);
        DWORD lineDisplacement = 0;
        if (haveSymbol && SymGetLineFromAddr64(process, address, &lineDisplacement, &line))
            std::fprintf(stderr, "  #%-2d %s!%s  (%s:%lu)\n", i, module, symbol->Name, line.FileName, line.LineNumber);
        else if (haveSymbol)
            std::fprintf(stderr, "  #%-2d %s!%s+0x%llx\n", i, module, symbol->Name, displacement);
        else
            std::fprintf(stderr, "  #%-2d %s!0x%llx\n", i, module, address);
    }
    SymCleanup(process);
}

LONG WINAPI onCrash(EXCEPTION_POINTERS *info)
{
    std::fprintf(stderr, "\n*** Game Time crashed: exception 0x%08lX at %p (thread %lu)\n",
                 info->ExceptionRecord->ExceptionCode, info->ExceptionRecord->ExceptionAddress,
                 GetCurrentThreadId());
    printStack(*info->ContextRecord);

    HANDLE file = CreateFileW(g_dumpPath, GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file != INVALID_HANDLE_VALUE) {
        MINIDUMP_EXCEPTION_INFORMATION mei{GetCurrentThreadId(), info, FALSE};
        MiniDumpWriteDump(GetCurrentProcess(), GetCurrentProcessId(), file, MiniDumpWithIndirectlyReferencedMemory,
                          &mei, nullptr, nullptr);
        CloseHandle(file);
        std::fwprintf(stderr, L"Crash dump written to %ls\n", g_dumpPath);
    }
    std::fflush(stderr);
    return EXCEPTION_EXECUTE_HANDLER;
}

} // namespace

void installCrashHandler()
{
    const QString path = QDir::toNativeSeparators(gt::paths::ensureDir(gt::paths::dataRoot()) + QStringLiteral("/crash.dmp"));
    path.toWCharArray(g_dumpPath);
    g_dumpPath[qMin<qsizetype>(path.size(), MAX_PATH - 1)] = L'\0';
    SetUnhandledExceptionFilter(&onCrash);
}

#else
void installCrashHandler() {}
#endif
