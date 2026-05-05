/*
 * Windows CE ARM console PoC for starting the stock DiPO CarPlay stack and
 * capturing H264 screen access units from DipoClient.dll.
 *
 * Confirmed Binary Ninja evidence used here:
 * - DiPOAdapterInitialize(platform, callbacks, context, out_handle, log_level)
 *   patches callback slots +0x10/+0x34/+0x38/+0x3c, then calls dipo_initialize.
 * - dipo_initialize copies 0x44 bytes of callbacks and stores the copy at
 *   DipoClientHandle + 0x40.
 * - ScreenStream_ProcessH264Frame calls copied callback slot +0x10 as:
 *   cb(handle, context, data, length, pts_low, pts_high).
 */

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdio.h>
#include <stdarg.h>
#include <string.h>
#include <wchar.h>

#ifndef ARRAYSIZE
#define ARRAYSIZE(a) (sizeof(a) / sizeof((a)[0]))
#endif

#define POC_TIMEOUT_MS       120000UL
#define POC_SUCCESS_FRAMES   3
#define MAX_FRAME_BYTES      (2UL * 1024UL * 1024UL)
#define MIN_SAVED_FRAME_BYTES 4096UL
#define DEFAULT_DISPLAY_WIDTH 748UL
#define DEFAULT_DISPLAY_HEIGHT 480UL
#define DEFAULT_DISPLAY_PHYSICAL_WIDTH 134UL
#define DEFAULT_DISPLAY_PHYSICAL_HEIGHT 86UL

typedef unsigned char u8;
typedef unsigned long u32;

typedef int (*DiPOAdapterInitializeFn)(void *platform, void *callbacks,
                                       void *context, void **out_handle,
                                       u32 log_level);
typedef int (*DiPOAdapterTerminateFn)(void **handle);
typedef int (*DiPOAdapterStream3Fn)(void *handle, void *context, u32 state);
typedef int (*DiPOAdapterStream5Fn)(void *handle, void *context, u32 state,
                                    void *arg3, void *arg4);
typedef int (*DipoHmiNotifyFn)(void *handle, u32 event);
typedef int (*DipoForceKeyframeFn)(void *handle);
typedef int (*DipoUpdateInfoFn)(void *handle, const char *device_name,
                                void *app_states, u32 app_state_count,
                                void *resources, u32 resource_count,
                                const char *oem_icon_label,
                                const char **bluetooth_ids, u32 bluetooth_id_count,
                                u32 limited_ui, u32 night_mode);
typedef int (*DipoChangeModesFn)(void *handle, void *app_states, u32 app_state_count,
                                 void *resources, u32 resource_count,
                                 const char *reason);
typedef int (*DipoRegisterHidFn)(void *handle, const char *name, const char *uuid,
                                 const char *display_uuid, const void *descriptor,
                                 u32 descriptor_len, u32 product_id, u32 vendor_id,
                                 u32 country_code, u32 sample_rate);
typedef int (*DipoNoArgFn)(void);
typedef int (*DipoInitializeFn)(void *platform, void *callbacks, void *context, void **out_handle);
typedef int (*DipoUninitializeFn)(void *handle);
typedef int (*IpiSubscribeIPNetworkStatusFn)(void);
typedef int (*IpiSetUpServiceFn)(long service_kind, unsigned short *service_id,
                                 void *adapter_name, void *setup_info);
typedef int (*IpiRequestStartUpCarPlayFn)(void);
typedef void *(*IpiExternalCtorFn)(void *self, int app_id, int buffer_size);
typedef void (*IpiExternalVoidFn)(void *self);
typedef void (*IpiExternalRegisterFn)(void *self, void *object);
typedef void (*IpiExternalStartMsgWaitFn)(void *self, const WCHAR *thread_name);
typedef void *(*IpiExtIfCtorFn)(void *self);
typedef void *(*IpiCommunicatorGetInstanceFn)(void);
typedef void *(*NStringCtorAnsiFn)(void *self, const char *text);
typedef void (*NStringDtorFn)(void *self);
typedef unsigned long (*GetAdaptersInfoFn)(void *adapter_info, unsigned long *out_buf_len);

typedef int (*DipoH264Callback)(void *handle, void *context, const u8 *data,
                                u32 length, u32 pts_low, u32 pts_high);

typedef struct DipoClientHandlePatchView {
    u8 reserved_00[0x40];
    void *callbacks_copy;
} DipoClientHandlePatchView;

typedef struct DipoCallbackTablePatchView {
    u8 reserved_00[0x10];
    DipoH264Callback h264_cb;
} DipoCallbackTablePatchView;

typedef struct DipoCallbacks {
    void *slot[17]; /* 0x44 bytes */
} DipoCallbacks;

typedef struct AdapterPlatformInfo {
    u32 word[0x2d]; /* 0xb4 bytes, same size initialized by DiPO.exe */
} AdapterPlatformInfo;

typedef struct FrameStats {
    u32 nal_count;
    u32 first_nal_type;
    u32 last_nal_type;
    u32 have_sps;
    u32 have_pps;
    u32 have_idr;
    u32 have_slice;
    u32 zero_count;
    u32 ff_count;
    u32 transitions;
    u32 min_byte;
    u32 max_byte;
    u32 valid_avcc;
} FrameStats;

typedef struct IpAddressString {
    char string[16];
} IpAddressString;

typedef struct IpAddrString {
    struct IpAddrString *next;
    IpAddressString ip_address;
    IpAddressString ip_mask;
    unsigned long context;
} IpAddrString;

typedef struct IpAdapterInfo {
    struct IpAdapterInfo *next;
    unsigned long combo_index;
    char adapter_name[260];
    char description[132];
    unsigned int address_length;
    unsigned char address[8];
    unsigned long index;
    unsigned int type;
    unsigned int dhcp_enabled;
    IpAddrString *current_ip_address;
    IpAddrString ip_address_list;
    IpAddrString gateway_list;
    IpAddrString dhcp_server;
    int have_wins;
    IpAddrString primary_wins_server;
    IpAddrString secondary_wins_server;
    long lease_obtained;
    long lease_expires;
} IpAdapterInfo;

static HANDLE g_log_file = INVALID_HANDLE_VALUE;
static HANDLE g_h264_stream_file = INVALID_HANDLE_VALUE;
static HMODULE g_adapter_dll;
static HMODULE g_client_dll;
static HMODULE g_nstandard_dll;
static HMODULE g_ndevice_dll;
static HMODULE g_ipilib_dll;
static void *g_dipo_handle;
static DipoH264Callback g_original_h264_cb;
static volatile LONG g_saved_frames;
static volatile LONG g_h264_callbacks;
static volatile LONG g_exiting;
static volatile LONG g_connect_timeout;
static DWORD g_start_tick;
static int g_capture_only_ui_stream;

static DiPOAdapterTerminateFn g_adapter_terminate;
static DiPOAdapterStream3Fn g_adapter_ui_stream;
static DiPOAdapterStream5Fn g_adapter_audio_input;
static DiPOAdapterStream5Fn g_adapter_audio_output;
static DipoHmiNotifyFn g_dipo_hmi_notify;
static DipoForceKeyframeFn g_dipo_force_keyframe;
static DipoUpdateInfoFn g_dipo_update_info;
static DipoChangeModesFn g_dipo_change_modes;
static DipoRegisterHidFn g_dipo_register_hid;
static IpiSubscribeIPNetworkStatusFn g_ipi_subscribe_ip_network_status;
static IpiSetUpServiceFn g_ipi_setup_service;
static IpiRequestStartUpCarPlayFn g_ipi_request_startup_carplay;
static IpiExternalCtorFn g_ipi_external_ctor;
static IpiExternalVoidFn g_ipi_external_initialize;
static IpiExternalRegisterFn g_ipi_external_register_proxy;
static IpiExternalRegisterFn g_ipi_external_register_msg_parser;
static IpiExternalStartMsgWaitFn g_ipi_external_start_msg_wait;
static IpiExtIfCtorFn g_ipi_unknown_extif_ctor;
static IpiExtIfCtorFn g_ipi_dipo_extif_ctor;
static IpiCommunicatorGetInstanceFn g_ipi_communicator_get_instance;
static NStringCtorAnsiFn g_nstring_ctor_ansi;
static NStringDtorFn g_nstring_dtor;

