/* OEM capture ABI from sensus-vnc commit 26cf059, tools/capture_once.c. */
#ifndef SENSUS_CAPTURE_API_H
#define SENSUS_CAPTURE_API_H
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <tlhelp32.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

#define GRAPHICS_BASE 0x423c0000UL
#define GRAPHICS_SIZE 0x0011e000UL
#define CAPACITY (8UL * 1024 * 1024)
/* Main-screen primary layers, native video, and the native GDI layer category.
 * Excludes the separate second-screen selection bit. No GDI API is called. */
#define MAIN_LAYERS 0x001100ffUL

typedef void (*FrameCtor)(void *self);
typedef void (*FrameDtor)(void *self);
typedef struct CaptureInfo {
    DWORD layers;
    BYTE *buffer;
    DWORD capacity;
    DWORD written;
} CaptureInfo;
typedef int (*FrameCapture)(void *self, CaptureInfo *info);

typedef struct Fingerprint {
    const wchar_t *name;
    DWORD address;
    DWORD fnv;
} Fingerprint;

static const Fingerprint fingerprints[] = {
    {L"??0NGraphicFrame@@QAA@XZ", 0x42410e08UL, 0xcee78d6fUL},
    {L"??1NGraphicFrame@@UAA@XZ", 0x4241218cUL, 0x41c6de96UL},
    {L"?Capture@NGraphicFrame@@QAAHPAUNGL_CAPTURE_INFO@@@Z", 0x424121a8UL, 0x5399775dUL},
    {L"?Capture@NGraphicFrame@@AAAHAAVNOffscreenSurface@@K@Z", 0x42411ea8UL, 0x2b811a88UL},
    {L"?CaptureVideoSurface@NProcWindowCanvas@@IAAHKKHK@Z", 0x4241db90UL, 0xa25f068eUL}
};

static const wchar_t *leaf(const wchar_t *name) {
    const wchar_t *last = wcsrchr(name, L'\\');
    return last ? last + 1 : name;
}

static DWORD verified_owner(void) {
    HANDLE snapshot;
    PROCESSENTRY32 process;
    MODULEENTRY32 module;
    DWORD owner = 0;
    int count = 0;
    snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS | TH32CS_SNAPNOHEAPS, 0);
    if (snapshot == INVALID_HANDLE_VALUE) return 0;
    memset(&process, 0, sizeof(process));
    process.dwSize = sizeof(process);
    if (Process32First(snapshot, &process)) do {
        if (!_wcsicmp(leaf(process.szExeFile), L"HMIManager.exe")) {
            owner = process.th32ProcessID;
            ++count;
        }
    } while (Process32Next(snapshot, &process));
    CloseToolhelp32Snapshot(snapshot);
    if (count != 1) return 0;
    snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE | TH32CS_SNAPNOHEAPS, owner);
    if (snapshot == INVALID_HANDLE_VALUE) return 0;
    count = 0;
    memset(&module, 0, sizeof(module));
    module.dwSize = sizeof(module);
    if (Module32First(snapshot, &module)) do {
        if (!_wcsicmp(leaf(module.szExePath), L"GraphicsLib.dll") &&
            (DWORD)module.modBaseAddr == GRAPHICS_BASE && module.modBaseSize == GRAPHICS_SIZE)
            ++count;
    } while (Module32Next(snapshot, &module));
    CloseToolhelp32Snapshot(snapshot);
    return count == 1 ? owner : 0;
}

static int verify_code(DWORD owner) {
    BYTE code[64];
    DWORD i, j, got, hash;
    for (i = 0; i < sizeof(fingerprints) / sizeof(fingerprints[0]); ++i) {
        got = 0;
        if (!Toolhelp32ReadProcessMemory(owner, (LPCVOID)fingerprints[i].address,
                code, sizeof(code), &got) || got != sizeof(code)) return 0;
        hash = 2166136261UL;
        for (j = 0; j < sizeof(code); ++j) hash = (hash ^ code[j]) * 16777619UL;
        if (hash != fingerprints[i].fnv) {
            printf("CAPTURE_ABI compatible=0 address=%08lx fnv=%08lx\n",
                fingerprints[i].address, hash);
            return 0;
        }
    }
    return 1;
}

#endif
