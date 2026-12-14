// Tries the map on the RUNNING game without installing anything: it opens the game for reading only, surveys the site
// with the mod's own survey.cpp, and serves web\index.html on port 8791. Machines and the plan are not served here:
// preview.py puts those in front, from the installed mod.    preview.exe <pid> <site pointer, hex>
#include "../../src/web.h"
#include <windows.h>
#include <cstdio>
#include <cstdlib>
int main(int n, char** a) {
    if (n < 3) return 1;
    HANDLE p = OpenProcess(PROCESS_VM_READ | PROCESS_QUERY_INFORMATION | SYNCHRONIZE, FALSE, (DWORD)atoi(a[1])); if (!p) { printf("cannot open the game\n"); return 1; }
    auto say = [](const char* s) { printf("%s\n", s); fflush(stdout); };
    fb::Survey s; s.Start(p, say); s.SetSite((uintptr_t)strtoull(a[2], nullptr, 16));
    fb::Board b; fb::WebConfig c; c.port = 8791; c.log = say; c.survey = &s; fb::WebServer w; if (!w.Start(&b, c)) return 1;
    while (WaitForSingleObject(p, 1000) == WAIT_TIMEOUT) {}
}