typedef void (*NAppInstanceSetHandleFn)(HINSTANCE instance);
typedef void *(*VoidCtorFn)(void *self);
typedef void (*VoidMethodFn)(void *self);
typedef int (*AtcInitializeFn)(void *self);
typedef void (*SetPlatformInfoFn)(void *impl, void *adapter_platform, void *client_platform);

static u8 g_ndevice_initializer[0x100];
static u8 g_ipi_dipo_endpoint[0x2c0];

static const char g_device_id[] = "bc:75:36:3d:95:92";
static const char g_device_name[] = "CarPlay";
static const char g_device_model[] = "Volvo V60";
static const char g_manufacturer[] = "Volvo Car Corporation";
static const char g_os_info[] = "Windows CE version 7.00";
static const char g_mac_address[] = "00:26:92:FF:2D:04";
static const char g_display_uuid[] = "bc:75:36:3d:95:92";
static const char g_firmware[] = "9.54.02";
static const char g_hardware[] = "1.0.00";
static const char g_oem_icon_label[] = "CarPlay";
static const char *g_bluetooth_ids[1] = { g_device_id };

static u32 g_display_width = DEFAULT_DISPLAY_WIDTH;
static u32 g_display_height = DEFAULT_DISPLAY_HEIGHT;
static u32 g_display_physical_width = DEFAULT_DISPLAY_PHYSICAL_WIDTH;
static u32 g_display_physical_height = DEFAULT_DISPLAY_PHYSICAL_HEIGHT;
static u32 g_audio_formats[96];
static u32 g_audio_latencies[96];
static u32 g_resource_table[16];
static u32 g_app_state_table[16];

static void log_line(const char *fmt, ...);

static int command_line_has_flag(const WCHAR *flag)
{
    const WCHAR *cmd = GetCommandLineW();

    if (cmd == NULL || flag == NULL) {
        return 0;
    }
    return wcsstr(cmd, flag) != NULL;
}

static int parse_decimal_u32(const WCHAR *p, u32 *out)
{
    u32 value = 0;
    int digits = 0;

    if (p == NULL || out == NULL) {
        return 0;
    }

    while (*p == L' ' || *p == L'\t' || *p == L'=' || *p == L':') {
        p++;
    }

    while (*p >= L'0' && *p <= L'9') {
        u32 digit = (u32)(*p - L'0');
        if (value > 0xffffffffUL / 10UL) {
            return 0;
        }
        value = value * 10UL + digit;
        digits++;
        p++;
    }

    if (digits == 0) {
        return 0;
    }

    *out = value;
    return 1;
}

static int command_line_get_u32_optional(const WCHAR *flag, u32 *out)
{
    const WCHAR *cmd = GetCommandLineW();
    size_t flag_len;
    const WCHAR *p;

    if (cmd == NULL || flag == NULL || out == NULL) {
        return 0;
    }

    flag_len = wcslen(flag);
    p = cmd;
    while ((p = wcsstr(p, flag)) != NULL) {
        WCHAR next = p[flag_len];
        if (next == L'=' || next == L':' || next == L' ' ||
            next == L'\t' || next == L'\0') {
            return parse_decimal_u32(p + flag_len, out);
        }
        p += flag_len;
    }

    return 0;
}

static int command_line_get_u32_any(const WCHAR *flag_a, const WCHAR *flag_b,
                                    u32 *out)
{
    return command_line_get_u32_optional(flag_a, out) ||
           command_line_get_u32_optional(flag_b, out);
}

static void apply_command_line_display_options(void)
{
    u32 value;
    u32 player_width = 0;
    u32 player_height = 0;
    int have_display_width;
    int have_display_height;
    int have_player_width;
    int have_player_height;

    g_display_width = DEFAULT_DISPLAY_WIDTH;
    g_display_height = DEFAULT_DISPLAY_HEIGHT;
    g_display_physical_width = DEFAULT_DISPLAY_PHYSICAL_WIDTH;
    g_display_physical_height = DEFAULT_DISPLAY_PHYSICAL_HEIGHT;

    have_display_width = command_line_get_u32_any(L"--display-width", L"--display-w", &value);
    if (have_display_width && value >= 320UL && value <= 4096UL) {
        g_display_width = value;
    }

    have_display_height = command_line_get_u32_any(L"--display-height", L"--display-h", &value);
    if (have_display_height && value >= 240UL && value <= 2160UL) {
        g_display_height = value;
    }

    if (command_line_get_u32_any(L"--display-physical-width", L"--physical-w", &value) &&
        value >= 10UL && value <= 1000UL) {
        g_display_physical_width = value;
    }

    if (command_line_get_u32_any(L"--display-physical-height", L"--physical-h", &value) &&
        value >= 10UL && value <= 1000UL) {
        g_display_physical_height = value;
    }

    have_player_width = command_line_get_u32_optional(L"--player-width", &player_width);
    have_player_height = command_line_get_u32_optional(L"--player-height", &player_height);
    if (have_player_width && !have_display_width &&
        player_width >= 320UL && player_width <= 4096UL) {
        g_display_width = player_width;
    }
    if (have_player_height && !have_display_height &&
        player_height >= 240UL && player_height <= 2160UL) {
        g_display_height = player_height;
    }
    if (have_player_width && player_width != g_display_width) {
        log_line("WARN: --player-width=%lu differs from display width=%lu; DiPOAdapter player setup uses display width",
                 player_width, g_display_width);
    }
    if (have_player_height && player_height != g_display_height) {
        log_line("WARN: --player-height=%lu differs from display height=%lu; DiPOAdapter player setup uses display height",
                 player_height, g_display_height);
    }

    log_line("display params width=%lu height=%lu physical_width=%lu physical_height=%lu",
             g_display_width, g_display_height,
             g_display_physical_width, g_display_physical_height);
}

static const u8 g_hid_consumer_buttons_desc[] = {
    0x05, 0x0b, 0x09, 0x01, 0xa1, 0x01, 0x15, 0x01,
    0x25, 0x02, 0x05, 0x0b, 0x0a, 0x20, 0x00, 0x0a,
    0x26, 0x00, 0x75, 0x08, 0x95, 0x01, 0x81, 0x00,
    0xc0
};

static const u8 g_hid_touch_screen_desc[] = {
    0x05, 0x0d, 0x09, 0x04, 0xa1, 0x01, 0x05, 0x0d,
    0x09, 0x22, 0xa1, 0x02, 0x05, 0x0d, 0x09, 0x33,
    0x15, 0x00, 0x25, 0x01, 0x35, 0x00, 0x46, 0x64,
    0x00, 0x55, 0x0f, 0x65, 0x11, 0x95, 0x01, 0x75,
    0x01, 0x81, 0x02, 0x95, 0x01, 0x75, 0x07, 0x81,
    0x01, 0x05, 0x01, 0x09, 0x30, 0x15, 0x00, 0x26,
    0xff, 0x7f, 0x75, 0x10, 0x95, 0x01, 0x81, 0x02,
    0x09, 0x31, 0x15, 0x00, 0x26, 0xff, 0x7f, 0x75,
    0x10, 0x95, 0x01, 0x81, 0x02, 0xc0, 0xc0
};

static void log_line(const char *fmt, ...)
{
    char buf[768];
    DWORD written;
    int n;
    va_list ap;

    va_start(ap, fmt);
    n = vsnprintf(buf, sizeof(buf) - 3, fmt, ap);
    va_end(ap);

    if (n < 0) {
        return;
    }
    if ((unsigned)n > sizeof(buf) - 3) {
        n = sizeof(buf) - 3;
    }

    buf[n++] = '\r';
    buf[n++] = '\n';
    buf[n] = '\0';

    printf("%s", buf);
    if (g_log_file != INVALID_HANDLE_VALUE) {
        WriteFile(g_log_file, buf, (DWORD)n, &written, NULL);
        FlushFileBuffers(g_log_file);
    }
}

