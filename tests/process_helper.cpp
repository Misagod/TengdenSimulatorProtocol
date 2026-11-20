#include <windows.h>
#include <cstdlib>

int main(int argc, char* argv[])
{
    const auto delay = argc > 1 ? std::strtoul(argv[1], nullptr, 10) : 30000;
    Sleep(DWORD(delay));
    return 0;
}
