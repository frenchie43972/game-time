#pragma once

// On a crash, prints a symbolized stack trace to stderr and writes
// %APPDATA%\GameTime\crash.dmp (open it in Visual Studio or WinDbg).
void installCrashHandler();