static void dump_ip_adapters(const char *phase)
{
    HMODULE dll;
    GetAdaptersInfoFn get_adapters_info;
    unsigned long len = 0;
    unsigned long err;
    u8 stack_buf[4096];
    u8 *buf = stack_buf;
    IpAdapterInfo *adapter;
    int count = 0;

    dll = LoadLibraryW(L"iphlpapi.dll");
    if (dll == NULL) {
        log_line("IP adapters phase=%s LoadLibrary(iphlpapi) failed gle=%lu",
                 phase, GetLastError());
        return;
    }

    get_adapters_info = (GetAdaptersInfoFn)GetProcAddressW(dll, L"GetAdaptersInfo");
    if (get_adapters_info == NULL) {
        log_line("IP adapters phase=%s GetAdaptersInfo unavailable gle=%lu",
                 phase, GetLastError());
        FreeLibrary(dll);
        return;
    }

    err = get_adapters_info(NULL, &len);
    if (err == 111 && len > sizeof(stack_buf) && len <= 16384UL) {
        buf = (u8 *)LocalAlloc(LPTR, len);
        if (buf == NULL) {
            log_line("IP adapters phase=%s alloc failed len=%lu", phase, len);
            FreeLibrary(dll);
            return;
        }
    } else {
        len = sizeof(stack_buf);
    }

    err = get_adapters_info(buf, &len);
    log_line("IP adapters phase=%s err=%lu len=%lu", phase, err, len);
    if (err == 0) {
        adapter = (IpAdapterInfo *)buf;
        while (adapter != NULL && count < 12) {
            const char *ip = adapter->ip_address_list.ip_address.string;
            const char *mask = adapter->ip_address_list.ip_mask.string;
            log_line("IP adapter[%d] name=%s desc=%s idx=%lu type=%u dhcp=%u ip=%s mask=%s",
                     count, adapter->adapter_name, adapter->description,
                     adapter->index, adapter->type, adapter->dhcp_enabled,
                     ip != NULL ? ip : "", mask != NULL ? mask : "");
            adapter = adapter->next;
            count++;
        }
    }

    if (buf != stack_buf) {
        LocalFree(buf);
    }
    FreeLibrary(dll);
}

static FARPROC resolve_required(HMODULE module, const WCHAR *name)
{
    FARPROC proc = GetProcAddressW(module, name);
    if (proc == NULL) {
        log_line("ERROR: GetProcAddress failed for required symbol");
    }
    return proc;
}

static int write_all(HANDLE file, const void *data, DWORD size)
{
    const u8 *p = (const u8 *)data;
    DWORD total = 0;

    while (total < size) {
        DWORD written = 0;
        if (!WriteFile(file, p + total, size - total, &written, NULL)) {
            return 0;
        }
        if (written == 0) {
            return 0;
        }
        total += written;
    }
    return 1;
}

static u32 read_be32(const u8 *p)
{
    return ((u32)p[0] << 24) | ((u32)p[1] << 16) |
           ((u32)p[2] << 8) | (u32)p[3];
}

static void analyze_frame(const u8 *data, u32 length, FrameStats *stats)
{
    u32 off = 0;
    u32 i;
    u8 prev = 0;

    ZeroMemory(stats, sizeof(*stats));
    stats->first_nal_type = 0xff;
    stats->last_nal_type = 0xff;
    stats->min_byte = 0xff;

    for (i = 0; i < length; i++) {
        u8 b = data[i];
        if (b == 0) stats->zero_count++;
        if (b == 0xff) stats->ff_count++;
        if (i != 0 && b != prev) stats->transitions++;
        if (b < stats->min_byte) stats->min_byte = b;
        if (b > stats->max_byte) stats->max_byte = b;
        prev = b;
    }

    while (off + 4 <= length) {
        u32 nal_len = read_be32(data + off);
        u8 nal_type;
        off += 4;
        if (nal_len == 0 || nal_len > length - off) {
            stats->valid_avcc = 0;
            return;
        }

        nal_type = data[off] & 0x1f;
        if (stats->nal_count == 0) {
            stats->first_nal_type = nal_type;
        }
        stats->last_nal_type = nal_type;
        stats->nal_count++;
        if (nal_type == 7) stats->have_sps = 1;
        if (nal_type == 8) stats->have_pps = 1;
        if (nal_type == 5) stats->have_idr = 1;
        if (nal_type == 1 || nal_type == 5) stats->have_slice = 1;

        off += nal_len;
    }

    stats->valid_avcc = (off == length && stats->nal_count != 0);
}

static int frame_is_plausible(const u8 *data, u32 length, const FrameStats *s)
{
    if (data == NULL || length < 16 || length > MAX_FRAME_BYTES) return 0;
    if (!s->valid_avcc || s->nal_count == 0 || !s->have_slice) return 0;
    if (s->min_byte == s->max_byte) return 0;
    if (s->transitions < length / 32) return 0;
    if (s->zero_count > (length * 98UL) / 100UL) return 0;
    if (s->ff_count > (length * 98UL) / 100UL) return 0;
    return 1;
}

static int frame_is_save_candidate(u32 length, const FrameStats *s)
{
    if (length < MIN_SAVED_FRAME_BYTES) return 0;
    if (!s->valid_avcc || !s->have_slice) return 0;
    return 1;
}

static int write_avcc_as_annexb(HANDLE file, const u8 *data, u32 length)
{
    static const u8 start_code[4] = {0x00, 0x00, 0x00, 0x01};
    u32 off = 0;

    while (off + 4 <= length) {
        u32 nal_len = read_be32(data + off);
        off += 4;
        if (nal_len == 0 || nal_len > length - off) {
            return 0;
        }
        if (!write_all(file, start_code, sizeof(start_code))) return 0;
        if (!write_all(file, data + off, nal_len)) return 0;
        off += nal_len;
    }

    return off == length;
}

static void make_frame_path(WCHAR *path, DWORD chars, LONG index, const WCHAR *suffix)
{
    wsprintfW(path, L"\\Temp\\carplay_poc\\frame_%02ld.%s", index, suffix);
    (void)chars;
}

static int save_frame_pair(LONG index, const u8 *data, u32 length)
{
    WCHAR path[96];
    HANDLE file;
    int ok = 1;

    make_frame_path(path, ARRAYSIZE(path), index, L"avcc.h264");
    file = CreateFileW(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS,
                       FILE_ATTRIBUTE_NORMAL, NULL);
    if (file == INVALID_HANDLE_VALUE) {
        log_line("ERROR: CreateFile AVCC failed index=%ld gle=%lu", index, GetLastError());
        return 0;
    }
    ok = write_all(file, data, length);
    CloseHandle(file);

    make_frame_path(path, ARRAYSIZE(path), index, L"annexb.h264");
    file = CreateFileW(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS,
                       FILE_ATTRIBUTE_NORMAL, NULL);
    if (file == INVALID_HANDLE_VALUE) {
        log_line("ERROR: CreateFile AnnexB failed index=%ld gle=%lu", index, GetLastError());
        return 0;
    }
    ok = write_avcc_as_annexb(file, data, length) && ok;
    CloseHandle(file);
    return ok;
}

static int capture_h264_frame(void *handle, void *context, const u8 *data,
                              u32 length, u32 pts_low, u32 pts_high)
{
    LONG cb_index;
    LONG save_index;
    FrameStats stats;
    int plausible;
    int result = 0;

    cb_index = InterlockedIncrement(&g_h264_callbacks);
    analyze_frame(data, length, &stats);
    plausible = frame_is_plausible(data, length, &stats);

    log_line("h264 cb=%ld handle=%p ctx=%p len=%lu pts=%08lx%08lx avcc=%lu nals=%lu first=%lu last=%lu sps=%lu pps=%lu idr=%lu plausible=%d min=%lu max=%lu z=%lu ff=%lu trans=%lu",
             cb_index, handle, context, length, pts_high, pts_low,
             stats.valid_avcc, stats.nal_count, stats.first_nal_type,
             stats.last_nal_type, stats.have_sps, stats.have_pps,
             stats.have_idr, plausible, stats.min_byte, stats.max_byte,
             stats.zero_count, stats.ff_count, stats.transitions);

    if (plausible && g_h264_stream_file != INVALID_HANDLE_VALUE) {
        if (!write_avcc_as_annexb(g_h264_stream_file, data, length)) {
            log_line("WARN: failed writing capture stream cb=%ld gle=%lu",
                     cb_index, GetLastError());
        }
    }

    if (plausible && frame_is_save_candidate(length, &stats)) {
        save_index = g_saved_frames;
        if (save_index < POC_SUCCESS_FRAMES) {
            if (InterlockedCompareExchange(&g_saved_frames, save_index + 1, save_index) == save_index) {
                int ok = save_frame_pair(save_index, data, length);
                log_line("saved frame index=%ld ok=%d", save_index, ok);
            }
        }
    }

    if (g_original_h264_cb != NULL && !g_capture_only_ui_stream) {
        result = g_original_h264_cb(handle, context, data, length, pts_low, pts_high);
        if (result != 0) {
            log_line("WARN: original H264 callback returned %d", result);
        }
    }

    return 0;
}

