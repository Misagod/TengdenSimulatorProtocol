#include <windows.h>

#include <cstdio>
#include <cstdlib>
#include <string>

int main(int argc, char* argv[])
{
    if (argc > 2 && std::string(argv[1]) == "spawn-child")
    {
        wchar_t executable[MAX_PATH]{};
        if (!GetModuleFileNameW(nullptr, executable, MAX_PATH))
            return 2;
        std::wstring commandLine
            = std::wstring(L"\"") + executable + L"\" 30000";
        STARTUPINFOW startup{};
        startup.cb = sizeof(startup);
        PROCESS_INFORMATION process{};
        if (!CreateProcessW(executable,
                            commandLine.data(),
                            nullptr,
                            nullptr,
                            FALSE,
                            0,
                            nullptr,
                            nullptr,
                            &startup,
                            &process))
            return 3;
        CloseHandle(process.hThread);
        std::FILE* output = nullptr;
        if (fopen_s(&output, argv[2], "wb") != 0)
        {
            TerminateProcess(process.hProcess, 4);
            CloseHandle(process.hProcess);
            return 4;
        }
        std::fprintf(output, "%lu", process.dwProcessId);
        std::fclose(output);
        CloseHandle(process.hProcess);
        return 0;
    }
    const auto delay = argc > 1 ? std::strtoul(argv[1], nullptr, 10) : 30000;
    Sleep(DWORD(delay));
    return 0;
}
