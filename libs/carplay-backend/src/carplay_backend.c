#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdio.h>
#include <stdarg.h>
#include <string.h>

#include "carplay_backend.h"
#include "hardware_h264_graph.h"
#include "nvideo_plane_control.h"

#ifndef ARRAYSIZE
#define ARRAYSIZE(a) (sizeof(a) / sizeof((a)[0]))
#endif

#define DEFAULT_DISPLAY_WIDTH 748UL
#define DEFAULT_DISPLAY_HEIGHT 480UL
#define DEFAULT_DISPLAY_PHYSICAL_WIDTH 134UL
#define DEFAULT_DISPLAY_PHYSICAL_HEIGHT 86UL
#define DEFAULT_TIMEOUT_MS 120000UL
#define MAX_FRAME_BYTES (2UL * 1024UL * 1024UL)
#define MIN_SAVED_FRAME_BYTES 4096UL
#define H264_QUEUE_TOTAL_BYTES 0x70818UL
#define H264_QUEUE_RING_BYTES 0x70800UL
#define H264_QUEUE_DATA_OFFSET 0x18UL
#define H264_QUEUE_MAGIC 0x11435612UL

#ifndef SPA_ENABLE_DIPO_HMI_NOTIFY_START
#define SPA_ENABLE_DIPO_HMI_NOTIFY_START 1
#endif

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
typedef int (*DipoRegisterHidFn)(void *handle, const char *name, const char *uuid,
                                 const char *display_uuid, const void *descriptor,
                                 u32 descriptor_len, u32 product_id, u32 vendor_id,
                                 u32 country_code, u32 sample_rate);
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
typedef void (*NAppInstanceSetHandleFn)(HINSTANCE instance);
typedef void *(*VoidCtorFn)(void *self);
typedef void (*VoidMethodFn)(void *self);
typedef int (*DipoH264Callback)(void *handle, void *context, const u8 *data,
                                u32 length, u32 pts_low, u32 pts_high);

typedef struct AdapterPlatformInfo {
    u32 word[0x2d];
} AdapterPlatformInfo;

typedef struct DipoCallbacks {
    void *slot[17];
} DipoCallbacks;

typedef struct DipoClientHandlePatchView {
    u8 reserved_00[0x40];
    void *callbacks_copy;
} DipoClientHandlePatchView;

typedef struct DipoCallbackTablePatchView {
    u8 reserved_00[0x10];
    DipoH264Callback h264_cb;
} DipoCallbackTablePatchView;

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

typedef struct HardwareH264Presenter {
    HANDLE mapping;
    HANDLE lock;
    HANDLE data_event;
    HANDLE read_lock;
    u8 *view;
    LONG frames_written;
    LONG write_failures;
    int opened;
    int native_setup_requested;
    int native_start_requested;
    int first_frame_logged;
} HardwareH264Presenter;

struct CarPlaySession {
    CarPlayConfig config;
    HANDLE worker;
    HANDLE stop_event;
    HANDLE log_file;
    HANDLE capture_file;
    volatile LONG status;
    volatile LONG last_error;
    volatile LONG saved_frames;
    volatile LONG h264_callbacks;
    volatile LONG connect_timeout;
    void *dipo_handle;
    HardwareH264Presenter hardware_presenter;
    HardwareH264Graph *hardware_graph;
    int nvideo_plane_active;
    int nvideo_plane_after_first_frame;
    int nvideo_plane_after_first_idr;
    int dipo_hmi_started;
    DipoH264Callback original_h264_cb;
    DWORD start_tick;

    HMODULE nstandard_dll;
    HMODULE ndevice_dll;
    HMODULE ipilib_dll;
    HMODULE client_dll;
    HMODULE adapter_dll;

    DiPOAdapterTerminateFn adapter_terminate;
    DiPOAdapterStream3Fn adapter_ui_stream;
    DiPOAdapterStream5Fn adapter_audio_input;
    DiPOAdapterStream5Fn adapter_audio_output;
    DipoHmiNotifyFn dipo_hmi_notify;
    DipoForceKeyframeFn dipo_force_keyframe;
    DipoUpdateInfoFn dipo_update_info;
    DipoRegisterHidFn dipo_register_hid;

    IpiSubscribeIPNetworkStatusFn ipi_subscribe_ip_network_status;
    IpiSetUpServiceFn ipi_setup_service;
    IpiRequestStartUpCarPlayFn ipi_request_startup_carplay;
    IpiExternalCtorFn ipi_external_ctor;
    IpiExternalVoidFn ipi_external_initialize;
    IpiExternalRegisterFn ipi_external_register_proxy;
    IpiExternalRegisterFn ipi_external_register_msg_parser;
    IpiExternalStartMsgWaitFn ipi_external_start_msg_wait;
    IpiExtIfCtorFn ipi_unknown_extif_ctor;
    IpiExtIfCtorFn ipi_dipo_extif_ctor;
    IpiCommunicatorGetInstanceFn ipi_communicator_get_instance;
    NStringCtorAnsiFn nstring_ctor_ansi;
    NStringDtorFn nstring_dtor;

    u8 ndevice_initializer[0x100];
    u8 ipi_dipo_endpoint[0x2c0];
    u32 audio_formats[96];
    u32 audio_latencies[96];
    u32 resource_table[16];
    u32 app_state_table[16];
    const char *bluetooth_ids[1];
};

static const u8 k_hid_consumer_buttons_desc[] = {
    0x05, 0x0b, 0x09, 0x01, 0xa1, 0x01, 0x15, 0x01,
    0x25, 0x02, 0x05, 0x0b, 0x0a, 0x20, 0x00, 0x0a,
    0x26, 0x00, 0x75, 0x08, 0x95, 0x01, 0x81, 0x00,
    0xc0
};