static int status_callback(void *handle, void *context, u32 event, u32 code)
{
    log_line("status cb handle=%p ctx=%p event=%lu code=%lu", handle, context, event, code);
    if (event == 0x13) {
        InterlockedExchange(&g_connect_timeout, 1);
    }
    return 0;
}

static int generic_callback(void *a, void *b, void *c, void *d, void *e, void *f)
{
    log_line("generic cb a=%p b=%p c=%p d=%p e=%p f=%p", a, b, c, d, e, f);
    return 0;
}

static int ui_stream_callback(void *handle, void *context, u32 state)
{
    int result = 0;
    log_line("ui stream cb handle=%p ctx=%p state=%lu", handle, context, state);

    if (g_capture_only_ui_stream) {
        if (state == 3 && g_dipo_force_keyframe != NULL) {
            result = g_dipo_force_keyframe(handle);
            log_line("capture-only ui stream state=3 force_keyframe result=%d", result);
            return 0;
        }
        log_line("capture-only ui stream accepting state=%lu without DiPOAdapterUIStream", state);
        return 0;
    }

    if (g_adapter_ui_stream != NULL) {
        result = g_adapter_ui_stream(handle, context, state);
        log_line("DiPOAdapterUIStream returned %d for state=%lu", result, state);
    }
    return result;
}

static int audio_input_callback(void *handle, void *context, u32 state, void *arg3, void *arg4)
{
    int result = 0;
    log_line("audio input cb handle=%p ctx=%p state=%lu arg3=%p arg4=%p",
             handle, context, state, arg3, arg4);
    if (g_adapter_audio_input != NULL) {
        result = g_adapter_audio_input(handle, context, state, arg3, arg4);
        log_line("DiPOAdapterAudioInputStream returned %d", result);
    }
    return result;
}

static int audio_output_callback(void *handle, void *context, u32 state, void *arg3, void *arg4)
{
    int result = 0;
    log_line("audio output cb handle=%p ctx=%p state=%lu arg3=%p arg4=%p",
             handle, context, state, arg3, arg4);
    if (g_adapter_audio_output != NULL) {
        result = g_adapter_audio_output(handle, context, state, arg3, arg4);
        log_line("DiPOAdapterAudioOutputStream returned %d", result);
    }
    return result;
}

static void init_callbacks(DipoCallbacks *callbacks)
{
    DWORD i;
    ZeroMemory(callbacks, sizeof(*callbacks));
    for (i = 0; i < ARRAYSIZE(callbacks->slot); i++) {
        callbacks->slot[i] = (void *)generic_callback;
    }
    callbacks->slot[0] = (void *)status_callback;       /* +0x00 */
    callbacks->slot[2] = (void *)generic_callback;      /* +0x08 mode completion */
    callbacks->slot[3] = (void *)ui_stream_callback;    /* +0x0c */
    callbacks->slot[5] = (void *)audio_input_callback;  /* +0x14 */
    callbacks->slot[6] = (void *)audio_output_callback; /* +0x18 */
    callbacks->slot[16] = (void *)generic_callback;     /* +0x40 session/info */
}

static void init_platform(AdapterPlatformInfo *platform)
{
    ZeroMemory(platform, sizeof(*platform));
    ZeroMemory(g_audio_formats, sizeof(g_audio_formats));
    ZeroMemory(g_audio_latencies, sizeof(g_audio_latencies));
    ZeroMemory(g_resource_table, sizeof(g_resource_table));
    ZeroMemory(g_app_state_table, sizeof(g_app_state_table));

    {
        static const struct {
            u32 stream_type;
            u32 input_formats;
            u32 output_formats;
            const char *audio_type;
        } formats[] = {
            {100, 0x54, 0x8854, "compatibility"},
            {100, 0x50, 0x0050, "default"},
            {100, 0x00, 0x8800, "media"},
            {100, 0x54, 0x0054, "telephony"},
            {100, 0x40, 0x0040, "speechRecognition"},
            {100, 0x00, 0x8800, "alert"},
            {101, 0x00, 0x8800, "compatibility"},
            {101, 0x00, 0x8800, "default"}
        };
        DWORD i;
        for (i = 0; i < ARRAYSIZE(formats); i++) {
            u32 *row = &g_audio_formats[i * 11];
            row[0] = formats[i].stream_type;
            row[1] = formats[i].input_formats;
            row[2] = formats[i].output_formats;
            strncpy((char *)&row[3], formats[i].audio_type, 31);
        }
    }

    {
        static const u32 latencies[][7] = {
            {100, 4,  8000, 16, 1, 51000, 35000},
            {100, 4, 16000, 16, 1, 43000, 27000},
            {100, 4, 24000, 16, 1, 40000, 24000},
            {100, 5, 24000, 16, 1, 48000, 13000},
            {100, 2, 44100, 16, 2,     0, 31000},
            {100, 2, 48000, 16, 2,     0, 29000},
            {100, 7, 44100, 16, 2,     0, 31000},
            {100, 7, 48000, 16, 2,     0, 29000},
            {100, 1, 16000, 16, 1, 43000, 27000},
            {100, 1, 24000, 16, 1, 40000, 24000},
            {101, 1, 44100, 16, 2,     0, 31000},
            {101, 1, 48000, 16, 2,     0, 29000}
        };
        DWORD i;
        for (i = 0; i < ARRAYSIZE(latencies); i++) {
            u32 *row = &g_audio_latencies[i * 8];
            row[0] = latencies[i][0];
            row[1] = latencies[i][1];
            row[2] = latencies[i][2];
            row[3] = latencies[i][3];
            row[4] = latencies[i][4];
            row[5] = latencies[i][5];
            row[6] = latencies[i][6];
        }
    }

    g_app_state_table[0] = 1;
    g_app_state_table[1] = 0;
    g_app_state_table[2] = 0xffffffffUL;
    g_app_state_table[3] = 2;
    g_app_state_table[4] = 0;
    g_app_state_table[5] = 0;
    g_app_state_table[6] = 3;
    g_app_state_table[7] = 0;
    g_app_state_table[8] = 0;

    g_resource_table[0] = 1;
    g_resource_table[1] = 1;
    g_resource_table[2] = 100;
    g_resource_table[3] = 100;
    g_resource_table[4] = 100;
    g_resource_table[5] = 0;
    g_resource_table[6] = 2;
    g_resource_table[7] = 1;
    g_resource_table[8] = 100;
    g_resource_table[9] = 100;
    g_resource_table[10] = 100;
    g_resource_table[11] = 0;

    platform->word[0x00] = 0x00f585e8;
    platform->word[0x01] = (u32)g_audio_formats;
    platform->word[0x02] = 8;
    platform->word[0x03] = (u32)g_bluetooth_ids;
    platform->word[0x04] = 1;
    platform->word[0x05] = (u32)g_device_id;
    platform->word[0x06] = 0;
    platform->word[0x07] = 0;
    platform->word[0x08] = (u32)g_oem_icon_label;
    platform->word[0x09] = 0;
    platform->word[0x0a] = (u32)g_os_info;
    platform->word[0x0b] = (u32)g_mac_address;
    platform->word[0x0c] = 0;
    platform->word[0x0d] = 0;
    platform->word[0x0e] = (u32)g_app_state_table;
    platform->word[0x0f] = 3;
    platform->word[0x10] = (u32)g_resource_table;
    platform->word[0x11] = 2;
    platform->word[0x12] = 0;
    platform->word[0x13] = g_display_width;
    platform->word[0x14] = g_display_height;
    platform->word[0x15] = g_display_physical_width;
    platform->word[0x16] = g_display_physical_height;
    platform->word[0x17] = 8;
    platform->word[0x18] = 60;
    platform->word[0x19] = 0;
    platform->word[0x1a] = 0;
    platform->word[0x1b] = 0;
    platform->word[0x1c] = 0;
    platform->word[0x1d] = 0;
    platform->word[0x1e] = 0;
    platform->word[0x1f] = (u32)g_oem_icon_label;
    platform->word[0x20] = 0;
    platform->word[0x21] = 0;
    platform->word[0x22] = 0;
    platform->word[0x23] = (u32)g_audio_latencies;
    platform->word[0x24] = 12;
    platform->word[0x25] = (u32)g_display_uuid;
    platform->word[0x26] = 0;
    platform->word[0x27] = 0;
    platform->word[0x28] = 0;
    platform->word[0x29] = (u32)g_device_model;
    platform->word[0x2a] = (u32)g_manufacturer;
    platform->word[0x2b] = (u32)g_firmware;
    platform->word[0x2c] = (u32)g_hardware;
}

