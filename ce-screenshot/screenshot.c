#include "capture_api.h"

#define BMP_HEADER_SIZE 54

static BOOL make_output_path(const wchar_t *destination, wchar_t path[MAX_PATH]) {
    size_t length = wcslen(destination);
    DWORD attributes;
    SYSTEMTIME time;
    const wchar_t *separator;
    int count;

    if (length == 0 || length >= MAX_PATH) return FALSE;
    attributes = GetFileAttributesW(destination);
    separator = destination[length - 1] == L'\\' ? L"" : L"\\";
    if (*separator && (attributes == INVALID_FILE_ATTRIBUTES ||
                       !(attributes & FILE_ATTRIBUTE_DIRECTORY))) {
        wcscpy(path, destination);
        return TRUE;
    }

    GetLocalTime(&time);
    count = _snwprintf(path, MAX_PATH, L"%ls%lsscreenshot-%04u%02u%02u-%02u%02u%02u-%03u-%08lx.bmp",
        destination, separator, time.wYear, time.wMonth, time.wDay,
        time.wHour, time.wMinute, time.wSecond, time.wMilliseconds,
        GetCurrentProcessId());
    return count >= 0 && count < MAX_PATH;
}

static BOOL capture_bmp(CaptureInfo *info) {
    DWORD owner = verified_owner();
    DWORD frame[3] = {0, 0, 0};
    HMODULE graphics;
    FARPROC functions[sizeof(fingerprints) / sizeof(fingerprints[0])];
    FrameCtor ctor;
    FrameDtor dtor;
    FrameCapture capture;
    size_t i;
    BOOL captured = FALSE;

    if (!owner || !verify_code(owner)) {
        fputs("screenshot: incompatible or unavailable HMI GraphicsLib.dll\n", stderr);
        return FALSE;
    }
    graphics = LoadLibraryW(L"\\Windows\\GraphicsLib.dll");
    if (!graphics) {
        fprintf(stderr, "screenshot: cannot load GraphicsLib.dll (error %lu)\n", GetLastError());
        return FALSE;
    }
    for (i = 0; i < sizeof(functions) / sizeof(functions[0]); ++i) {
        functions[i] = GetProcAddressW(graphics, fingerprints[i].name);
        if ((DWORD)functions[i] != fingerprints[i].address) {
            fprintf(stderr, "screenshot: unexpected GraphicsLib export %S\n", fingerprints[i].name);
            goto unload;
        }
    }
    if (!verify_code(GetCurrentProcessId())) {
        fputs("screenshot: incompatible locally loaded GraphicsLib.dll\n", stderr);
        goto unload;
    }

    ctor = (FrameCtor)functions[0];
    dtor = (FrameDtor)functions[1];
    capture = (FrameCapture)functions[2];
    ctor(frame);
    if (frame[1] && frame[2] == 0) {
        /* Capture acquires its own composition locks. Open() separately locks the primary surface. */
        captured = capture(frame, info) == 1;
        if (!captured) fputs("screenshot: native capture failed\n", stderr);
    } else {
        fputs("screenshot: unexpected native frame layout\n", stderr);
    }
    dtor(frame);

unload:
    FreeLibrary(graphics);
    return captured;
}

static DWORD read32(const BYTE *p) {
    return (DWORD)p[0] | ((DWORD)p[1] << 8) | ((DWORD)p[2] << 16) | ((DWORD)p[3] << 24);
}

static BOOL validate_bmp(const CaptureInfo *info, DWORD *width, DWORD *height) {
    const BYTE *bmp = info->buffer;
    DWORD stride, pixels;

    if (info->written < BMP_HEADER_SIZE || info->written > CAPACITY ||
        bmp[0] != 'B' || bmp[1] != 'M' || read32(bmp + 2) != info->written ||
        read32(bmp + 10) != BMP_HEADER_SIZE || read32(bmp + 14) != 40 ||
        bmp[26] != 1 || bmp[27] != 0 || bmp[28] != 24 || bmp[29] != 0 ||
        read32(bmp + 30) != BI_RGB) {
        return FALSE;
    }
    *width = read32(bmp + 18);
    *height = read32(bmp + 22);
    if (*width == 0 || *height == 0 || *width > 2048 || *height > 2048) return FALSE;

    stride = (*width * 3 + 3) & ~3UL;
    pixels = stride * *height;
    return pixels == info->written - BMP_HEADER_SIZE && pixels == read32(bmp + 34);
}

static BOOL save_bmp(const wchar_t *path, const CaptureInfo *info) {
    DWORD error = ERROR_SUCCESS;
    DWORD written = 0;
    HANDLE file = CreateFileW(path, GENERIC_WRITE, 0, NULL, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, NULL);

    if (file == INVALID_HANDLE_VALUE) {
        fprintf(stderr, "screenshot: cannot create %S (error %lu)\n", path, GetLastError());
        return FALSE;
    }
    if (!WriteFile(file, info->buffer, info->written, &written, NULL)) {
        error = GetLastError();
    } else if (written != info->written) {
        error = ERROR_WRITE_FAULT;
    }
    if (!CloseHandle(file) && error == ERROR_SUCCESS) error = GetLastError();
    if (error == ERROR_SUCCESS) return TRUE;

    fprintf(stderr, "screenshot: cannot finish writing %S (error %lu)\n", path, error);
    if (!DeleteFileW(path)) {
        fprintf(stderr, "screenshot: cannot remove incomplete file %S (error %lu)\n", path, GetLastError());
    }
    return FALSE;
}

int wmain(int argc, wchar_t **argv) {
    wchar_t path[MAX_PATH];
    CaptureInfo info = {MAIN_LAYERS, NULL, CAPACITY, 0};
    DWORD width, height;
    int result = 1;

    if (argc > 2 || (argc == 2 && (!wcscmp(argv[1], L"--help") || !wcscmp(argv[1], L"/?")))) {
        puts("Usage: screenshot.exe [output-file-or-directory]");
        puts("Default: a timestamped BMP in \\HDD8\\");
        return argc > 2 ? 2 : 0;
    }
    if (!make_output_path(argc == 2 ? argv[1] : L"\\HDD8\\", path)) {
        fputs("screenshot: output path is empty or too long\n", stderr);
        return 2;
    }

    info.buffer = (BYTE *)malloc(CAPACITY);
    if (!info.buffer) {
        fputs("screenshot: cannot allocate capture buffer\n", stderr);
        return 1;
    }
    if (capture_bmp(&info)) {
        if (!validate_bmp(&info, &width, &height)) {
            fputs("screenshot: GraphicsLib returned an invalid BMP\n", stderr);
        } else if (save_bmp(path, &info)) {
            printf("Saved %lux%lu BMP to %S\n", width, height, path);
            result = 0;
        }
    }
    free(info.buffer);
    return result;
}