static const u8 k_hid_touch_screen_desc[] = {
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

static CarPlaySession *g_callback_session;

static const char *cfg_str(const char *value, const char *fallback)
{
    return value && value[0] ? value : fallback;
}

static void emit_event(CarPlaySession *s, CarPlayEventType type, int code,
                       unsigned long value, const char *message)
{
    CarPlayEvent event;
    if (!s || !s->config.event_callback) {
        return;
    }
    event.type = type;
    event.code = code;
    event.value = value;
    event.message = message;
    s->config.event_callback(s->config.event_user, &event);
}

static void set_status(CarPlaySession *s, CarPlayStatus status, const char *message)
{
    if (!s) {
        return;
    }
    InterlockedExchange(&s->status, (LONG)status);
    emit_event(s, CARPLAY_EVENT_STATUS, (int)status, 0, message);
}

static void log_line(CarPlaySession *s, const char *fmt, ...)
{
    char buf[768];
    DWORD written;
    int n;
    va_list ap;

    va_start(ap, fmt);
    n = _vsnprintf(buf, sizeof(buf) - 3, fmt, ap);
    va_end(ap);
    if (n < 0) {
        n = sizeof(buf) - 3;
    }
    if ((unsigned)n > sizeof(buf) - 3) {
        n = sizeof(buf) - 3;
    }
    buf[n++] = '\r';
    buf[n++] = '\n';
    buf[n] = '\0';

    if (s && s->log_file != INVALID_HANDLE_VALUE) {
        WriteFile(s->log_file, buf, (DWORD)n, &written, NULL);
        FlushFileBuffers(s->log_file);
    }
    emit_event(s, CARPLAY_EVENT_LOG, 0, 0, buf);
}

static void activate_nvideo_plane(CarPlaySession *s, const char *reason)
{
    int ok;

    if (!s || !s->config.enable_hardware_h264_presenter) {
        return;
    }
    if (s->nvideo_plane_active) {
        log_line(s, "NVideo plane activate skipped reason=%s active=1",
                 reason ? reason : "unknown");
        return;
    }

    log_line(s, "NVideo plane activate reason=%s carplay=%lux%lu player_rect=%lu,%lu,%lux%lu",
             reason ? reason : "unknown",
             s->config.display_width,
             s->config.display_height,
             s->config.player_x,
             s->config.player_y,
             s->config.player_width,
             s->config.player_height);
    ok = nvideo_plane_activate_rect(s->config.display_width,
                                    s->config.display_height,
                                    s->config.player_x,
                                    s->config.player_y,
                                    s->config.player_width,
                                    s->config.player_height);
    if (ok) {
        s->nvideo_plane_active = 1;
    }
    log_line(s, "NVideo plane activate result=%d active=%d",
             ok, s->nvideo_plane_active);
    emit_event(s, CARPLAY_EVENT_HARDWARE_VIDEO, ok ? 30 : -30,
               ok ? 1UL : 0UL,
               ok ? "NVideo plane activation requested"
                  : "NVideo plane activation failed");
}

static FARPROC resolve_required(CarPlaySession *s, HMODULE module, const WCHAR *name)
{
    FARPROC proc = GetProcAddressW(module, name);
    if (!proc) {
        log_line(s, "ERROR: required export unresolved");
        InterlockedExchange(&s->last_error, (LONG)GetLastError());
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
    if (!data || length < 16 || length > MAX_FRAME_BYTES) return 0;
    if (!s->valid_avcc || s->nal_count == 0 || !s->have_slice) return 0;
    if (s->min_byte == s->max_byte) return 0;
    if (s->transitions < length / 32) return 0;
    if (s->zero_count > (length * 98UL) / 100UL) return 0;
    if (s->ff_count > (length * 98UL) / 100UL) return 0;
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

static u32 queue_read_u32(const u8 *base, u32 offset)
{
    return *((const u32 *)(base + offset));
}

static void queue_write_u32(u8 *base, u32 offset, u32 value)
{
    *((u32 *)(base + offset)) = value;
}

static void hardware_presenter_name(WCHAR *out, const WCHAR *suffix)
{
    lstrcpyW(out, L"DIPOQUEUE");
    lstrcatW(out, suffix);
}

static void hardware_presenter_close(CarPlaySession *s)
{
    HardwareH264Presenter *p;

    if (!s) return;
    p = &s->hardware_presenter;

    if (p->opened) {
        log_line(s, "hardware presenter closing frames=%ld failures=%ld",
                 p->frames_written, p->write_failures);
    }

    if (p->view && p->lock && p->lock != INVALID_HANDLE_VALUE) {
        if (WaitForSingleObject(p->lock, 1000) == WAIT_OBJECT_0) {
            u32 ref_count = queue_read_u32(p->view, 0x10);
            if (ref_count > 0) {
                queue_write_u32(p->view, 0x10, ref_count - 1);
            }
            ReleaseMutex(p->lock);
        }
    }

    if (p->view) {
        UnmapViewOfFile(p->view);
        p->view = NULL;
    }
    if (p->mapping && p->mapping != INVALID_HANDLE_VALUE) {
        CloseHandle(p->mapping);
    }
    if (p->lock && p->lock != INVALID_HANDLE_VALUE) {
        CloseHandle(p->lock);
    }
    if (p->data_event && p->data_event != INVALID_HANDLE_VALUE) {
        CloseHandle(p->data_event);
    }
    if (p->read_lock && p->read_lock != INVALID_HANDLE_VALUE) {
        CloseHandle(p->read_lock);
    }

    p->mapping = INVALID_HANDLE_VALUE;
    p->lock = INVALID_HANDLE_VALUE;
    p->data_event = INVALID_HANDLE_VALUE;
    p->read_lock = INVALID_HANDLE_VALUE;
    p->opened = 0;
}

static int hardware_presenter_open(CarPlaySession *s)
{
    HardwareH264Presenter *p;
    WCHAR name[64];
    DWORD gle;
    DWORD wait_result;

    if (!s) return 0;
    p = &s->hardware_presenter;
    if (p->opened) return 1;

    p->mapping = INVALID_HANDLE_VALUE;
    p->lock = INVALID_HANDLE_VALUE;
    p->data_event = INVALID_HANDLE_VALUE;
    p->read_lock = INVALID_HANDLE_VALUE;
    p->view = NULL;

    hardware_presenter_name(name, L"MEM");
    p->mapping = CreateFileMappingW(INVALID_HANDLE_VALUE, NULL, PAGE_READWRITE,
                                    0, H264_QUEUE_TOTAL_BYTES, name);
    gle = GetLastError();
    log_line(s, "hardware presenter CreateFileMapping DIPOQUEUEMEM handle=%p gle=%lu",
             p->mapping, gle);
    if (!p->mapping || p->mapping == INVALID_HANDLE_VALUE) {
        goto fail;
    }

    hardware_presenter_name(name, L"LOCK");
    p->lock = CreateMutexW(NULL, FALSE, name);
    gle = GetLastError();
    log_line(s, "hardware presenter CreateMutex DIPOQUEUELOCK handle=%p gle=%lu",
             p->lock, gle);
    if (!p->lock || p->lock == INVALID_HANDLE_VALUE) {
        goto fail;
    }

    hardware_presenter_name(name, L"EVENT");
    p->data_event = CreateEventW(NULL, FALSE, FALSE, name);
    gle = GetLastError();
    log_line(s, "hardware presenter CreateEvent DIPOQUEUEEVENT handle=%p gle=%lu",
             p->data_event, gle);
    if (!p->data_event || p->data_event == INVALID_HANDLE_VALUE) {
        goto fail;
    }

    hardware_presenter_name(name, L"READ");
    p->read_lock = CreateMutexW(NULL, FALSE, name);
    gle = GetLastError();
    log_line(s, "hardware presenter CreateMutex DIPOQUEUEREAD handle=%p gle=%lu",
             p->read_lock, gle);
    if (!p->read_lock || p->read_lock == INVALID_HANDLE_VALUE) {
        goto fail;
    }

    p->view = (u8 *)MapViewOfFile(p->mapping, FILE_MAP_WRITE, 0, 0,
                                  H264_QUEUE_TOTAL_BYTES);
    gle = GetLastError();
    log_line(s, "hardware presenter MapViewOfFile view=%p gle=%lu", p->view, gle);
    if (!p->view) {
        goto fail;
    }

    wait_result = WaitForSingleObject(p->lock, 3000);
    if (wait_result != WAIT_OBJECT_0) {
        log_line(s, "ERROR: hardware presenter queue lock timeout result=%lu",
                 wait_result);
        goto fail;
    }

    if (queue_read_u32(p->view, 0) != H264_QUEUE_MAGIC) {
        ZeroMemory(p->view, H264_QUEUE_TOTAL_BYTES);
        queue_write_u32(p->view, 0, H264_QUEUE_MAGIC);
        queue_write_u32(p->view, 4, 0);
        queue_write_u32(p->view, 8, 0);
        queue_write_u32(p->view, 0x0c, 0);
        log_line(s, "hardware presenter initialized DIPOQUEUE header");
    } else {
        log_line(s, "hardware presenter reusing DIPOQUEUE write=%lu read=%lu used=%lu refs=%lu",
                 queue_read_u32(p->view, 4),
                 queue_read_u32(p->view, 8),
                 queue_read_u32(p->view, 0x0c),
                 queue_read_u32(p->view, 0x10));
    }
    queue_write_u32(p->view, 0x10, queue_read_u32(p->view, 0x10) + 1);
    ReleaseMutex(p->lock);

    p->frames_written = 0;
    p->write_failures = 0;
    p->first_frame_logged = 0;
    p->opened = 1;
    emit_event(s, CARPLAY_EVENT_HARDWARE_VIDEO, 1, 0, "hardware presenter queue open");
    return 1;

fail:
    log_line(s, "ERROR: hardware presenter open failed gle=%lu", GetLastError());
    hardware_presenter_close(s);
    return 0;
}

static u32 hardware_presenter_padded_size(u32 size)
{
    u32 pad = 4UL - (size & 3UL);
    if (pad == 4UL) {
        pad = 0;
    }
    return size + pad + 4UL;
}

static void hardware_presenter_copy_into_ring(u8 *ring, u32 offset,
                                              const void *data, u32 size)
{
    u32 first;

    if (size == 0) return;
    if (H264_QUEUE_RING_BYTES - offset >= size) {
        CopyMemory(ring + offset, data, size);
        return;
    }

    first = H264_QUEUE_RING_BYTES - offset;
    CopyMemory(ring + offset, data, first);
    CopyMemory(ring, ((const u8 *)data) + first, size - first);
}

static void hardware_presenter_write_record_unlocked(u8 *view,
                                                     const void *data,
                                                     u32 size)
{
    u32 write_offset = queue_read_u32(view, 4);
    u32 payload_offset;
    u32 pad = 4UL - (size & 3UL);

    if (pad == 4UL) {
        pad = 0;
    }
    if (write_offset == H264_QUEUE_RING_BYTES) {
        write_offset = 0;
        queue_write_u32(view, 4, 0);
    }

    payload_offset = H264_QUEUE_DATA_OFFSET + write_offset;
    queue_write_u32(view, payload_offset, size);
    write_offset += 4UL;
    if (write_offset == H264_QUEUE_RING_BYTES) {
        write_offset = 0;
    }

    hardware_presenter_copy_into_ring(view + H264_QUEUE_DATA_OFFSET,
                                      write_offset, data, size);
    write_offset = (write_offset + size + pad) % H264_QUEUE_RING_BYTES;
    queue_write_u32(view, 4, write_offset);
    queue_write_u32(view, 0x0c, queue_read_u32(view, 0x0c) + size + pad + 4UL);
}

static int hardware_presenter_write_frame(CarPlaySession *s,
                                          const u8 *data,
                                          u32 length,
                                          u32 pts_low,
                                          u32 pts_high,
                                          const FrameStats *stats)
{
    HardwareH264Presenter *p;
    u32 header[2];
    u32 required;
    DWORD wait_result;
    int attempt;

    if (!s || !data || length == 0) return 0;
    p = &s->hardware_presenter;
    if (!p->opened && !hardware_presenter_open(s)) {
        InterlockedIncrement(&p->write_failures);
        return 0;
    }

    header[0] = pts_low;
    header[1] = pts_high;
    required = hardware_presenter_padded_size(sizeof(header)) +
               hardware_presenter_padded_size(length);
    if (required > H264_QUEUE_RING_BYTES) {
        log_line(s, "ERROR: hardware presenter frame too large len=%lu required=%lu",
                 length, required);
        InterlockedIncrement(&p->write_failures);
        return 0;
    }

    for (attempt = 0; attempt < 3; ++attempt) {
        wait_result = WaitForSingleObject(p->lock, 20);
        if (wait_result != WAIT_OBJECT_0) {
            log_line(s, "hardware presenter queue lock busy attempt=%d result=%lu",
                     attempt + 1, wait_result);
            continue;
        }

        if (queue_read_u32(p->view, 0) != H264_QUEUE_MAGIC) {
            log_line(s, "hardware presenter queue magic reset detected");
            ZeroMemory(p->view, H264_QUEUE_TOTAL_BYTES);
            queue_write_u32(p->view, 0, H264_QUEUE_MAGIC);
        }

        if (H264_QUEUE_RING_BYTES - queue_read_u32(p->view, 0x0c) >= required) {
            hardware_presenter_write_record_unlocked(p->view, header, sizeof(header));
            hardware_presenter_write_record_unlocked(p->view, data, length);
            ReleaseMutex(p->lock);
            SetEvent(p->data_event);
            InterlockedIncrement(&p->frames_written);
            if (!p->first_frame_logged || stats->have_idr ||
                (p->frames_written % 30L) == 0) {
                p->first_frame_logged = 1;
                log_line(s,
                         "hardware presenter wrote frame=%ld len=%lu pts=%08lx%08lx nals=%lu idr=%lu sps=%lu pps=%lu used=%lu",
                         p->frames_written,
                         length,
                         pts_high,
                         pts_low,
                         stats->nal_count,
                         stats->have_idr,
                         stats->have_sps,
                         stats->have_pps,
                         queue_read_u32(p->view, 0x0c));
            }
            emit_event(s, CARPLAY_EVENT_HARDWARE_VIDEO, 2,
                       (unsigned long)p->frames_written,
                       "hardware presenter frame written");
            return 1;
        }

        log_line(s, "hardware presenter queue full attempt=%d used=%lu required=%lu",
                 attempt + 1, queue_read_u32(p->view, 0x0c), required);
        ReleaseMutex(p->lock);
        WaitForSingleObject(p->data_event, 20);
    }

    InterlockedIncrement(&p->write_failures);
    if (p->write_failures <= 5 || (p->write_failures % 30L) == 0) {
        log_line(s, "ERROR: hardware presenter dropped frame len=%lu failures=%ld",
                 length, p->write_failures);
    }
    return 0;
}

static int capture_h264_frame(void *handle, void *context, const u8 *data,
                              u32 length, u32 pts_low, u32 pts_high)
{
    CarPlaySession *s = g_callback_session;
    FrameStats stats;
    LONG index;
    int plausible;

    if (!s) {
        return 0;
    }

    index = InterlockedIncrement(&s->h264_callbacks);
    analyze_frame(data, length, &stats);
    plausible = frame_is_plausible(data, length, &stats);
    log_line(s, "h264 cb=%ld len=%lu pts=%08lx%08lx avcc=%lu nals=%lu slice=%lu plausible=%d",
             index, length, pts_high, pts_low, stats.valid_avcc, stats.nal_count,
             stats.have_slice, plausible);
    emit_event(s, CARPLAY_EVENT_H264_FRAME, plausible ? 1 : 0, length, "h264 frame");
    if (s->config.h264_frame_callback) {
        s->config.h264_frame_callback(s->config.h264_frame_user,
                                      data,
                                      length,
                                      pts_low,
                                      pts_high,
                                      plausible);
    }

    if (s->config.enable_hardware_h264_presenter) {
        if (plausible) {
            int pushed = hardware_h264_graph_push_avcc(s->hardware_graph,
                                                       data, length,
                                                       pts_low, pts_high);
            if (pushed) {
                unsigned long graph_frames =
                    hardware_h264_graph_frames(s->hardware_graph);
                emit_event(s, CARPLAY_EVENT_HARDWARE_VIDEO, 20,
                           graph_frames,
                           "hardware H264 graph frame pushed");
                if (!s->nvideo_plane_after_first_frame) {
                    s->nvideo_plane_after_first_frame = 1;
                    activate_nvideo_plane(s, "first-frame-pushed");
                }
                if (stats.have_idr && !s->nvideo_plane_after_first_idr) {
                    s->nvideo_plane_after_first_idr = 1;
                    activate_nvideo_plane(s, "first-idr-pushed");
                }
            } else {
                log_line(s, "ERROR: hardware graph push failed cb=%ld len=%lu",
                         index, length);
                emit_event(s, CARPLAY_EVENT_HARDWARE_VIDEO, -20,
                           (unsigned long)index,
                           "hardware H264 graph push failed");
            }
        } else if (index <= 5 || (index % 30L) == 0) {
            log_line(s, "hardware presenter skipped implausible frame cb=%ld len=%lu",
                     index, length);
        }
    }

    if (plausible && s->capture_file != INVALID_HANDLE_VALUE) {
        if (write_avcc_as_annexb(s->capture_file, data, length) &&
            length >= MIN_SAVED_FRAME_BYTES) {
            InterlockedIncrement(&s->saved_frames);
        }
    }

    if (s->original_h264_cb && !s->config.enable_capture_only_ui_stream) {
        if (index <= 5 || (index % 60L) == 0) {
            log_line(s, "forwarding h264 cb=%ld to original DiPO video callback", index);
        }
        return s->original_h264_cb(handle, context, data, length, pts_low, pts_high);
    }
    return 0;
}

static int status_callback(void *handle, void *context, u32 event, u32 code)
{
    CarPlaySession *s = g_callback_session;
    (void)handle;
    (void)context;
    log_line(s, "status cb event=0x%08lx code=0x%08lx", event, code);
    if (event == 0x13) {
        InterlockedExchange(&s->connect_timeout, 1);
        emit_event(s, CARPLAY_EVENT_CONNECT_TIMEOUT, (int)event, code, "connect timeout");
    }
    return 0;
}

static int generic_callback(void *a, void *b, void *c, void *d, void *e, void *f)
{
    CarPlaySession *s = g_callback_session;
    log_line(s, "generic cb a=%p b=%p c=%p d=%p e=%p f=%p", a, b, c, d, e, f);
    return 0;
}

static int ui_stream_callback(void *handle, void *context, u32 state)
{
    CarPlaySession *s = g_callback_session;
    int result = 0;
    log_line(s, "ui stream cb handle=%p ctx=%p state=%lu", handle, context, state);
    emit_event(s, CARPLAY_EVENT_UI_STREAM, (int)state, state, "ui stream");
    if (s && s->config.enable_capture_only_ui_stream) {
        if (s->config.enable_hardware_h264_presenter) {
            if (state == 0) {
                log_line(s, "hardware graph accepts ui stream setup without DiPO source filter");
                activate_nvideo_plane(s, "ui-stream-setup");
                emit_event(s, CARPLAY_EVENT_HARDWARE_VIDEO, 11, 0,
                           "hardware graph ui setup accepted");
            } else if (state == 1) {
                log_line(s, "hardware graph accepts ui stream start without DiPO source filter");
                activate_nvideo_plane(s, "ui-stream-start");
                emit_event(s, CARPLAY_EVENT_HARDWARE_VIDEO, 12, 0,
                           "hardware graph ui start accepted");
            } else if (state == 2) {
                log_line(s, "hardware graph accepts ui stream teardown without DiPO source filter");
                if (s->nvideo_plane_active) {
                    nvideo_plane_deactivate();
                    s->nvideo_plane_active = 0;
                }
                emit_event(s, CARPLAY_EVENT_HARDWARE_VIDEO, 13, 0,
                           "hardware graph ui teardown accepted");
            } else {
                log_line(s, "hardware graph leaving ui stream state=%lu to capture handler",
                         state);
            }
        }
        if (state == 3 && s->dipo_force_keyframe) {
            result = s->dipo_force_keyframe(handle);
            log_line(s, "capture-only force_keyframe result=%d", result);
        }
        return 0;
    }
    if (s && s->adapter_ui_stream) {
        result = s->adapter_ui_stream(handle, context, state);
        log_line(s, "DiPOAdapterUIStream returned %d for state=%lu", result, state);
    }
    return result;
}

static int audio_input_callback(void *handle, void *context, u32 state, void *arg3, void *arg4)
{
    CarPlaySession *s = g_callback_session;
    int result = 0;
    log_line(s, "audio input cb state=%lu", state);
    if (s && s->adapter_audio_input) {
        result = s->adapter_audio_input(handle, context, state, arg3, arg4);
        log_line(s, "DiPOAdapterAudioInputStream returned %d", result);
    }
    return result;
}

static int audio_output_callback(void *handle, void *context, u32 state, void *arg3, void *arg4)
{
    CarPlaySession *s = g_callback_session;
    int result = 0;
    log_line(s, "audio output cb state=%lu", state);
    if (s && s->adapter_audio_output) {
        result = s->adapter_audio_output(handle, context, state, arg3, arg4);
        log_line(s, "DiPOAdapterAudioOutputStream returned %d", result);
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
    callbacks->slot[0] = (void *)status_callback;
    callbacks->slot[2] = (void *)generic_callback;
    callbacks->slot[3] = (void *)ui_stream_callback;
    callbacks->slot[5] = (void *)audio_input_callback;
    callbacks->slot[6] = (void *)audio_output_callback;
    callbacks->slot[16] = (void *)generic_callback;
}

static void init_platform(CarPlaySession *s, AdapterPlatformInfo *platform)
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

    ZeroMemory(platform, sizeof(*platform));
    ZeroMemory(s->audio_formats, sizeof(s->audio_formats));
    ZeroMemory(s->audio_latencies, sizeof(s->audio_latencies));
    ZeroMemory(s->resource_table, sizeof(s->resource_table));
    ZeroMemory(s->app_state_table, sizeof(s->app_state_table));

    for (i = 0; i < ARRAYSIZE(formats); i++) {
        u32 *row = &s->audio_formats[i * 11];
        row[0] = formats[i].stream_type;
        row[1] = formats[i].input_formats;
        row[2] = formats[i].output_formats;
        strncpy((char *)&row[3], formats[i].audio_type, 31);
    }
    for (i = 0; i < ARRAYSIZE(latencies); i++) {
        u32 *row = &s->audio_latencies[i * 8];
        row[0] = latencies[i][0];
        row[1] = latencies[i][1];
        row[2] = latencies[i][2];
        row[3] = latencies[i][3];
        row[4] = latencies[i][4];
        row[5] = latencies[i][5];
        row[6] = latencies[i][6];
    }

    s->app_state_table[0] = 1;
    s->app_state_table[2] = 0xffffffffUL;
    s->app_state_table[3] = 2;
    s->app_state_table[6] = 3;
    s->resource_table[0] = 1;
    s->resource_table[1] = 1;
    s->resource_table[2] = 100;
    s->resource_table[3] = 100;
    s->resource_table[4] = 100;
    s->resource_table[6] = 2;
    s->resource_table[7] = 1;
    s->resource_table[8] = 100;
    s->resource_table[9] = 100;
    s->resource_table[10] = 100;
    s->bluetooth_ids[0] = cfg_str(s->config.device_id, "bc:75:36:3d:95:92");

    platform->word[0x00] = 0x00f585e8;
    platform->word[0x01] = (u32)s->audio_formats;
    platform->word[0x02] = 8;
    platform->word[0x03] = (u32)s->bluetooth_ids;
    platform->word[0x04] = 1;
    platform->word[0x05] = (u32)cfg_str(s->config.device_id, "bc:75:36:3d:95:92");
    platform->word[0x08] = (u32)"CarPlay";
    platform->word[0x0a] = (u32)cfg_str(s->config.os_info, "Windows CE version 7.00");
    platform->word[0x0b] = (u32)cfg_str(s->config.mac_address, "00:26:92:FF:2D:04");
    platform->word[0x0e] = (u32)s->app_state_table;
    platform->word[0x0f] = 3;
    platform->word[0x10] = (u32)s->resource_table;
    platform->word[0x11] = 2;
    platform->word[0x13] = s->config.display_width;
    platform->word[0x14] = s->config.display_height;
    platform->word[0x15] = s->config.display_physical_width;
    platform->word[0x16] = s->config.display_physical_height;
    platform->word[0x17] = 8;
    platform->word[0x18] = 60;
    platform->word[0x1f] = (u32)"CarPlay";
    platform->word[0x23] = (u32)s->audio_latencies;
    platform->word[0x24] = 12;
    platform->word[0x25] = (u32)cfg_str(s->config.device_id, "bc:75:36:3d:95:92");
    platform->word[0x29] = (u32)cfg_str(s->config.device_model, "Volvo V60");
    platform->word[0x2a] = (u32)cfg_str(s->config.manufacturer, "Volvo Car Corporation");
    platform->word[0x2b] = (u32)cfg_str(s->config.firmware, "9.54.02");
    platform->word[0x2c] = (u32)cfg_str(s->config.hardware, "1.0.00");
}

static int patch_h264_callback(CarPlaySession *s)
{
    DipoClientHandlePatchView *h = (DipoClientHandlePatchView *)s->dipo_handle;
    DipoCallbackTablePatchView *callbacks;
    if (!h || !h->callbacks_copy) {
        log_line(s, "ERROR: bad handle/callback copy handle=%p", s->dipo_handle);
        return 0;
    }
    callbacks = (DipoCallbackTablePatchView *)h->callbacks_copy;
    if (!callbacks->h264_cb) {
        log_line(s, "ERROR: copied H264 callback is null callbacks=%p", callbacks);
        return 0;
    }
    s->original_h264_cb = callbacks->h264_cb;
    callbacks->h264_cb = capture_h264_frame;
    log_line(s, "patched h264 callback old=%p new=%p", s->original_h264_cb, capture_h264_frame);
    return 1;
}

static int initialize_log(CarPlaySession *s)
{
    const wchar_t *log_path = s->config.log_path ? s->config.log_path : L"\\Temp\\sensus_carplay.log";
    s->log_file = CreateFileW(log_path, GENERIC_WRITE, FILE_SHARE_READ,
                              NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (s->config.enable_h264_capture) {
        const wchar_t *cap_path = s->config.capture_path ? s->config.capture_path : L"\\Temp\\sensus_carplay.annexb.h264";
        s->capture_file = CreateFileW(cap_path, GENERIC_WRITE, FILE_SHARE_READ,
                                      NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    }
    return s->log_file != INVALID_HANDLE_VALUE;
}

static void ipi_subscribe_ip_network_status(CarPlaySession *s)
{
    int err;
    if (!s->ipi_subscribe_ip_network_status) {
        log_line(s, "IPI SubscribeIPNetworkStatus unavailable");
        return;
    }
    err = s->ipi_subscribe_ip_network_status();
    log_line(s, "IPI_Communicator::SubscribeIPNetworkStatus err=%d", err);
}

static int ipi_initialize_dipo_endpoint(CarPlaySession *s)
{
    void *external = s->ipi_dipo_endpoint;
    void *unknown_extif = s->ipi_dipo_endpoint + 0x270;
    void *dipo_extif = s->ipi_dipo_endpoint + 0x288;
    void *unknown_parser = s->ipi_dipo_endpoint + 0x274;
    void *dipo_parser = s->ipi_dipo_endpoint + 0x28c;
    void *communicator;

    if (!s->ipi_external_ctor || !s->ipi_unknown_extif_ctor ||
        !s->ipi_dipo_extif_ctor || !s->ipi_external_initialize ||
        !s->ipi_external_register_proxy || !s->ipi_external_register_msg_parser ||
        !s->ipi_external_start_msg_wait || !s->ipi_communicator_get_instance) {
        log_line(s, "IPI endpoint unavailable");
        return 0;
    }

    ZeroMemory(s->ipi_dipo_endpoint, sizeof(s->ipi_dipo_endpoint));
    s->ipi_external_ctor(external, 0x8000, 0x2000);
    s->ipi_unknown_extif_ctor(unknown_extif);
    s->ipi_dipo_extif_ctor(dipo_extif);
    communicator = s->ipi_communicator_get_instance();
    log_line(s, "IPI endpoint communicator=%p", communicator);
    if (!communicator) {
        return 0;
    }
    s->ipi_external_register_proxy(external, communicator);
    s->ipi_external_register_msg_parser(external, unknown_parser);
    s->ipi_external_register_msg_parser(external, dipo_parser);
    s->ipi_external_initialize(external);
    s->ipi_external_start_msg_wait(external, L"DiPO");
    Sleep(250);
    log_line(s, "IPI endpoint ready");
    return 1;
}

static void ipi_setup_fncmva1_service(CarPlaySession *s, const char *phase)
{
    u8 nstring_storage[0x80];
    u32 setup_info = 0;
    unsigned short service_id = 0;
    int err;

    if (!s->ipi_setup_service || !s->nstring_ctor_ansi || !s->nstring_dtor) {
        log_line(s, "IPI SetUpService unavailable phase=%s", phase);
        return;
    }

    ZeroMemory(nstring_storage, sizeof(nstring_storage));
    s->nstring_ctor_ansi(nstring_storage, "FNCMVA1");
    err = s->ipi_setup_service(0x23, &service_id, nstring_storage, &setup_info);
    log_line(s, "IPI_Communicator::SetUpService phase=%s adapter=FNCMVA1 err=%d service_id=0x%04x setup=0x%08lx",
             phase, err, service_id, setup_info);
    s->nstring_dtor(nstring_storage);
}

static void ipi_request_startup_carplay(CarPlaySession *s, const char *phase)
{
    int err;
    if (!s->ipi_request_startup_carplay) {
        log_line(s, "IPI_HMIManager::RequestStartUpCarPlayEvent unavailable phase=%s", phase);
        return;
    }
    err = s->ipi_request_startup_carplay();
    log_line(s, "IPI_HMIManager::RequestStartUpCarPlayEvent phase=%s err=%d", phase, err);
}

static int load_libraries(CarPlaySession *s)
{
    NAppInstanceSetHandleFn set_handle;
    VoidCtorFn ndev_ctor;
    VoidMethodFn ndev_initialize;

    s->nstandard_dll = LoadLibraryW(L"NStandardLib.dll");
    log_line(s, "LoadLibrary NStandardLib=%p gle=%lu", s->nstandard_dll, GetLastError());
    if (s->nstandard_dll) {
        set_handle = (NAppInstanceSetHandleFn)GetProcAddressW(s->nstandard_dll, L"?SetHandle@NAppInstance@@SAXPAUHINSTANCE__@@@Z");
        if (set_handle) {
            set_handle(GetModuleHandleW(NULL));
            log_line(s, "NAppInstance::SetHandle called");
        }
        s->nstring_ctor_ansi = (NStringCtorAnsiFn)GetProcAddressW(s->nstandard_dll, L"??0NString@@QAA@PBD@Z");
        s->nstring_dtor = (NStringDtorFn)GetProcAddressW(s->nstandard_dll, L"??1NString@@UAA@XZ");
    }

    s->ipilib_dll = LoadLibraryW(L"IPILib.dll");
    log_line(s, "LoadLibrary IPILib=%p gle=%lu", s->ipilib_dll, GetLastError());
    if (s->ipilib_dll) {
        s->ipi_subscribe_ip_network_status = (IpiSubscribeIPNetworkStatusFn)GetProcAddressW(s->ipilib_dll, L"?SubscribeIPNetworkStatus@IPI_Communicator@@SA?AW4IPI_RESULT@@XZ");
        s->ipi_setup_service = (IpiSetUpServiceFn)GetProcAddressW(s->ipilib_dll, L"?SetUpService@IPI_Communicator@@SA?AW4IPI_RESULT@@JPAGAAVNString@@AAUIPI_COM_SETUP_SERVICEINFO@@@Z");
        s->ipi_request_startup_carplay = (IpiRequestStartUpCarPlayFn)GetProcAddressW(s->ipilib_dll, L"?RequestStartUpCarPlayEvent@IPI_HMIManager@@SA?AW4IPI_RESULT@@XZ");
        s->ipi_external_ctor = (IpiExternalCtorFn)GetProcAddressW(s->ipilib_dll, L"??0IPI_ExternalInterface@@QAA@HH@Z");
        s->ipi_external_initialize = (IpiExternalVoidFn)GetProcAddressW(s->ipilib_dll, L"?Initialize@IPI_ExternalInterface@@UAAXXZ");
        s->ipi_external_register_proxy = (IpiExternalRegisterFn)GetProcAddressW(s->ipilib_dll, L"?RegisterProxy@IPI_ExternalInterface@@UAAXPAVIPI_Core@@@Z");
        s->ipi_external_register_msg_parser = (IpiExternalRegisterFn)GetProcAddressW(s->ipilib_dll, L"?RegisterMsgParser@IPI_ExternalInterface@@UAAXPAVIPI_ExtIFMsgParser@@@Z");
        s->ipi_external_start_msg_wait = (IpiExternalStartMsgWaitFn)GetProcAddressW(s->ipilib_dll, L"?StartMsgWait@IPI_ExternalInterface@@UAAXPB_W@Z");
        s->ipi_unknown_extif_ctor = (IpiExtIfCtorFn)GetProcAddressW(s->ipilib_dll, L"??0IPI_UnknownExtIF@@IAA@XZ");
        s->ipi_dipo_extif_ctor = (IpiExtIfCtorFn)GetProcAddressW(s->ipilib_dll, L"??0IPI_DiPOExtIF@@IAA@XZ");
        s->ipi_communicator_get_instance = (IpiCommunicatorGetInstanceFn)GetProcAddressW(s->ipilib_dll, L"?GetInstance@IPI_Communicator@@CAPAV1@XZ");
    }

    s->ndevice_dll = LoadLibraryW(L"NDeviceLib.dll");
    log_line(s, "LoadLibrary NDeviceLib=%p gle=%lu", s->ndevice_dll, GetLastError());
    if (s->ndevice_dll) {
        ndev_ctor = (VoidCtorFn)GetProcAddressW(s->ndevice_dll, L"??0NDeviceLibInitializer@@QAA@XZ");
        ndev_initialize = (VoidMethodFn)GetProcAddressW(s->ndevice_dll, L"?Initialize@NDeviceLibInitializer@@QAAXXZ");
        if (ndev_ctor && ndev_initialize) {
            ZeroMemory(s->ndevice_initializer, sizeof(s->ndevice_initializer));
            ndev_ctor(s->ndevice_initializer);
            ndev_initialize(s->ndevice_initializer);
            log_line(s, "NDeviceLibInitializer::Initialize returned");
        }
    }

    s->client_dll = LoadLibraryW(L"\\SD2\\APL\\DipoClient.dll");
    log_line(s, "LoadLibrary DipoClient=%p gle=%lu", s->client_dll, GetLastError());
    if (!s->client_dll) return 0;

    s->adapter_dll = LoadLibraryW(L"\\SD2\\APL\\DiPOAdapter_real.dll");
    log_line(s, "LoadLibrary DiPOAdapter_real=%p gle=%lu", s->adapter_dll, GetLastError());
    if (!s->adapter_dll) {
        s->adapter_dll = LoadLibraryW(L"\\SD2\\APL\\DiPOAdapter.dll");
        log_line(s, "LoadLibrary DiPOAdapter fallback=%p gle=%lu", s->adapter_dll, GetLastError());
    }
    if (!s->adapter_dll) return 0;

    s->adapter_terminate = (DiPOAdapterTerminateFn)resolve_required(s, s->adapter_dll, L"DiPOAdapterTerminate");
    s->adapter_ui_stream = (DiPOAdapterStream3Fn)resolve_required(s, s->adapter_dll, L"DiPOAdapterUIStream");
    s->adapter_audio_input = (DiPOAdapterStream5Fn)resolve_required(s, s->adapter_dll, L"DiPOAdapterAudioInputStream");
    s->adapter_audio_output = (DiPOAdapterStream5Fn)resolve_required(s, s->adapter_dll, L"DiPOAdapterAudioOutputStream");
    s->dipo_hmi_notify = (DipoHmiNotifyFn)resolve_required(s, s->client_dll, L"dipo_hmi_notify");
    s->dipo_force_keyframe = (DipoForceKeyframeFn)resolve_required(s, s->client_dll, L"dipo_command_force_keyframe");
    s->dipo_update_info = (DipoUpdateInfoFn)GetProcAddressW(s->client_dll, L"dipo_update_info");
    s->dipo_register_hid = (DipoRegisterHidFn)GetProcAddressW(s->client_dll, L"dipo_register_hid");
    return s->adapter_terminate && s->adapter_ui_stream &&
           s->adapter_audio_input && s->adapter_audio_output &&
           s->dipo_hmi_notify && s->dipo_force_keyframe;
}

static int register_virtual_hid_devices(CarPlaySession *s)
{
    int err_touch;
    int err_buttons;
    if (!s->dipo_register_hid) {
        log_line(s, "dipo_register_hid unavailable");
        return 0;
    }
    err_touch = s->dipo_register_hid(s->dipo_handle, "Virtual Touch Screen",
                                     "6c7f70b2-a5d3-4e60-88f6-c7ff4cd52394",
                                     cfg_str(s->config.device_id, "bc:75:36:3d:95:92"),
                                     k_hid_touch_screen_desc, sizeof(k_hid_touch_screen_desc),
                                     0, 0, 0, 0);
    err_buttons = s->dipo_register_hid(s->dipo_handle, "Virtual Consumer Buttons",
                                       "2a2daa15-c270-45f1-a46a-bed21849f2de",
                                       cfg_str(s->config.device_id, "bc:75:36:3d:95:92"),
                                       k_hid_consumer_buttons_desc, sizeof(k_hid_consumer_buttons_desc),
                                       0, 0, 0, 0);
    log_line(s, "dipo_register_hid touch=%d consumer=%d", err_touch, err_buttons);
    return err_touch == 0 && err_buttons == 0;
}

static u32 dipo_handle_state(void *handle)
{
    if (!handle) return 0xffffffffUL;
    return *((u32 *)(((u8 *)handle) + 0x68));
}

static void *dipo_handle_session(void *handle)
{
    if (!handle) return NULL;
    return *((void **)(((u8 *)handle) + 0x04));
}

static void update_runtime_info_once(CarPlaySession *s, int *did_update)
{
    int err;
    if (*did_update || !s->dipo_update_info) return;
    if (dipo_handle_state(s->dipo_handle) != 2 || dipo_handle_session(s->dipo_handle) == NULL) return;
    err = s->dipo_update_info(s->dipo_handle, cfg_str(s->config.device_name, "CarPlay"),
                              s->app_state_table, 3, s->resource_table, 2,
                              "CarPlay", s->bluetooth_ids, 1, 0, 0);
    log_line(s, "dipo_update_info runtime err=%d", err);
    *did_update = 1;
}

static DWORD WINAPI worker_thread(void *arg)
{
    CarPlaySession *s = (CarPlaySession *)arg;
    AdapterPlatformInfo platform;
    DipoCallbacks callbacks;
    DiPOAdapterInitializeFn adapter_initialize;
    DWORD last_keyframe = 0;
    int did_runtime_update = 0;
    int err;

    g_callback_session = s;
    s->start_tick = GetTickCount();
    initialize_log(s);
    set_status(s, CARPLAY_STATUS_STARTING, "starting");
    log_line(s, "sensus-carplay backend start native_video=%d capture_only=%d hardware_presenter=%d carplay=%lux%lu physical=%lux%lu player_rect=%lu,%lu,%lux%lu",
             s->config.use_native_video,
             s->config.enable_capture_only_ui_stream,
             s->config.enable_hardware_h264_presenter,
             s->config.display_width,
             s->config.display_height,
             s->config.display_physical_width,
             s->config.display_physical_height,
             s->config.player_x,
             s->config.player_y,
             s->config.player_width,
             s->config.player_height);

    if (!load_libraries(s)) {
        set_status(s, CARPLAY_STATUS_ERROR, "library load failed");
        goto cleanup;
    }

    if (s->config.enable_ipi_endpoint && !ipi_initialize_dipo_endpoint(s)) {
        set_status(s, CARPLAY_STATUS_ERROR, "ipi endpoint failed");
        goto cleanup;
    }
    if (s->config.enable_hmi_startup) {
        ipi_request_startup_carplay(s, "startup");
    }
    if (s->config.enable_ipi_setup) {
        ipi_subscribe_ip_network_status(s);
        ipi_setup_fncmva1_service(s, "before-adapter-init");
    }

    adapter_initialize = (DiPOAdapterInitializeFn)resolve_required(s, s->adapter_dll, L"DiPOAdapterInitialize");
    if (!adapter_initialize) {
        set_status(s, CARPLAY_STATUS_ERROR, "DiPOAdapterInitialize unavailable");
        goto cleanup;
    }
    init_platform(s, &platform);
    init_callbacks(&callbacks);
    err = adapter_initialize(&platform, &callbacks, NULL, &s->dipo_handle, 4);
    log_line(s, "DiPOAdapterInitialize err=%d handle=%p", err, s->dipo_handle);
    if (err != 0 || !s->dipo_handle) {
        set_status(s, CARPLAY_STATUS_ERROR, "DiPOAdapterInitialize failed");
        goto cleanup;
    }
    if (s->config.enable_ipi_setup) {
        ipi_setup_fncmva1_service(s, "after-adapter-init");
    }
    if (s->config.enable_h264_capture || s->config.enable_capture_only_ui_stream) {
        if (!patch_h264_callback(s)) {
            set_status(s, CARPLAY_STATUS_ERROR, "H264 callback patch failed");
            goto cleanup;
        }
    }
    if (s->config.enable_hardware_h264_presenter) {
        s->hardware_graph = hardware_h264_graph_create();
        if (!s->hardware_graph ||
            !hardware_h264_graph_open(s->hardware_graph,
                                      s->config.display_width,
                                      s->config.display_height)) {
            set_status(s, CARPLAY_STATUS_ERROR, "hardware H264 graph open failed");
            goto cleanup;
        }
        emit_event(s, CARPLAY_EVENT_HARDWARE_VIDEO, 10, 0,
                   "hardware H264 graph open");
        activate_nvideo_plane(s, "hardware-graph-open");
    }
    register_virtual_hid_devices(s);

#if SPA_ENABLE_DIPO_HMI_NOTIFY_START
    err = s->dipo_hmi_notify(s->dipo_handle, 0);
    log_line(s, "dipo_hmi_notify START err=%d", err);
    if (err != 0) {
        set_status(s, CARPLAY_STATUS_ERROR, "dipo_hmi_notify START failed");
        goto cleanup;
    }
    s->dipo_hmi_started = 1;
#else
    log_line(s, "dipo_hmi_notify START skipped for video overlay isolation");
#endif
    set_status(s, CARPLAY_STATUS_WAITING_FOR_PHONE, "waiting for phone");

    while (WaitForSingleObject(s->stop_event, 250) == WAIT_TIMEOUT) {
        DWORD elapsed = GetTickCount() - s->start_tick;
        update_runtime_info_once(s, &did_runtime_update);
        if (dipo_handle_state(s->dipo_handle) == 2 && dipo_handle_session(s->dipo_handle) != NULL) {
            if (carplay_session_get_status(s) != CARPLAY_STATUS_RUNNING) {
                set_status(s, CARPLAY_STATUS_RUNNING, "running");
            }
            if (s->dipo_force_keyframe && GetTickCount() - last_keyframe > 10000UL) {
                err = s->dipo_force_keyframe(s->dipo_handle);
                log_line(s, "force_keyframe err=%d", err);
                last_keyframe = GetTickCount();
            }
        }
        if (s->connect_timeout) {
            if (s->config.enable_h264_capture || s->config.enable_capture_only_ui_stream) {
                log_line(s, "connect timeout ignored in H264 lab mode; continuing to wait");
                s->connect_timeout = 0;
                set_status(s, CARPLAY_STATUS_WAITING_FOR_PHONE, "waiting for phone after connect timeout");
            } else {
                set_status(s, CARPLAY_STATUS_ERROR, "connect timeout");
                break;
            }
        }
        if (s->config.target_capture_frames != 0 &&
            (unsigned long)s->saved_frames >= s->config.target_capture_frames) {
            set_status(s, CARPLAY_STATUS_STOPPED, "target capture frames reached");
            break;
        }
        if (s->config.timeout_ms != 0 && elapsed > s->config.timeout_ms) {
            set_status(s, CARPLAY_STATUS_ERROR, "timeout");
            break;
        }
    }

cleanup:
    set_status(s, CARPLAY_STATUS_STOPPING, "stopping");
    if (s->dipo_handle) {
        if (s->dipo_hmi_notify && s->dipo_hmi_started) {
            err = s->dipo_hmi_notify(s->dipo_handle, 1);
            log_line(s, "dipo_hmi_notify STOP err=%d", err);
            s->dipo_hmi_started = 0;
        } else {
            log_line(s, "dipo_hmi_notify STOP skipped; start was not sent");
        }
        if (s->adapter_terminate) {
            err = s->adapter_terminate(&s->dipo_handle);
            log_line(s, "DiPOAdapterTerminate err=%d", err);
        }
        s->dipo_handle = NULL;
    }
    log_line(s, "backend exit saved_frames=%ld callbacks=%ld", s->saved_frames, s->h264_callbacks);
    set_status(s, CARPLAY_STATUS_STOPPED, "stopped");
    if (s->nvideo_plane_active) {
        nvideo_plane_deactivate();
        s->nvideo_plane_active = 0;
    }
    hardware_h264_graph_destroy(s->hardware_graph);
    s->hardware_graph = NULL;
    hardware_presenter_close(s);
    if (s->capture_file != INVALID_HANDLE_VALUE) {
        CloseHandle(s->capture_file);
        s->capture_file = INVALID_HANDLE_VALUE;
    }
    if (s->log_file != INVALID_HANDLE_VALUE) {
        CloseHandle(s->log_file);
        s->log_file = INVALID_HANDLE_VALUE;
    }
    g_callback_session = NULL;
    return 0;
}

void carplay_config_init_defaults(CarPlayConfig *config)
{
    if (!config) return;
    ZeroMemory(config, sizeof(*config));
    config->display_width = DEFAULT_DISPLAY_WIDTH;
    config->display_height = DEFAULT_DISPLAY_HEIGHT;
    config->display_physical_width = DEFAULT_DISPLAY_PHYSICAL_WIDTH;
    config->display_physical_height = DEFAULT_DISPLAY_PHYSICAL_HEIGHT;
    config->player_x = 0;
    config->player_y = 0;
    config->player_width = DEFAULT_DISPLAY_WIDTH;
    config->player_height = DEFAULT_DISPLAY_HEIGHT;
    config->device_id = "bc:75:36:3d:95:92";
    config->device_name = "CarPlay";
    config->device_model = "Volvo V60";
    config->manufacturer = "Volvo Car Corporation";
    config->os_info = "Windows CE version 7.00";
    config->mac_address = "00:26:92:FF:2D:04";
    config->firmware = "9.54.02";
    config->hardware = "1.0.00";
    config->log_path = L"\\Temp\\sensus_carplay.log";
    config->capture_path = L"\\Temp\\sensus_carplay.annexb.h264";
    config->use_native_video = 1;
    config->enable_capture_only_ui_stream = 0;
    config->enable_h264_capture = 0;
    config->enable_hardware_h264_presenter = 0;
    config->enable_ipi_endpoint = 1;
    config->enable_hmi_startup = 1;
    config->enable_ipi_setup = 1;
    config->timeout_ms = 0;
    config->target_capture_frames = 0;
    config->h264_frame_callback = NULL;
    config->h264_frame_user = NULL;
}

CarPlaySession *carplay_session_create(const CarPlayConfig *config)
{
    CarPlaySession *s = (CarPlaySession *)LocalAlloc(LPTR, sizeof(CarPlaySession));
    CarPlayConfig defaults;
    if (!s) return NULL;
    carplay_config_init_defaults(&defaults);
    s->config = config ? *config : defaults;
    if (!config) {
        s->config = defaults;
    }
    s->status = CARPLAY_STATUS_IDLE;
    s->log_file = INVALID_HANDLE_VALUE;
    s->capture_file = INVALID_HANDLE_VALUE;
    s->stop_event = CreateEventW(NULL, TRUE, FALSE, NULL);
    if (!s->stop_event) {
        LocalFree(s);
        return NULL;
    }
    return s;
}

int carplay_session_start(CarPlaySession *session)
{
    DWORD thread_id;
    if (!session) return 0;
    if (session->worker) return 1;
    ResetEvent(session->stop_event);
    session->worker = CreateThread(NULL, 0, worker_thread, session, 0, &thread_id);
    return session->worker != NULL;
}

void carplay_session_stop(CarPlaySession *session)
{
    if (!session) return;
    if (session->stop_event) {
        SetEvent(session->stop_event);
    }
    if (session->worker) {
        WaitForSingleObject(session->worker, 10000);
        CloseHandle(session->worker);
        session->worker = NULL;
    }
}

void carplay_session_destroy(CarPlaySession *session)
{
    if (!session) return;
    carplay_session_stop(session);
    if (session->stop_event) {
        CloseHandle(session->stop_event);
        session->stop_event = NULL;
    }
    LocalFree(session);
}

CarPlayStatus carplay_session_get_status(const CarPlaySession *session)
{
    if (!session) return CARPLAY_STATUS_ERROR;
    return (CarPlayStatus)session->status;
}

int carplay_session_get_last_error(const CarPlaySession *session)
{
    return session ? (int)session->last_error : 0;
}

unsigned long carplay_session_get_h264_callbacks(const CarPlaySession *session)
{
    return session ? (unsigned long)session->h264_callbacks : 0;
}

unsigned long carplay_session_get_saved_frames(const CarPlaySession *session)
{
    return session ? (unsigned long)session->saved_frames : 0;
}

int carplay_session_request_keyframe(CarPlaySession *session)
{
    if (!session || !session->dipo_force_keyframe || !session->dipo_handle) {
        return 0;
    }
    return session->dipo_force_keyframe(session->dipo_handle) == 0;
}