static int patch_h264_callback(void *handle)
{
    DipoClientHandlePatchView *h = (DipoClientHandlePatchView *)handle;
    DipoCallbackTablePatchView *callbacks;

    if (h == NULL || h->callbacks_copy == NULL) {
        log_line("ERROR: bad handle/callback copy handle=%p", handle);
        return 0;
    }

    callbacks = (DipoCallbackTablePatchView *)h->callbacks_copy;
    if (callbacks->h264_cb == NULL) {
        log_line("ERROR: copied H264 callback is null callbacks=%p", callbacks);
        return 0;
    }

    g_original_h264_cb = callbacks->h264_cb;
    callbacks->h264_cb = capture_h264_frame;
    log_line("patched h264 callback handle=%p callbacks=%p old=%p new=%p",
             handle, callbacks, g_original_h264_cb, capture_h264_frame);
    return 1;
}

static void ipi_subscribe_ip_network_status(void)
{
    int err;

    if (g_ipi_subscribe_ip_network_status == NULL) {
        log_line("IPI SubscribeIPNetworkStatus unavailable");
        return;
    }

    err = g_ipi_subscribe_ip_network_status();
    log_line("IPI_Communicator::SubscribeIPNetworkStatus err=%d", err);
}

static int ipi_initialize_dipo_endpoint(void)
{
    void *external = g_ipi_dipo_endpoint;
    void *unknown_extif = g_ipi_dipo_endpoint + 0x270;
    void *dipo_extif = g_ipi_dipo_endpoint + 0x288;
    void *unknown_parser = g_ipi_dipo_endpoint + 0x274;
    void *dipo_parser = g_ipi_dipo_endpoint + 0x28c;
    void *communicator = NULL;

    if (g_ipi_external_ctor == NULL ||
        g_ipi_unknown_extif_ctor == NULL ||
        g_ipi_dipo_extif_ctor == NULL ||
        g_ipi_external_initialize == NULL ||
        g_ipi_external_register_proxy == NULL ||
        g_ipi_external_register_msg_parser == NULL ||
        g_ipi_external_start_msg_wait == NULL ||
        g_ipi_communicator_get_instance == NULL) {
        log_line("IPI endpoint unavailable ext_ctor=%p unk_ctor=%p dipo_ctor=%p init=%p reg_proxy=%p reg_parser=%p start=%p com_get=%p",
                 g_ipi_external_ctor, g_ipi_unknown_extif_ctor, g_ipi_dipo_extif_ctor,
                 g_ipi_external_initialize, g_ipi_external_register_proxy,
                 g_ipi_external_register_msg_parser, g_ipi_external_start_msg_wait,
                 g_ipi_communicator_get_instance);
        return 0;
    }

    ZeroMemory(g_ipi_dipo_endpoint, sizeof(g_ipi_dipo_endpoint));
    log_line("IPI endpoint construct external=%p unknown=%p dipo=%p",
             external, unknown_extif, dipo_extif);
    g_ipi_external_ctor(external, 0x8000, 0x2000);
    g_ipi_unknown_extif_ctor(unknown_extif);
    g_ipi_dipo_extif_ctor(dipo_extif);

    communicator = g_ipi_communicator_get_instance();
    log_line("IPI endpoint communicator instance=%p", communicator);
    if (communicator == NULL) {
        return 0;
    }

    log_line("IPI endpoint RegisterProxy communicator=%p", communicator);
    g_ipi_external_register_proxy(external, communicator);
    log_line("IPI endpoint RegisterMsgParser unknown_parser=%p dipo_parser=%p",
             unknown_parser, dipo_parser);
    g_ipi_external_register_msg_parser(external, unknown_parser);
    g_ipi_external_register_msg_parser(external, dipo_parser);

    log_line("IPI endpoint Initialize");
    g_ipi_external_initialize(external);
    log_line("IPI endpoint StartMsgWait");
    g_ipi_external_start_msg_wait(external, L"DiPO");
    Sleep(250);
    log_line("IPI endpoint ready");
    return 1;
}

static void ipi_setup_fncmva1_service(const char *phase)
{
    u8 nstring_storage[0x80];
    u32 setup_info = 0;
    unsigned short service_id = 0;
    int err;

    if (g_ipi_setup_service == NULL ||
        g_nstring_ctor_ansi == NULL ||
        g_nstring_dtor == NULL) {
        log_line("IPI SetUpService unavailable phase=%s setup=%p ctor=%p dtor=%p",
                 phase, g_ipi_setup_service, g_nstring_ctor_ansi, g_nstring_dtor);
        return;
    }

    ZeroMemory(nstring_storage, sizeof(nstring_storage));
    g_nstring_ctor_ansi(nstring_storage, "FNCMVA1");
    err = g_ipi_setup_service(0x23, &service_id, nstring_storage, &setup_info);
    log_line("IPI_Communicator::SetUpService phase=%s kind=0x23 adapter=FNCMVA1 err=%d service_id=0x%04x setup=0x%08lx",
             phase, err, service_id, setup_info);
    g_nstring_dtor(nstring_storage);
}

static void ipi_request_startup_carplay(const char *phase)
{
    int err;

    if (g_ipi_request_startup_carplay == NULL) {
        log_line("IPI_HMIManager::RequestStartUpCarPlayEvent unavailable phase=%s",
                 phase);
        return;
    }

    err = g_ipi_request_startup_carplay();
    log_line("IPI_HMIManager::RequestStartUpCarPlayEvent phase=%s err=%d",
             phase, err);
}

static int load_libraries(void)
{
    NAppInstanceSetHandleFn set_handle;
    VoidCtorFn ndev_ctor;
    VoidMethodFn ndev_initialize;

    g_nstandard_dll = LoadLibraryW(L"NStandardLib.dll");
    log_line("LoadLibrary NStandardLib=%p gle=%lu", g_nstandard_dll, GetLastError());
    if (g_nstandard_dll != NULL) {
        set_handle = (NAppInstanceSetHandleFn)GetProcAddressW(
            g_nstandard_dll,
            L"?SetHandle@NAppInstance@@SAXPAUHINSTANCE__@@@Z");
        log_line("NAppInstance::SetHandle=%p", set_handle);
        if (set_handle != NULL) {
            set_handle(GetModuleHandleW(NULL));
            log_line("NAppInstance::SetHandle called hinst=%p", GetModuleHandleW(NULL));
        }

        g_nstring_ctor_ansi = (NStringCtorAnsiFn)GetProcAddressW(
            g_nstandard_dll,
            L"??0NString@@QAA@PBD@Z");
        g_nstring_dtor = (NStringDtorFn)GetProcAddressW(
            g_nstandard_dll,
            L"??1NString@@UAA@XZ");
        log_line("NString ctor_ansi=%p dtor=%p", g_nstring_ctor_ansi, g_nstring_dtor);
    }

    g_ipilib_dll = LoadLibraryW(L"IPILib.dll");
    log_line("LoadLibrary IPILib=%p gle=%lu", g_ipilib_dll, GetLastError());
    if (g_ipilib_dll != NULL) {
        g_ipi_subscribe_ip_network_status = (IpiSubscribeIPNetworkStatusFn)GetProcAddressW(
            g_ipilib_dll,
            L"?SubscribeIPNetworkStatus@IPI_Communicator@@SA?AW4IPI_RESULT@@XZ");
        g_ipi_setup_service = (IpiSetUpServiceFn)GetProcAddressW(
            g_ipilib_dll,
            L"?SetUpService@IPI_Communicator@@SA?AW4IPI_RESULT@@JPAGAAVNString@@AAUIPI_COM_SETUP_SERVICEINFO@@@Z");
        g_ipi_request_startup_carplay = (IpiRequestStartUpCarPlayFn)GetProcAddressW(
            g_ipilib_dll,
            L"?RequestStartUpCarPlayEvent@IPI_HMIManager@@SA?AW4IPI_RESULT@@XZ");
        g_ipi_external_ctor = (IpiExternalCtorFn)GetProcAddressW(
            g_ipilib_dll,
            L"??0IPI_ExternalInterface@@QAA@HH@Z");
        g_ipi_external_initialize = (IpiExternalVoidFn)GetProcAddressW(
            g_ipilib_dll,
            L"?Initialize@IPI_ExternalInterface@@UAAXXZ");
        g_ipi_external_register_proxy = (IpiExternalRegisterFn)GetProcAddressW(
            g_ipilib_dll,
            L"?RegisterProxy@IPI_ExternalInterface@@UAAXPAVIPI_Core@@@Z");
        g_ipi_external_register_msg_parser = (IpiExternalRegisterFn)GetProcAddressW(
            g_ipilib_dll,
            L"?RegisterMsgParser@IPI_ExternalInterface@@UAAXPAVIPI_ExtIFMsgParser@@@Z");
        g_ipi_external_start_msg_wait = (IpiExternalStartMsgWaitFn)GetProcAddressW(
            g_ipilib_dll,
            L"?StartMsgWait@IPI_ExternalInterface@@UAAXPB_W@Z");
        g_ipi_unknown_extif_ctor = (IpiExtIfCtorFn)GetProcAddressW(
            g_ipilib_dll,
            L"??0IPI_UnknownExtIF@@IAA@XZ");
        g_ipi_dipo_extif_ctor = (IpiExtIfCtorFn)GetProcAddressW(
            g_ipilib_dll,
            L"??0IPI_DiPOExtIF@@IAA@XZ");
        g_ipi_communicator_get_instance = (IpiCommunicatorGetInstanceFn)GetProcAddressW(
            g_ipilib_dll,
            L"?GetInstance@IPI_Communicator@@CAPAV1@XZ");
        log_line("IPI SubscribeIPNetworkStatus=%p SetUpService=%p RequestStartUpCarPlay=%p ExtCtor=%p Init=%p RegProxy=%p RegParser=%p StartWait=%p UnknownCtor=%p DiPOCtor=%p ComGet=%p",
                 g_ipi_subscribe_ip_network_status, g_ipi_setup_service,
                 g_ipi_request_startup_carplay,
                 g_ipi_external_ctor, g_ipi_external_initialize,
                 g_ipi_external_register_proxy, g_ipi_external_register_msg_parser,
                 g_ipi_external_start_msg_wait, g_ipi_unknown_extif_ctor,
                 g_ipi_dipo_extif_ctor, g_ipi_communicator_get_instance);
    }

    g_ndevice_dll = LoadLibraryW(L"NDeviceLib.dll");
    log_line("LoadLibrary NDeviceLib=%p gle=%lu", g_ndevice_dll, GetLastError());
    if (g_ndevice_dll != NULL) {
        ndev_ctor = (VoidCtorFn)GetProcAddressW(
            g_ndevice_dll,
            L"??0NDeviceLibInitializer@@QAA@XZ");
        ndev_initialize = (VoidMethodFn)GetProcAddressW(
            g_ndevice_dll,
            L"?Initialize@NDeviceLibInitializer@@QAAXXZ");
        log_line("NDeviceLibInitializer ctor=%p Initialize=%p", ndev_ctor, ndev_initialize);
        if (ndev_ctor != NULL && ndev_initialize != NULL) {
            ZeroMemory(g_ndevice_initializer, sizeof(g_ndevice_initializer));
            log_line("calling NDeviceLibInitializer ctor");
            ndev_ctor(g_ndevice_initializer);
            log_line("calling NDeviceLibInitializer::Initialize");
            ndev_initialize(g_ndevice_initializer);
            log_line("NDeviceLibInitializer::Initialize returned");
        }
    }

    g_client_dll = LoadLibraryW(L"\\SD2\\APL\\DipoClient.dll");
    log_line("LoadLibrary DipoClient=%p gle=%lu", g_client_dll, GetLastError());
    if (g_client_dll == NULL) return 0;

    g_adapter_dll = LoadLibraryW(L"\\SD2\\APL\\DiPOAdapter.dll");
    log_line("LoadLibrary DiPOAdapter=%p gle=%lu", g_adapter_dll, GetLastError());
    if (g_adapter_dll == NULL) return 0;

    g_adapter_terminate = (DiPOAdapterTerminateFn)resolve_required(g_adapter_dll, L"DiPOAdapterTerminate");
    g_adapter_ui_stream = (DiPOAdapterStream3Fn)resolve_required(g_adapter_dll, L"DiPOAdapterUIStream");
    g_adapter_audio_input = (DiPOAdapterStream5Fn)resolve_required(g_adapter_dll, L"DiPOAdapterAudioInputStream");
    g_adapter_audio_output = (DiPOAdapterStream5Fn)resolve_required(g_adapter_dll, L"DiPOAdapterAudioOutputStream");
    g_dipo_hmi_notify = (DipoHmiNotifyFn)resolve_required(g_client_dll, L"dipo_hmi_notify");
    g_dipo_force_keyframe = (DipoForceKeyframeFn)resolve_required(g_client_dll, L"dipo_command_force_keyframe");
    g_dipo_update_info = (DipoUpdateInfoFn)GetProcAddressW(g_client_dll, L"dipo_update_info");
    g_dipo_change_modes = (DipoChangeModesFn)GetProcAddressW(g_client_dll, L"dipo_command_change_modes");
    g_dipo_register_hid = (DipoRegisterHidFn)GetProcAddressW(g_client_dll, L"dipo_register_hid");
    log_line("dipo_update_info=%p dipo_command_change_modes=%p dipo_register_hid=%p",
             g_dipo_update_info, g_dipo_change_modes, g_dipo_register_hid);
    return g_adapter_terminate != NULL &&
           g_adapter_ui_stream != NULL &&
           g_adapter_audio_input != NULL &&
           g_adapter_audio_output != NULL &&
           g_dipo_hmi_notify != NULL &&
           g_dipo_force_keyframe != NULL;
}

static u32 dipo_handle_state(void *handle)
{
    if (handle == NULL) return 0xffffffffUL;
    return *((u32 *)(((u8 *)handle) + 0x68));
}

static void *dipo_handle_session(void *handle)
{
    if (handle == NULL) return NULL;
    return *((void **)(((u8 *)handle) + 0x04));
}

static void log_dipo_state_if_changed(void *handle, u32 *last_state, void **last_session)
{
    u32 state = dipo_handle_state(handle);
    void *session = dipo_handle_session(handle);

    if (state != *last_state || session != *last_session) {
        log_line("dipo state changed state=%lu session=%p", state, session);
        *last_state = state;
        *last_session = session;
    }
}

static void update_runtime_info_once(void *handle, int *did_update)
{
    int err;

    if (*did_update) return;
    if (g_dipo_update_info == NULL) return;
    if (dipo_handle_state(handle) != 2 || dipo_handle_session(handle) == NULL) return;

    err = g_dipo_update_info(handle, g_device_name,
                             g_app_state_table, 3,
                             g_resource_table, 2,
                             g_oem_icon_label,
                             g_bluetooth_ids, 1,
                             0, 0);
    log_line("dipo_update_info runtime err=%d", err);
    *did_update = 1;
}

static int register_virtual_hid_devices(void *handle)
{
    int err_touch;
    int err_buttons;

    if (g_dipo_register_hid == NULL) {
        log_line("ERROR: dipo_register_hid unresolved");
        return 0;
    }

    err_touch = g_dipo_register_hid(handle,
                                    "Virtual Touch Screen",
                                    "6c7f70b2-a5d3-4e60-88f6-c7ff4cd52394",
                                    g_display_uuid,
                                    g_hid_touch_screen_desc,
                                    sizeof(g_hid_touch_screen_desc),
                                    0, 0, 0, 0);
    log_line("dipo_register_hid touch err=%d desc_len=%lu", err_touch,
             (u32)sizeof(g_hid_touch_screen_desc));

    err_buttons = g_dipo_register_hid(handle,
                                      "Virtual Consumer Buttons",
                                      "2a2daa15-c270-45f1-a46a-bed21849f2de",
                                      g_display_uuid,
                                      g_hid_consumer_buttons_desc,
                                      sizeof(g_hid_consumer_buttons_desc),
                                      0, 0, 0, 0);
    log_line("dipo_register_hid consumer err=%d desc_len=%lu", err_buttons,
             (u32)sizeof(g_hid_consumer_buttons_desc));

    return err_touch == 0 && err_buttons == 0;
}

static void probe_adapter_dependencies(DiPOAdapterInitializeFn adapter_initialize,
                                       AdapterPlatformInfo *platform,
                                       DipoCallbacks *callbacks)
{
    DipoNoArgFn h264_init;
    DipoNoArgFn h264_uninit;
    HANDLE ipd;
    DWORD bytes = 0;
    DWORD reset_in = 0;
    BOOL ioctl_ok;

    (void)adapter_initialize;
    (void)platform;
    (void)callbacks;
    log_line("integration probes disabled for stability");
    return;

    h264_init = (DipoNoArgFn)GetProcAddressW(g_client_dll, L"dipo_adapter_initialize_h264_buffer");
    h264_uninit = (DipoNoArgFn)GetProcAddressW(g_client_dll, L"dipo_adapter_uninitialize_h264_buffer");
    log_line("probe h264 init=%p uninit=%p", h264_init, h264_uninit);
    if (h264_init != NULL && h264_uninit != NULL) {
        int herr = h264_init();
        log_line("probe dipo_adapter_initialize_h264_buffer err=%d", herr);
        if (herr == 0) {
            int uerr = h264_uninit();
            log_line("probe dipo_adapter_uninitialize_h264_buffer err=%d", uerr);
        }
    }

    ipd = CreateFileW(L"IPD1:", GENERIC_READ | GENERIC_WRITE, 0, NULL,
                      OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    log_line("probe CreateFile(IPD1:) handle=%p gle=%lu", ipd, GetLastError());
    if (ipd != INVALID_HANDLE_VALUE) {
        ioctl_ok = DeviceIoControl(ipd, 0x42804, &reset_in, sizeof(reset_in),
                                   NULL, 0, &bytes, NULL);
        log_line("probe IPD1 reset ioctl ok=%d gle=%lu bytes=%lu",
                 ioctl_ok, GetLastError(), bytes);
        CloseHandle(ipd);
    }

    if (adapter_initialize != NULL) {
        u8 atc_object[4];
        u8 wave_in_object[0x74];
        u8 wave_out_object[0x80];
        u8 adapter_impl[0x2c];
        u8 mapped_platform[0xc0];
        u8 *adapter_base = ((u8 *)adapter_initialize) - 0x13a0;
        VoidCtorFn atc_ctor = (VoidCtorFn)(adapter_base + 0x2e34);
        AtcInitializeFn atc_initialize = (AtcInitializeFn)(adapter_base + 0x3ce4);
        VoidMethodFn atc_terminate = (VoidMethodFn)(adapter_base + 0x32a8);
        VoidCtorFn wave_in_ctor = (VoidCtorFn)(adapter_base + 0x47f8);
        AtcInitializeFn wave_in_initialize = (AtcInitializeFn)(adapter_base + 0x5278);
        VoidMethodFn wave_in_terminate = (VoidMethodFn)(adapter_base + 0x4838);
        VoidCtorFn wave_out_ctor = (VoidCtorFn)(adapter_base + 0x6ab0);
        AtcInitializeFn wave_out_initialize = (AtcInitializeFn)(adapter_base + 0x6b24);
        VoidMethodFn wave_out_terminate = (VoidMethodFn)(adapter_base + 0x6ba0);
        SetPlatformInfoFn set_platform_info = (SetPlatformInfoFn)(adapter_base + 0x1d08);
        DipoInitializeFn dipo_initialize_fn =
            (DipoInitializeFn)GetProcAddressW(g_client_dll, L"dipo_initialize");
        DipoUninitializeFn dipo_uninitialize_fn =
            (DipoUninitializeFn)GetProcAddressW(g_client_dll, L"dipo_uninitialize");
        int aerr;
        int werr;
        void *probe_handle = NULL;

        log_line("probe adapter base=%p atc_ctor=%p atc_initialize=%p atc_terminate=%p",
                 adapter_base, atc_ctor, atc_initialize, atc_terminate);
        ZeroMemory(atc_object, sizeof(atc_object));
        atc_ctor(atc_object);
        aerr = atc_initialize(atc_object);
        log_line("probe DiPOAtcController_Initialize err=%d object0=%08lx",
                 aerr, *((u32 *)atc_object));
        atc_terminate(atc_object);
        log_line("probe DiPOAtcController_Terminate done");

        log_line("probe wave_in ctor=%p initialize=%p terminate=%p",
                 wave_in_ctor, wave_in_initialize, wave_in_terminate);
        ZeroMemory(wave_in_object, sizeof(wave_in_object));
        wave_in_ctor(wave_in_object);
        werr = wave_in_initialize(wave_in_object);
        log_line("probe DiPOWaveIn_Initialize err=%d device=%08lx",
                 werr, *((u32 *)wave_in_object));
        wave_in_terminate(wave_in_object);
        log_line("probe DiPOWaveIn_Terminate done");

        log_line("probe wave_out ctor=%p initialize=%p terminate=%p",
                 wave_out_ctor, wave_out_initialize, wave_out_terminate);
        ZeroMemory(wave_out_object, sizeof(wave_out_object));
        wave_out_ctor(wave_out_object);
        werr = wave_out_initialize(wave_out_object);
        log_line("probe DiPOWaveOut_Initialize err=%d", werr);
        wave_out_terminate(wave_out_object);
        log_line("probe DiPOWaveOut_Terminate done");

        ZeroMemory(adapter_impl, sizeof(adapter_impl));
        ZeroMemory(mapped_platform, sizeof(mapped_platform));
        log_line("probe set_platform_info=%p dipo_initialize=%p dipo_uninitialize=%p",
                 set_platform_info, dipo_initialize_fn, dipo_uninitialize_fn);
        set_platform_info(adapter_impl, platform, mapped_platform);
        log_line("probe mapped platform version=%08lx width=%lu height=%lu impl_w=%lu impl_h=%lu",
                 *((u32 *)(mapped_platform + 0x00)),
                 *((u32 *)(mapped_platform + 0x60)),
                 *((u32 *)(mapped_platform + 0x64)),
                 *((u32 *)(adapter_impl + 0x00)),
                 *((u32 *)(adapter_impl + 0x04)));

        if (dipo_initialize_fn != NULL && dipo_uninitialize_fn != NULL) {
            aerr = dipo_initialize_fn(mapped_platform, callbacks, NULL, &probe_handle);
            log_line("probe direct dipo_initialize err=%d handle=%p", aerr, probe_handle);
            if (aerr == 0 && probe_handle != NULL) {
                int uerr = dipo_uninitialize_fn(probe_handle);
                log_line("probe direct dipo_uninitialize err=%d", uerr);
            }
        }
    }
}

static int initialize_log(void)
{
    CreateDirectoryW(L"\\Temp", NULL);
    CreateDirectoryW(L"\\Temp\\carplay_poc", NULL);
    g_log_file = CreateFileW(L"\\Temp\\carplay_poc\\poc.log", GENERIC_WRITE,
                             FILE_SHARE_READ, NULL, CREATE_ALWAYS,
                             FILE_ATTRIBUTE_NORMAL, NULL);
    g_h264_stream_file = CreateFileW(L"\\Temp\\carplay_poc\\capture.annexb.h264",
                                     GENERIC_WRITE, FILE_SHARE_READ, NULL,
                                     CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    return g_log_file != INVALID_HANDLE_VALUE;
}

static DWORD WINAPI watchdog_thread(void *arg)
{
    DWORD timeout_ms = (DWORD)(DWORD_PTR)arg;
    Sleep(timeout_ms);
    if (InterlockedCompareExchange(&g_exiting, 1, 0) == 0) {
        log_line("WATCHDOG: hard timeout after %lu ms, forcing process exit", timeout_ms);
        ExitProcess(2);
    }
    return 0;
}

int main(void)
{
    AdapterPlatformInfo platform;
    DipoCallbacks callbacks;
    DiPOAdapterInitializeFn adapter_initialize;
    DWORD last_keyframe = 0;
    DWORD last_adapter_dump = 0;
    u32 last_state = 0xffffffffUL;
    void *last_session = (void *)0xffffffffUL;
    int did_runtime_update = 0;
    int enable_ipi_probe;
    int enable_ipi_endpoint_probe;
    int enable_hmi_startup_probe;
    int enable_capture_only_ui_stream;
    int result = 1;
    int err;

    g_start_tick = GetTickCount();
    initialize_log();
    CreateThread(NULL, 0, watchdog_thread, (void *)(DWORD_PTR)(POC_TIMEOUT_MS + 10000UL), 0, NULL);
    apply_command_line_display_options();
    log_line("dipo-carplay-poc start timeout_ms=%lu target_frames=%d",
             POC_TIMEOUT_MS, POC_SUCCESS_FRAMES);
    enable_ipi_probe = command_line_has_flag(L"--ipi-probe");
    enable_ipi_endpoint_probe = command_line_has_flag(L"--ipi-endpoint-probe");
    enable_hmi_startup_probe = command_line_has_flag(L"--hmi-startup-probe");
    enable_capture_only_ui_stream = command_line_has_flag(L"--capture-only-ui-stream");
    g_capture_only_ui_stream = enable_capture_only_ui_stream;
    log_line("direct IPILib probe %s", enable_ipi_probe ? "enabled" : "disabled");
    log_line("DiPO-like IPI endpoint probe %s", enable_ipi_endpoint_probe ? "enabled" : "disabled");
    log_line("HMI startup CarPlay probe %s", enable_hmi_startup_probe ? "enabled" : "disabled");
    log_line("capture-only UI stream %s", enable_capture_only_ui_stream ? "enabled" : "disabled");

    if (!load_libraries()) {
        log_line("ERROR: failed to load libraries/exports");
        goto cleanup;
    }
    dump_ip_adapters("after-load-libraries");
    if (enable_ipi_endpoint_probe) {
        if (!ipi_initialize_dipo_endpoint()) {
            log_line("ERROR: failed to initialize DiPO-like IPI endpoint");
            goto cleanup;
        }
        dump_ip_adapters("after-ipi-endpoint");
    }
    if (enable_hmi_startup_probe) {
        ipi_request_startup_carplay("after-ipi-endpoint");
        dump_ip_adapters("after-hmi-startup-probe");
    }
    if (enable_ipi_probe) {
        ipi_subscribe_ip_network_status();
        ipi_setup_fncmva1_service("before-adapter-init");
        dump_ip_adapters("after-ipi-setup-before-adapter");
    } else {
        log_line("skipping direct IPILib calls; pass --ipi-probe with --ipi-endpoint-probe to enable FNCMVA1 SetUpService probe");
    }

    adapter_initialize = (DiPOAdapterInitializeFn)resolve_required(g_adapter_dll, L"DiPOAdapterInitialize");
    if (adapter_initialize == NULL) {
        goto cleanup;
    }
    init_platform(&platform);
    init_callbacks(&callbacks);
    log_line("DiPOAdapterInitialize ptr=%p", adapter_initialize);
    probe_adapter_dependencies(adapter_initialize, &platform, &callbacks);

    log_line("calling DiPOAdapterInitialize platform=%p callbacks=%p", &platform, &callbacks);
    err = adapter_initialize(&platform, &callbacks, NULL, &g_dipo_handle, 4);
    log_line("DiPOAdapterInitialize err=%d handle=%p", err, g_dipo_handle);
    if (err != 0 || g_dipo_handle == NULL) {
        goto cleanup;
    }
    dump_ip_adapters("after-adapter-init");
    if (enable_ipi_probe) {
        ipi_setup_fncmva1_service("after-adapter-init");
        dump_ip_adapters("after-ipi-setup-after-adapter");
    }

    if (!patch_h264_callback(g_dipo_handle)) {
        goto cleanup;
    }
    if (!register_virtual_hid_devices(g_dipo_handle)) {
        goto cleanup;
    }
    log_dipo_state_if_changed(g_dipo_handle, &last_state, &last_session);

    err = g_dipo_hmi_notify(g_dipo_handle, 0);
    log_line("dipo_hmi_notify START err=%d", err);
    if (err != 0) {
        goto cleanup;
    }
    dump_ip_adapters("after-hmi-start");

    while (GetTickCount() - g_start_tick < 15000UL) {
        log_dipo_state_if_changed(g_dipo_handle, &last_state, &last_session);
        if (GetTickCount() - last_adapter_dump > 3000UL) {
            dump_ip_adapters("wait-connect");
            last_adapter_dump = GetTickCount();
        }
        Sleep(100);
    }

    while (GetTickCount() - g_start_tick < POC_TIMEOUT_MS) {
        LONG saved = g_saved_frames;
        log_dipo_state_if_changed(g_dipo_handle, &last_state, &last_session);
        update_runtime_info_once(g_dipo_handle, &did_runtime_update);
        if (saved >= POC_SUCCESS_FRAMES) {
            log_line("success condition reached saved_frames=%ld callbacks=%ld",
                     g_saved_frames, g_h264_callbacks);
            result = 0;
            break;
        }

        if (g_connect_timeout) {
            log_line("FAIL: DipoClient reported connect timeout; no _carplay-ctrl peer discovered");
            break;
        }

        if (g_dipo_force_keyframe != NULL &&
            GetTickCount() - last_keyframe > 10000UL &&
            dipo_handle_state(g_dipo_handle) == 2 &&
            dipo_handle_session(g_dipo_handle) != NULL) {
            int kerr = g_dipo_force_keyframe(g_dipo_handle);
            log_line("force_keyframe err=%d", kerr);
            last_keyframe = GetTickCount();
        }

        Sleep(250);
    }

    if (result != 0) {
        log_line("TIMEOUT/FAIL saved_frames=%ld callbacks=%ld elapsed_ms=%lu",
                 g_saved_frames, g_h264_callbacks, GetTickCount() - g_start_tick);
    }

cleanup:
    if (g_dipo_handle != NULL) {
        if (g_dipo_hmi_notify != NULL) {
            err = g_dipo_hmi_notify(g_dipo_handle, 1);
            log_line("dipo_hmi_notify STOP err=%d", err);
        }
        if (g_adapter_terminate != NULL) {
            err = g_adapter_terminate(&g_dipo_handle);
            log_line("DiPOAdapterTerminate err=%d", err);
        }
        g_dipo_handle = NULL;
    }

    log_line("dipo-carplay-poc exit result=%d saved_frames=%ld callbacks=%ld",
             result, g_saved_frames, g_h264_callbacks);
    InterlockedExchange(&g_exiting, 1);
    if (g_log_file != INVALID_HANDLE_VALUE) {
        CloseHandle(g_log_file);
        g_log_file = INVALID_HANDLE_VALUE;
    }
    if (g_h264_stream_file != INVALID_HANDLE_VALUE) {
        CloseHandle(g_h264_stream_file);
        g_h264_stream_file = INVALID_HANDLE_VALUE;
    }
    return result;
}
