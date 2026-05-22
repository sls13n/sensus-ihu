#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <objbase.h>
#include <stdio.h>
#include <stdarg.h>
#include <stddef.h>
#include <wchar.h>

#include "hardware_h264_graph.h"

#ifndef E_POINTER
#define E_POINTER ((HRESULT)0x80004003L)
#endif
#ifndef E_NOTIMPL
#define E_NOTIMPL ((HRESULT)0x80004001L)
#endif
#ifndef VFW_E_TYPE_NOT_ACCEPTED
#define VFW_E_TYPE_NOT_ACCEPTED ((HRESULT)0x8004022AL)
#endif
#ifndef VFW_E_ALREADY_CONNECTED
#define VFW_E_ALREADY_CONNECTED ((HRESULT)0x80040204L)
#endif
#ifndef VFW_E_NOT_CONNECTED
#define VFW_E_NOT_CONNECTED ((HRESULT)0x80040209L)
#endif
#ifndef VFW_E_NO_MORE_ITEMS
#define VFW_E_NO_MORE_ITEMS ((HRESULT)0x80040201L)
#endif
#ifndef RPC_E_CHANGED_MODE
#define RPC_E_CHANGED_MODE ((HRESULT)0x80010106L)
#endif

#ifndef SPA_ENABLE_DIRECT_RENDERER_CONNECT
#define SPA_ENABLE_DIRECT_RENDERER_CONNECT 1
#endif
#ifndef SPA_ENABLE_GRAPH_MEDIA_CONTROL
#define SPA_ENABLE_GRAPH_MEDIA_CONTROL 0
#endif

typedef LONGLONG REFERENCE_TIME;
typedef HRESULT (WINAPI *DllRegisterServerFn)(void);

typedef enum PinDirection {
    PINDIR_INPUT = 0,
    PINDIR_OUTPUT = 1
} PinDirection;

typedef struct IBaseFilterLike IBaseFilterLike;
typedef struct IPinLike IPinLike;
typedef struct IEnumPinsLike IEnumPinsLike;
typedef struct IEnumMediaTypesLike IEnumMediaTypesLike;
typedef struct IMemInputPinLike IMemInputPinLike;
typedef struct IMediaSampleLike IMediaSampleLike;
typedef struct IGraphBuilderLike IGraphBuilderLike;
typedef struct IMediaControlLike IMediaControlLike;
typedef struct IVideoWindowLike IVideoWindowLike;

typedef IBaseFilterLike* (*DipoCreateH264SourceFn)(LONG*);
typedef int (*DipoInitializeH264BufferFn)(void);
typedef int (*DipoSendH264ToSourceFilterFn)(const void*, unsigned long,
                                            unsigned long, unsigned long);
typedef int (*DipoUninitializeH264BufferFn)(void);
typedef void* (*AllocPhysMemFn)(DWORD, DWORD, DWORD, DWORD, DWORD*);
typedef BOOL (*FreePhysMemFn)(void*);
typedef BOOL (*CacheRangeFlushFn)(void*, DWORD, DWORD);
typedef BOOL (WINAPI *PhysicalMemoryIoControlFn)(DWORD, DWORD, void*, DWORD,
                                                 void*, DWORD, DWORD*);
typedef HANDLE (WINAPI *LoadKernelLibraryFn)(LPCWSTR);

typedef struct AMMediaType {
    GUID majortype;
    GUID subtype;
    BOOL bFixedSizeSamples;
    BOOL bTemporalCompression;
    ULONG lSampleSize;
    GUID formattype;
    IUnknown* pUnk;
    ULONG cbFormat;
    BYTE* pbFormat;
} AMMediaType;

typedef struct VideoInfoHeader {
    RECT rcSource;
    RECT rcTarget;
    DWORD dwBitRate;
    DWORD dwBitErrorRate;
    REFERENCE_TIME AvgTimePerFrame;
    BITMAPINFOHEADER bmiHeader;
} VideoInfoHeader;

typedef struct VideoInfoHeader2 {
    RECT rcSource;
    RECT rcTarget;
    DWORD dwBitRate;
    DWORD dwBitErrorRate;
    REFERENCE_TIME AvgTimePerFrame;
    DWORD dwInterlaceFlags;
    DWORD dwCopyProtectFlags;
    DWORD dwPictAspectRatioX;
    DWORD dwPictAspectRatioY;
    DWORD dwControlFlags;
    DWORD dwReserved2;
    BITMAPINFOHEADER bmiHeader;
} VideoInfoHeader2;

typedef struct PinInfoLike {
    IBaseFilterLike* pFilter;
    PinDirection dir;
    WCHAR achName[128];
} PinInfoLike;

typedef struct IBaseFilterVtbl {
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(IBaseFilterLike*, REFIID, void**);
    ULONG (STDMETHODCALLTYPE *AddRef)(IBaseFilterLike*);
    ULONG (STDMETHODCALLTYPE *Release)(IBaseFilterLike*);
    HRESULT (STDMETHODCALLTYPE *GetClassID)(IBaseFilterLike*, CLSID*);
    HRESULT (STDMETHODCALLTYPE *Stop)(IBaseFilterLike*);
    HRESULT (STDMETHODCALLTYPE *Pause)(IBaseFilterLike*);
    HRESULT (STDMETHODCALLTYPE *Run)(IBaseFilterLike*, REFERENCE_TIME);
    HRESULT (STDMETHODCALLTYPE *GetState)(IBaseFilterLike*, DWORD, DWORD*);
    HRESULT (STDMETHODCALLTYPE *SetSyncSource)(IBaseFilterLike*, void*);
    HRESULT (STDMETHODCALLTYPE *GetSyncSource)(IBaseFilterLike*, void**);
    HRESULT (STDMETHODCALLTYPE *EnumPins)(IBaseFilterLike*, IEnumPinsLike**);
    HRESULT (STDMETHODCALLTYPE *FindPin)(IBaseFilterLike*, LPCWSTR, IPinLike**);
    HRESULT (STDMETHODCALLTYPE *QueryFilterInfo)(IBaseFilterLike*, void*);
    HRESULT (STDMETHODCALLTYPE *JoinFilterGraph)(IBaseFilterLike*, void*, LPCWSTR);
    HRESULT (STDMETHODCALLTYPE *QueryVendorInfo)(IBaseFilterLike*, LPWSTR*);
} IBaseFilterVtbl;

struct IBaseFilterLike {
    const IBaseFilterVtbl* lpVtbl;
};

typedef struct IPinVtbl {
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(IPinLike*, REFIID, void**);
    ULONG (STDMETHODCALLTYPE *AddRef)(IPinLike*);
    ULONG (STDMETHODCALLTYPE *Release)(IPinLike*);
    HRESULT (STDMETHODCALLTYPE *Connect)(IPinLike*, IPinLike*, const AMMediaType*);
    HRESULT (STDMETHODCALLTYPE *ReceiveConnection)(IPinLike*, IPinLike*, const AMMediaType*);
    HRESULT (STDMETHODCALLTYPE *Disconnect)(IPinLike*);
    HRESULT (STDMETHODCALLTYPE *ConnectedTo)(IPinLike*, IPinLike**);
    HRESULT (STDMETHODCALLTYPE *ConnectionMediaType)(IPinLike*, AMMediaType*);
    HRESULT (STDMETHODCALLTYPE *QueryPinInfo)(IPinLike*, PinInfoLike*);
    HRESULT (STDMETHODCALLTYPE *QueryDirection)(IPinLike*, PinDirection*);
    HRESULT (STDMETHODCALLTYPE *QueryId)(IPinLike*, LPWSTR*);
    HRESULT (STDMETHODCALLTYPE *QueryAccept)(IPinLike*, const AMMediaType*);
    HRESULT (STDMETHODCALLTYPE *EnumMediaTypes)(IPinLike*, void**);
    HRESULT (STDMETHODCALLTYPE *QueryInternalConnections)(IPinLike*, IPinLike**, ULONG*);
    HRESULT (STDMETHODCALLTYPE *EndOfStream)(IPinLike*);
    HRESULT (STDMETHODCALLTYPE *BeginFlush)(IPinLike*);
    HRESULT (STDMETHODCALLTYPE *EndFlush)(IPinLike*);
    HRESULT (STDMETHODCALLTYPE *NewSegment)(IPinLike*, REFERENCE_TIME, REFERENCE_TIME, double);
} IPinVtbl;

struct IPinLike {
    const IPinVtbl* lpVtbl;
};

typedef struct IEnumPinsVtbl {
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(IEnumPinsLike*, REFIID, void**);
    ULONG (STDMETHODCALLTYPE *AddRef)(IEnumPinsLike*);
    ULONG (STDMETHODCALLTYPE *Release)(IEnumPinsLike*);
    HRESULT (STDMETHODCALLTYPE *Next)(IEnumPinsLike*, ULONG, IPinLike**, ULONG*);
    HRESULT (STDMETHODCALLTYPE *Skip)(IEnumPinsLike*, ULONG);
    HRESULT (STDMETHODCALLTYPE *Reset)(IEnumPinsLike*);
    HRESULT (STDMETHODCALLTYPE *Clone)(IEnumPinsLike*, IEnumPinsLike**);
} IEnumPinsVtbl;

struct IEnumPinsLike {
    const IEnumPinsVtbl* lpVtbl;
};

typedef struct IEnumMediaTypesVtbl {
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(IEnumMediaTypesLike*, REFIID, void**);
    ULONG (STDMETHODCALLTYPE *AddRef)(IEnumMediaTypesLike*);
    ULONG (STDMETHODCALLTYPE *Release)(IEnumMediaTypesLike*);
    HRESULT (STDMETHODCALLTYPE *Next)(IEnumMediaTypesLike*, ULONG, AMMediaType**, ULONG*);
    HRESULT (STDMETHODCALLTYPE *Skip)(IEnumMediaTypesLike*, ULONG);
    HRESULT (STDMETHODCALLTYPE *Reset)(IEnumMediaTypesLike*);
    HRESULT (STDMETHODCALLTYPE *Clone)(IEnumMediaTypesLike*, IEnumMediaTypesLike**);
} IEnumMediaTypesVtbl;

struct IEnumMediaTypesLike {
    const IEnumMediaTypesVtbl* lpVtbl;
};

typedef struct IMemInputPinVtbl {
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(IMemInputPinLike*, REFIID, void**);
    ULONG (STDMETHODCALLTYPE *AddRef)(IMemInputPinLike*);
    ULONG (STDMETHODCALLTYPE *Release)(IMemInputPinLike*);
    HRESULT (STDMETHODCALLTYPE *GetAllocator)(IMemInputPinLike*, void**);
    HRESULT (STDMETHODCALLTYPE *NotifyAllocator)(IMemInputPinLike*, void*, BOOL);
    HRESULT (STDMETHODCALLTYPE *GetAllocatorRequirements)(IMemInputPinLike*, void*);
    HRESULT (STDMETHODCALLTYPE *Receive)(IMemInputPinLike*, IMediaSampleLike*);
    HRESULT (STDMETHODCALLTYPE *ReceiveMultiple)(IMemInputPinLike*, IMediaSampleLike**, long, long*);
    HRESULT (STDMETHODCALLTYPE *ReceiveCanBlock)(IMemInputPinLike*);
} IMemInputPinVtbl;

struct IMemInputPinLike {
    const IMemInputPinVtbl* lpVtbl;
};

typedef struct IMediaSampleVtbl {
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(IMediaSampleLike*, REFIID, void**);
    ULONG (STDMETHODCALLTYPE *AddRef)(IMediaSampleLike*);
    ULONG (STDMETHODCALLTYPE *Release)(IMediaSampleLike*);
    HRESULT (STDMETHODCALLTYPE *GetPointer)(IMediaSampleLike*, BYTE**);
    long (STDMETHODCALLTYPE *GetSize)(IMediaSampleLike*);
    HRESULT (STDMETHODCALLTYPE *GetTime)(IMediaSampleLike*, REFERENCE_TIME*, REFERENCE_TIME*);
    HRESULT (STDMETHODCALLTYPE *SetTime)(IMediaSampleLike*, REFERENCE_TIME*, REFERENCE_TIME*);
    HRESULT (STDMETHODCALLTYPE *IsSyncPoint)(IMediaSampleLike*);
    HRESULT (STDMETHODCALLTYPE *SetSyncPoint)(IMediaSampleLike*, BOOL);
    HRESULT (STDMETHODCALLTYPE *IsPreroll)(IMediaSampleLike*);
    HRESULT (STDMETHODCALLTYPE *SetPreroll)(IMediaSampleLike*, BOOL);
    long (STDMETHODCALLTYPE *GetActualDataLength)(IMediaSampleLike*);
    HRESULT (STDMETHODCALLTYPE *SetActualDataLength)(IMediaSampleLike*, long);
    HRESULT (STDMETHODCALLTYPE *GetMediaType)(IMediaSampleLike*, AMMediaType**);
    HRESULT (STDMETHODCALLTYPE *SetMediaType)(IMediaSampleLike*, AMMediaType*);
    HRESULT (STDMETHODCALLTYPE *IsDiscontinuity)(IMediaSampleLike*);
    HRESULT (STDMETHODCALLTYPE *SetDiscontinuity)(IMediaSampleLike*, BOOL);
    HRESULT (STDMETHODCALLTYPE *GetMediaTime)(IMediaSampleLike*, LONGLONG*, LONGLONG*);
    HRESULT (STDMETHODCALLTYPE *SetMediaTime)(IMediaSampleLike*, LONGLONG*, LONGLONG*);
} IMediaSampleVtbl;

struct IMediaSampleLike {
    const IMediaSampleVtbl* lpVtbl;
};

typedef struct IGraphBuilderVtbl {
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(IGraphBuilderLike*, REFIID, void**);
    ULONG (STDMETHODCALLTYPE *AddRef)(IGraphBuilderLike*);
    ULONG (STDMETHODCALLTYPE *Release)(IGraphBuilderLike*);
    HRESULT (STDMETHODCALLTYPE *AddFilter)(IGraphBuilderLike*, IBaseFilterLike*, LPCWSTR);
    HRESULT (STDMETHODCALLTYPE *RemoveFilter)(IGraphBuilderLike*, IBaseFilterLike*);
    HRESULT (STDMETHODCALLTYPE *EnumFilters)(IGraphBuilderLike*, void**);
    HRESULT (STDMETHODCALLTYPE *FindFilterByName)(IGraphBuilderLike*, LPCWSTR, IBaseFilterLike**);
    HRESULT (STDMETHODCALLTYPE *ConnectDirect)(IGraphBuilderLike*, IPinLike*, IPinLike*, const AMMediaType*);
    HRESULT (STDMETHODCALLTYPE *Reconnect)(IGraphBuilderLike*, IPinLike*);
    HRESULT (STDMETHODCALLTYPE *Disconnect)(IGraphBuilderLike*, IPinLike*);
    HRESULT (STDMETHODCALLTYPE *SetDefaultSyncSource)(IGraphBuilderLike*);
    HRESULT (STDMETHODCALLTYPE *Connect)(IGraphBuilderLike*, IPinLike*, IPinLike*);
    HRESULT (STDMETHODCALLTYPE *Render)(IGraphBuilderLike*, IPinLike*);
    HRESULT (STDMETHODCALLTYPE *RenderFile)(IGraphBuilderLike*, LPCWSTR, LPCWSTR);
    HRESULT (STDMETHODCALLTYPE *AddSourceFilter)(IGraphBuilderLike*, LPCWSTR, LPCWSTR, IBaseFilterLike**);
    HRESULT (STDMETHODCALLTYPE *SetLogFile)(IGraphBuilderLike*, DWORD_PTR);
    HRESULT (STDMETHODCALLTYPE *Abort)(IGraphBuilderLike*);
    HRESULT (STDMETHODCALLTYPE *ShouldOperationContinue)(IGraphBuilderLike*);
} IGraphBuilderVtbl;

struct IGraphBuilderLike {
    const IGraphBuilderVtbl* lpVtbl;
};

typedef struct ProbeOutputPin {
    IPinLike pin;
    LONG refs;
    IPinLike* connected;
    AMMediaType mt;
    VideoInfoHeader vih;
    VideoInfoHeader2 vih2;
} ProbeOutputPin;

typedef struct ProbeMediaSample {
    IMediaSampleLike sample;
    LONG refs;
    BYTE* data;
    long size;
    long actual;
    BOOL sync_point;
    BOOL discontinuity;
    BOOL heap_allocated;
    BOOL owns_data;
    REFERENCE_TIME start;
    REFERENCE_TIME stop;
} ProbeMediaSample;

typedef struct IMediaControlVtbl {
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(IMediaControlLike*, REFIID, void**);
    ULONG (STDMETHODCALLTYPE *AddRef)(IMediaControlLike*);
    ULONG (STDMETHODCALLTYPE *Release)(IMediaControlLike*);
    HRESULT (STDMETHODCALLTYPE *GetTypeInfoCount)(IMediaControlLike*, UINT*);
    HRESULT (STDMETHODCALLTYPE *GetTypeInfo)(IMediaControlLike*, UINT, LCID, void**);
    HRESULT (STDMETHODCALLTYPE *GetIDsOfNames)(IMediaControlLike*, REFIID, LPOLESTR*, UINT, LCID, LONG*);
    HRESULT (STDMETHODCALLTYPE *Invoke)(IMediaControlLike*, LONG, REFIID, LCID, WORD, void*, void*, void*, UINT*);
    HRESULT (STDMETHODCALLTYPE *Run)(IMediaControlLike*);
    HRESULT (STDMETHODCALLTYPE *Pause)(IMediaControlLike*);
    HRESULT (STDMETHODCALLTYPE *Stop)(IMediaControlLike*);
    HRESULT (STDMETHODCALLTYPE *GetState)(IMediaControlLike*, LONG, LONG*);
    HRESULT (STDMETHODCALLTYPE *RenderFile)(IMediaControlLike*, void*);
    HRESULT (STDMETHODCALLTYPE *AddSourceFilter)(IMediaControlLike*, void*, void**);
    HRESULT (STDMETHODCALLTYPE *get_FilterCollection)(IMediaControlLike*, void**);
    HRESULT (STDMETHODCALLTYPE *get_RegFilterCollection)(IMediaControlLike*, void**);
    HRESULT (STDMETHODCALLTYPE *StopWhenReady)(IMediaControlLike*);
} IMediaControlVtbl;

struct IMediaControlLike {
    const IMediaControlVtbl* lpVtbl;
};

typedef struct IVideoWindowVtbl {
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(IVideoWindowLike*, REFIID, void**);
    ULONG (STDMETHODCALLTYPE *AddRef)(IVideoWindowLike*);
    ULONG (STDMETHODCALLTYPE *Release)(IVideoWindowLike*);
    HRESULT (STDMETHODCALLTYPE *GetTypeInfoCount)(IVideoWindowLike*, UINT*);
    HRESULT (STDMETHODCALLTYPE *GetTypeInfo)(IVideoWindowLike*, UINT, LCID, void**);
    HRESULT (STDMETHODCALLTYPE *GetIDsOfNames)(IVideoWindowLike*, REFIID, LPOLESTR*, UINT, LCID, LONG*);
    HRESULT (STDMETHODCALLTYPE *Invoke)(IVideoWindowLike*, LONG, REFIID, LCID, WORD, void*, void*, void*, UINT*);
    HRESULT (STDMETHODCALLTYPE *put_Caption)(IVideoWindowLike*, BSTR);
    HRESULT (STDMETHODCALLTYPE *get_Caption)(IVideoWindowLike*, BSTR*);
    HRESULT (STDMETHODCALLTYPE *put_WindowStyle)(IVideoWindowLike*, long);
    HRESULT (STDMETHODCALLTYPE *get_WindowStyle)(IVideoWindowLike*, long*);
} IVideoWindowVtbl;

struct IVideoWindowLike {
    const IVideoWindowVtbl* lpVtbl;
};

typedef struct MediaBridge MediaBridge;
typedef struct BridgeInputPin BridgeInputPin;

struct MediaBridge {
    BridgeInputPin* input;
    ProbeOutputPin* output;
    IMemInputPinLike* renderer_mem_input;
    LONG decoded_samples;
    LONG decoded_dumped;
};

struct BridgeInputPin {
    IPinLike pin;
    IMemInputPinLike mem_input;
    LONG refs;
    IPinLike* connected;
    AMMediaType mt;
    VideoInfoHeader vih;
    MediaBridge* bridge;
};

struct HardwareH264Graph {
    int opened;
    int com_initialized;
    int use_dipo_source_filter;
    int dipo_h264_buffer_initialized;
    LONG frames_pushed;
    IGraphBuilderLike* graph;
    IMediaControlLike* media_control;
    IBaseFilterLike* dipo_source;
    IBaseFilterLike* decoder;
    IBaseFilterLike* renderer;
    IPinLike* dipo_source_out;
    IPinLike* decoder_in;
    IPinLike* decoder_out;
    IPinLike* renderer_in;
    IMemInputPinLike* decoder_mem_input;
    HMODULE dipo_source_dll;
    HMODULE dipo_client_dll;
    DipoSendH264ToSourceFilterFn dipo_send_h264;
    DipoUninitializeH264BufferFn dipo_uninitialize_h264_buffer;
    ProbeOutputPin source_pin;
    ProbeOutputPin bridge_output;
    BridgeInputPin bridge_input;
    MediaBridge bridge;
    REFERENCE_TIME next_sample_time;
};

static const GUID CLSID_FilterGraphLocal =
    {0xe436ebb3, 0x524f, 0x11ce, {0x9f,0x53,0x00,0x20,0xaf,0x0b,0xa7,0x70}};
static const GUID IID_IGraphBuilderLocal =
    {0x56a868a9, 0x0ad4, 0x11ce, {0xb0,0x3a,0x00,0x20,0xaf,0x0b,0xa7,0x70}};
static const GUID IID_IMediaControlLocal =
    {0x56a868b1, 0x0ad4, 0x11ce, {0xb0,0x3a,0x00,0x20,0xaf,0x0b,0xa7,0x70}};
static const GUID IID_IVideoWindowLocal =
    {0x56a868b4, 0x0ad4, 0x11ce, {0xb0,0x3a,0x00,0x20,0xaf,0x0b,0xa7,0x70}};
static const GUID IID_IBaseFilterLocal =
    {0x56a86895, 0x0ad4, 0x11ce, {0xb0,0x3a,0x00,0x20,0xaf,0x0b,0xa7,0x70}};
static const GUID IID_IPinLocal =
    {0x56a86891, 0x0ad4, 0x11ce, {0xb0,0x3a,0x00,0x20,0xaf,0x0b,0xa7,0x70}};
static const GUID IID_IMemInputPinLocal =
    {0x56a8689d, 0x0ad4, 0x11ce, {0xb0,0x3a,0x00,0x20,0xaf,0x0b,0xa7,0x70}};
static const GUID IID_IMediaSampleLocal =
    {0x56a8689a, 0x0ad4, 0x11ce, {0xb0,0x3a,0x00,0x20,0xaf,0x0b,0xa7,0x70}};
static const GUID IID_IUnknownLocal =
    {0x00000000, 0x0000, 0x0000, {0xc0,0x00,0x00,0x00,0x00,0x00,0x00,0x46}};

static const GUID CLSID_RenesasH264Decoder =
    {0xc0d6622f, 0xb27a, 0x4f4b, {0xad,0xba,0x11,0x16,0x7f,0xff,0xcb,0xcb}};
static const GUID CLSID_DtdVideoRenderer =
    {0xff979ef3, 0x921d, 0x41b6, {0xb0,0x8b,0x46,0xb1,0xbb,0x98,0xc3,0x7c}};

static const GUID MEDIATYPE_VideoLocal =
    {0x73646976, 0x0000, 0x0010, {0x80,0x00,0x00,0xaa,0x00,0x38,0x9b,0x71}};
static const GUID MEDIASUBTYPE_H264Local =
    {0x34363248, 0x0000, 0x0010, {0x80,0x00,0x00,0xaa,0x00,0x38,0x9b,0x71}};
static const GUID MEDIASUBTYPE_NV2XLocal =
    {0x5832564e, 0x0000, 0x0010, {0x80,0x00,0x00,0xaa,0x00,0x38,0x9b,0x71}};
static const GUID MEDIASUBTYPE_N2X1Local =
    {0x3158324e, 0x0000, 0x0010, {0x80,0x00,0x00,0xaa,0x00,0x38,0x9b,0x71}};
static const GUID MEDIASUBTYPE_NV12Local =
    {0x3231564e, 0x0000, 0x0010, {0x80,0x00,0x00,0xaa,0x00,0x38,0x9b,0x71}};
static const GUID FORMAT_VideoInfoLocal =
    {0x05589f80, 0xc356, 0x11ce, {0xbf,0x01,0x00,0xaa,0x00,0x55,0x59,0x5a}};
static const GUID FORMAT_VideoInfo2Local =
    {0xf72a76a0, 0xeb0a, 0x11d0, {0xac,0xe4,0x00,0x00,0xc0,0xcc,0x16,0xba}};

static HANDLE g_log = INVALID_HANDLE_VALUE;

static void log_line(const char* fmt, ...)
{
    char buf[768];
    DWORD written;
    int n;
    va_list ap;

    va_start(ap, fmt);
    n = _vsnprintf(buf, sizeof(buf) - 3, fmt, ap);
    va_end(ap);
    if (n < 0) n = sizeof(buf) - 3;
    if ((unsigned)n > sizeof(buf) - 3) n = sizeof(buf) - 3;
    buf[n++] = '\r';
    buf[n++] = '\n';
    buf[n] = '\0';
    printf("%s", buf);
    if (g_log != INVALID_HANDLE_VALUE) {
        WriteFile(g_log, buf, (DWORD)n, &written, NULL);
        FlushFileBuffers(g_log);
    }
}

static int guid_equal(REFIID a, REFIID b)
{
    return memcmp(a, b, sizeof(GUID)) == 0;
}

static LONG graph_align_up_long(LONG value, LONG alignment)
{
    return (value + alignment - 1) & ~(alignment - 1);
}

static DWORD graph_nv2x_sample_size(LONG width, LONG height)
{
    LONG stride;

    stride = graph_align_up_long(width, 16);
    return (DWORD)(stride * height * 3 / 2);
}

static int graph_has_command_flag(const wchar_t *flag)
{
    const wchar_t *cmd;

    cmd = GetCommandLineW();
    return cmd && flag && wcsstr(cmd, flag) != 0;
}

static DWORD graph_get_localmem_address_flag(void)
{
    if (graph_has_command_flag(L"--localmem-5c300000")) {
        return 0x5c300000UL;
    }
    if (graph_has_command_flag(L"--localmem-5c600000")) {
        return 0x5c600000UL;
    }
    return 0x5c000000UL;
}

static int graph_should_use_dipo_source_filter(void)
{
    return graph_has_command_flag(L"--dipo-source-filter");
}

static FARPROC graph_get_coredll_proc(const WCHAR* name)
{
    HMODULE dll;
    FARPROC proc;

    dll = LoadLibraryW(L"coredll.dll");
    proc = dll ? GetProcAddressW(dll, name) : NULL;
    log_line("coredll GetProcAddressW(%ls) -> %p gle=%lu", name, proc, GetLastError());
    return proc;
}

static int graph_try_alloc_physmem(AllocPhysMemFn alloc_phys_mem,
                                   FreePhysMemFn free_phys_mem,
                                   CacheRangeFlushFn cache_range_flush,
                                   DWORD size,
                                   DWORD protect,
                                   DWORD alignment_mask,
                                   DWORD flags,
                                   BYTE** out_buffer,
                                   DWORD* out_phys)
{
    BYTE* buffer;
    DWORD phys;
    BOOL flush_ok;
    BOOL free_ok;

    buffer = NULL;
    phys = 0;
    if (out_buffer) *out_buffer = NULL;
    if (out_phys) *out_phys = 0;
    if (!alloc_phys_mem) {
        log_line("DISPLAY_LAB_PHYSMEM_TRY skipped reason=AllocPhysMem_missing");
        return 0;
    }

    buffer = (BYTE*)alloc_phys_mem(size, protect, alignment_mask, flags, &phys);
    log_line("DISPLAY_LAB_PHYSMEM_TRY size=%lu protect=0x%08lx align_mask=0x%08lx flags=0x%08lx virt=%p phys=0x%08lx",
             size,
             protect,
             alignment_mask,
             flags,
             buffer,
             phys);

    if (!buffer || phys == 0) {
        if (buffer && free_phys_mem) {
            free_ok = free_phys_mem(buffer);
            log_line("DISPLAY_LAB_PHYSMEM_TRY_FREE_PARTIAL virt=%p ret=%d",
                     buffer,
                     free_ok);
        }
        return 0;
    }

    memset(buffer, 0xa5, size < 4096 ? size : 4096);
    if (cache_range_flush) {
        flush_ok = cache_range_flush(buffer, size < 4096 ? size : 4096, 0x1);
        log_line("DISPLAY_LAB_PHYSMEM_TRY_FLUSH virt=%p bytes=%lu ret=%d",
                 buffer,
                 size < 4096 ? size : 4096,
                 flush_ok);
    }

    if (out_buffer && out_phys) {
        *out_buffer = buffer;
        *out_phys = phys;
        return 1;
    }

    if (free_phys_mem) {
        free_ok = free_phys_mem(buffer);
        log_line("DISPLAY_LAB_PHYSMEM_TRY_FREE virt=%p phys=0x%08lx ret=%d",
                 buffer,
                 phys,
                 free_ok);
    }
    return 1;
}

int hardware_h264_physmem_alloc_probe(unsigned long size)
{
    AllocPhysMemFn alloc_phys_mem;
    FreePhysMemFn free_phys_mem;
    CacheRangeFlushFn cache_range_flush;
    DWORD protects[4];
    DWORD align_masks[5];
    DWORD flags_values[4];
    DWORD i;
    DWORD j;
    DWORD k;
    int ok;

    if (size == 0) {
        size = 768UL * 448UL * 3UL / 2UL;
    }

    g_log = CreateFileW(L"\\Temp\\hardware_h264_graph.log",
                        GENERIC_WRITE, FILE_SHARE_READ, NULL, CREATE_ALWAYS,
                        FILE_ATTRIBUTE_NORMAL, NULL);
    log_line("DISPLAY_LAB_PHYSMEM_ALLOC_TEST start size=%lu no_display=1", size);
    log_line("DISPLAY_LAB_PHYSMEM_ALLOC_TEST bn=PhysicalMemory.IOControl commands 1/3 map registers, coredll AllocPhysMem required for writable sample buffer");

    alloc_phys_mem = (AllocPhysMemFn)graph_get_coredll_proc(L"AllocPhysMem");
    free_phys_mem = (FreePhysMemFn)graph_get_coredll_proc(L"FreePhysMem");
    cache_range_flush = (CacheRangeFlushFn)graph_get_coredll_proc(L"CacheRangeFlush");

    protects[0] = 0x00000004;
    protects[1] = 0x00000204;
    protects[2] = 0x00000604;
    protects[3] = 0x00000040;
    align_masks[0] = 0x00000000;
    align_masks[1] = 0x00000fff;
    align_masks[2] = 0x0000ffff;
    align_masks[3] = 0x000fffff;
    align_masks[4] = 0x001fffff;
    flags_values[0] = 0x00000000;
    flags_values[1] = 0x00001000;
    flags_values[2] = 0x00002000;
    flags_values[3] = 0x00003000;

    ok = 0;
    for (i = 0; i < sizeof(protects) / sizeof(protects[0]); ++i) {
        for (j = 0; j < sizeof(align_masks) / sizeof(align_masks[0]); ++j) {
            for (k = 0; k < sizeof(flags_values) / sizeof(flags_values[0]); ++k) {
                if (graph_try_alloc_physmem(alloc_phys_mem,
                                            free_phys_mem,
                                            cache_range_flush,
                                            (DWORD)size,
                                            protects[i],
                                            align_masks[j],
                                            flags_values[k],
                                            NULL,
                                            NULL)) {
                    ok = 1;
                }
            }
        }
    }

    log_line("DISPLAY_LAB_PHYSMEM_ALLOC_TEST complete ok=%d", ok);
    if (g_log != INVALID_HANDLE_VALUE) {
        CloseHandle(g_log);
        g_log = INVALID_HANDLE_VALUE;
    }
    return ok;
}

static PhysicalMemoryIoControlFn graph_get_physical_memory_iocontrol(HMODULE* out_dll)
{
    HANDLE dll;
    LoadKernelLibraryFn load_kernel_library;
    PhysicalMemoryIoControlFn io_control;

    if (out_dll) *out_dll = NULL;
    load_kernel_library = (LoadKernelLibraryFn)graph_get_coredll_proc(L"LoadKernelLibrary");
    io_control = (PhysicalMemoryIoControlFn)graph_get_coredll_proc(L"KernelLibIoControl");
    dll = load_kernel_library ? load_kernel_library(L"PhysicalMemory.dll") : NULL;
    log_line("DISPLAY_LAB_LOCALMEM_LOAD_KERNEL dll=%p io_control=%p gle=%lu",
             dll,
             io_control,
             GetLastError());
    if (dll == INVALID_HANDLE_VALUE || !dll) {
        return NULL;
    }
    if (out_dll) *out_dll = (HMODULE)dll;
    return io_control;
}

static int graph_map_local_memory(PhysicalMemoryIoControlFn io_control,
                                  DWORD local_address,
                                  DWORD size,
                                  BYTE** out_mapped)
{
    DWORD input[2];
    DWORD mapped;
    BOOL ok;

    if (out_mapped) *out_mapped = NULL;
    if (!io_control) {
        log_line("DISPLAY_LAB_LOCALMEM_MAP skipped reason=PhysicalMemory_IOControl_missing");
        return 0;
    }

    input[0] = local_address;
    input[1] = size;
    mapped = 0;
    ok = io_control(0, 1, input, sizeof(input), &mapped, sizeof(mapped), NULL);
    log_line("DISPLAY_LAB_LOCALMEM_MAP local=0x%08lx size=%lu ok=%d mapped=%p",
             local_address,
             size,
             ok,
             (void*)mapped);
    if (!ok || mapped == 0) {
        return 0;
    }
    if (out_mapped) *out_mapped = (BYTE*)mapped;
    return 1;
}

static int graph_unmap_local_memory(PhysicalMemoryIoControlFn io_control,
                                    BYTE* mapped,
                                    DWORD size)
{
    DWORD input[2];
    BOOL ok;

    if (!io_control || !mapped) {
        return 0;
    }
    input[0] = (DWORD)mapped;
    input[1] = size;
    ok = io_control(0, 2, input, sizeof(input), NULL, 0, NULL);
    log_line("DISPLAY_LAB_LOCALMEM_UNMAP mapped=%p size=%lu ok=%d",
             mapped,
             size,
             ok);
    return ok ? 1 : 0;
}

int hardware_h264_localmem_map_probe(unsigned long size)
{
    HMODULE dll;
    PhysicalMemoryIoControlFn io_control;
    DWORD addresses[5];
    DWORD i;
    BYTE* mapped;
    int ok_any;

    if (size == 0) {
        size = 768UL * 448UL * 3UL / 2UL;
    }

    g_log = CreateFileW(L"\\Temp\\hardware_h264_graph.log",
                        GENERIC_WRITE, FILE_SHARE_READ, NULL, CREATE_ALWAYS,
                        FILE_ATTRIBUTE_NORMAL, NULL);
    log_line("DISPLAY_LAB_LOCALMEM_MAP_TEST start size=%lu no_display=1", size);
    log_line("DISPLAY_LAB_LOCALMEM_MAP_TEST bn=DTDVideoRenderer maps decoder sample addresses with PhysicalMemory.IOControl command=1");

    dll = NULL;
    io_control = graph_get_physical_memory_iocontrol(&dll);
    addresses[0] = 0x5c000000UL;
    addresses[1] = 0x5c300000UL;
    addresses[2] = 0x5c600000UL;
    addresses[3] = 0x5c900000UL;
    addresses[4] = 0x7e800000UL;
    ok_any = 0;

    for (i = 0; i < sizeof(addresses) / sizeof(addresses[0]); ++i) {
        mapped = NULL;
        if (graph_map_local_memory(io_control, addresses[i], (DWORD)size, &mapped)) {
            ok_any = 1;
            graph_unmap_local_memory(io_control, mapped, (DWORD)size);
        }
    }

    log_line("DISPLAY_LAB_LOCALMEM_MAP_TEST complete ok=%d", ok_any);
    if (g_log != INVALID_HANDLE_VALUE) {
        CloseHandle(g_log);
        g_log = INVALID_HANDLE_VALUE;
    }
    return ok_any;
}

static DWORD guid_fourcc(REFIID guid)
{
    if (guid->Data2 != 0x0000 || guid->Data3 != 0x0010) return 0;
    if (guid->Data4[0] != 0x80 || guid->Data4[1] != 0x00 ||
        guid->Data4[2] != 0x00 || guid->Data4[3] != 0xaa ||
        guid->Data4[4] != 0x00 || guid->Data4[5] != 0x38 ||
        guid->Data4[6] != 0x9b || guid->Data4[7] != 0x71) {
        return 0;
    }
    return guid->Data1;
}

static void fourcc_text(DWORD value, char* out)
{
    out[0] = (char)(value & 0xff);
    out[1] = (char)((value >> 8) & 0xff);
    out[2] = (char)((value >> 16) & 0xff);
    out[3] = (char)((value >> 24) & 0xff);
    out[4] = '\0';
}

static void log_guid_brief(const char* label, REFIID guid)
{
    DWORD fourcc;
    char text[5];

    fourcc = guid_fourcc(guid);
    if (fourcc) {
        fourcc_text(fourcc, text);
        log_line("%s=%08lx '%s'", label, fourcc, text);
    } else {
        log_line("%s={%08lx-%04x-%04x-%02x%02x-%02x%02x%02x%02x%02x%02x}",
                 label, guid->Data1, guid->Data2, guid->Data3,
                 guid->Data4[0], guid->Data4[1], guid->Data4[2], guid->Data4[3],
                 guid->Data4[4], guid->Data4[5], guid->Data4[6], guid->Data4[7]);
    }
}

static void log_media_type(const char* label, const AMMediaType* mt)
{
    VideoInfoHeader* vih;
    VideoInfoHeader2* vih2;

    if (!mt) {
        log_line("%s media type is NULL", label);
        return;
    }
    log_line("%s fixed=%ld temporal=%ld sample=%lu cbFormat=%lu pbFormat=%p",
             label, (long)mt->bFixedSizeSamples, (long)mt->bTemporalCompression,
             mt->lSampleSize, mt->cbFormat, mt->pbFormat);
    log_guid_brief("  major", &mt->majortype);
    log_guid_brief("  subtype", &mt->subtype);
    log_guid_brief("  format", &mt->formattype);
    if (mt->pbFormat && guid_equal(&mt->formattype, &FORMAT_VideoInfo2Local) &&
        mt->cbFormat >= sizeof(VideoInfoHeader2)) {
        char comp2[5];
        vih2 = (VideoInfoHeader2*)mt->pbFormat;
        fourcc_text(vih2->bmiHeader.biCompression, comp2);
        log_line("  vih2 %ldx%ld bitcount=%u compression=0x%08lx '%s' image=%lu avg=%ld aspect=%lux%lu",
                 vih2->bmiHeader.biWidth, vih2->bmiHeader.biHeight,
                 (unsigned)vih2->bmiHeader.biBitCount,
                 vih2->bmiHeader.biCompression, comp2,
                 vih2->bmiHeader.biSizeImage, (long)vih2->AvgTimePerFrame,
                 vih2->dwPictAspectRatioX, vih2->dwPictAspectRatioY);
    } else if (mt->pbFormat && mt->cbFormat >= sizeof(VideoInfoHeader)) {
        char comp[5];
        vih = (VideoInfoHeader*)mt->pbFormat;
        fourcc_text(vih->bmiHeader.biCompression, comp);
        log_line("  vih %ldx%ld bitcount=%u compression=0x%08lx '%s' image=%lu avg=%ld",
                 vih->bmiHeader.biWidth, vih->bmiHeader.biHeight,
                 (unsigned)vih->bmiHeader.biBitCount,
                 vih->bmiHeader.biCompression, comp,
                 vih->bmiHeader.biSizeImage, (long)vih->AvgTimePerFrame);
    }
}

static void free_media_type(AMMediaType* mt)
{
    if (!mt) return;
    if (mt->pbFormat) CoTaskMemFree(mt->pbFormat);
    CoTaskMemFree(mt);
}

static HRESULT register_filter_dll(const WCHAR* dll_path)
{
    HMODULE dll;
    DllRegisterServerFn register_server;
    HRESULT hr;

    dll = LoadLibraryW(dll_path);
    log_line("LoadLibrary %ls -> %p gle=%lu", dll_path, dll, GetLastError());
    if (!dll) return HRESULT_FROM_WIN32(GetLastError());
    register_server = (DllRegisterServerFn)GetProcAddressW(dll, L"DllRegisterServer");
    log_line("GetProcAddress DllRegisterServer %ls -> %p gle=%lu",
             dll_path, register_server, GetLastError());
    if (!register_server) {
        hr = HRESULT_FROM_WIN32(GetLastError());
        FreeLibrary(dll);
        return hr;
    }
    hr = register_server();
    log_line("DllRegisterServer %ls hr=0x%08lx", dll_path, hr);
    FreeLibrary(dll);
    return hr;
}

static int dipo_client_open_queue(HardwareH264Graph* g)
{
    DipoInitializeH264BufferFn initialize_h264_buffer;
    FARPROC proc_init;
    FARPROC proc_send;
    FARPROC proc_uninit;
    int ret;

    if (!g) return 0;
    g->dipo_client_dll = LoadLibraryW(L"\\Windows\\DipoClient.dll");
    log_line("LoadLibrary DipoClient -> %p gle=%lu",
             g->dipo_client_dll, GetLastError());
    if (!g->dipo_client_dll) {
        return 0;
    }

    proc_init = GetProcAddressW(g->dipo_client_dll,
                                L"dipo_adapter_initialize_h264_buffer");
    proc_send = GetProcAddressW(g->dipo_client_dll,
                                L"dipo_adapter_send_h264_to_src_filter");
    proc_uninit = GetProcAddressW(g->dipo_client_dll,
                                  L"dipo_adapter_uninitialize_h264_buffer");
    log_line("DipoClient queue exports init=%p send=%p uninit=%p gle=%lu",
             proc_init, proc_send, proc_uninit, GetLastError());
    if (!proc_init || !proc_send || !proc_uninit) {
        return 0;
    }

    initialize_h264_buffer = (DipoInitializeH264BufferFn)proc_init;
    g->dipo_send_h264 = (DipoSendH264ToSourceFilterFn)proc_send;
    g->dipo_uninitialize_h264_buffer = (DipoUninitializeH264BufferFn)proc_uninit;
    ret = initialize_h264_buffer();
    log_line("DipoClient dipo_adapter_initialize_h264_buffer ret=%d", ret);
    if (ret != 0) {
        return 0;
    }

    g->dipo_h264_buffer_initialized = 1;
    return 1;
}

static HRESULT create_dipo_source_filter(HardwareH264Graph* g)
{
    DipoCreateH264SourceFn create_source;
    FARPROC proc;
    LONG create_hr;
    HRESULT hr;

    if (!g || !g->graph) return E_POINTER;

    g->dipo_source_dll = LoadLibraryW(L"\\Windows\\DipoSourceFilter.dll");
    log_line("LoadLibrary DipoSourceFilter -> %p gle=%lu",
             g->dipo_source_dll, GetLastError());
    if (!g->dipo_source_dll) {
        return HRESULT_FROM_WIN32(GetLastError());
    }

    proc = GetProcAddressW(g->dipo_source_dll,
                           L"?Create@CPushH264Source@@SAPAV1@PAJ@Z");
    log_line("DipoSourceFilter GetProcAddress CPushH264Source::Create -> %p gle=%lu",
             proc, GetLastError());
    if (!proc) {
        return HRESULT_FROM_WIN32(GetLastError());
    }

    create_source = (DipoCreateH264SourceFn)proc;
    create_hr = 0;
    g->dipo_source = create_source(&create_hr);
    log_line("DipoSourceFilter CPushH264Source::Create status=0x%08lx source=%p",
             create_hr, g->dipo_source);
    if (!g->dipo_source || create_hr < 0) {
        return create_hr < 0 ? (HRESULT)create_hr : E_POINTER;
    }

    hr = g->graph->lpVtbl->AddFilter(g->graph, g->dipo_source,
                                     L"Symbio H264 Source");
    log_line("IGraphBuilder::AddFilter DipoSourceFilter hr=0x%08lx", hr);
    return hr;
}

static void release_unknown(void* object, const char* name)
{
    IUnknown* unknown;
    ULONG refs;
    if (!object) return;
    unknown = (IUnknown*)object;
    refs = unknown->lpVtbl->Release(unknown);
    log_line("Release %s refs=%lu", name, refs);
}

static HRESULT renderer_put_window_style(IBaseFilterLike* renderer,
                                         long style,
                                         const char* label)
{
    IVideoWindowLike* video_window;
    HRESULT hr;

    video_window = NULL;
    if (!renderer) {
        log_line("%s IVideoWindow skipped reason=no_renderer style=%ld",
                 label, style);
        return E_POINTER;
    }

    hr = renderer->lpVtbl->QueryInterface(renderer,
                                          &IID_IVideoWindowLocal,
                                          (void**)&video_window);
    log_line("%s renderer QueryInterface IVideoWindow hr=0x%08lx iface=%p",
             label, hr, video_window);
    if (FAILED(hr) || !video_window) {
        return hr;
    }

    hr = video_window->lpVtbl->put_WindowStyle(video_window, style);
    log_line("%s IVideoWindow::put_WindowStyle(%ld) hr=0x%08lx source=DTDVideoRenderer_SetVideoDrawImageStyle",
             label, style, hr);
    release_unknown(video_window, "IVideoWindow");
    return hr;
}

static HRESULT STDMETHODCALLTYPE source_pin_qi(IPinLike* self, REFIID riid, void** out)
{
    ProbeOutputPin* pin;
    if (!out) return E_POINTER;
    *out = NULL;
    pin = (ProbeOutputPin*)self;
    if (guid_equal(riid, &IID_IUnknownLocal) || guid_equal(riid, &IID_IPinLocal)) {
        *out = self;
        InterlockedIncrement(&pin->refs);
        return S_OK;
    }
    return E_NOINTERFACE;
}

static ULONG STDMETHODCALLTYPE source_pin_addref(IPinLike* self)
{
    return (ULONG)InterlockedIncrement(&((ProbeOutputPin*)self)->refs);
}

static ULONG STDMETHODCALLTYPE source_pin_release(IPinLike* self)
{
    LONG refs = InterlockedDecrement(&((ProbeOutputPin*)self)->refs);
    if (refs < 1) ((ProbeOutputPin*)self)->refs = 1;
    return (ULONG)((ProbeOutputPin*)self)->refs;
}

static HRESULT STDMETHODCALLTYPE source_pin_connect(IPinLike* self, IPinLike* receive_pin,
                                                    const AMMediaType* mt)
{
    ProbeOutputPin* pin;
    HRESULT hr;
    if (!receive_pin) return E_POINTER;
    pin = (ProbeOutputPin*)self;
    if (pin->connected) return VFW_E_ALREADY_CONNECTED;
    if (!mt) mt = &pin->mt;
    log_line("source pin Connect receive_pin=%p", receive_pin);
    log_media_type("source offered", mt);
    hr = receive_pin->lpVtbl->ReceiveConnection(receive_pin, self, mt);
    log_line("decoder input ReceiveConnection hr=0x%08lx", hr);
    if (SUCCEEDED(hr)) {
        pin->connected = receive_pin;
        receive_pin->lpVtbl->AddRef(receive_pin);
    }
    return hr;
}

static HRESULT STDMETHODCALLTYPE source_pin_receive_connection(IPinLike* self, IPinLike* connector,
                                                              const AMMediaType* mt)
{
    (void)self; (void)connector; (void)mt;
    return E_NOTIMPL;
}

static HRESULT STDMETHODCALLTYPE source_pin_disconnect(IPinLike* self)
{
    ProbeOutputPin* pin = (ProbeOutputPin*)self;
    if (!pin->connected) return VFW_E_NOT_CONNECTED;
    release_unknown(pin->connected, "source connected pin");
    pin->connected = NULL;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE source_pin_connected_to(IPinLike* self, IPinLike** out)
{
    ProbeOutputPin* pin;
    if (!out) return E_POINTER;
    pin = (ProbeOutputPin*)self;
    if (!pin->connected) {
        *out = NULL;
        return VFW_E_NOT_CONNECTED;
    }
    *out = pin->connected;
    pin->connected->lpVtbl->AddRef(pin->connected);
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE source_pin_connection_media_type(IPinLike* self, AMMediaType* mt)
{
    if (!mt) return E_POINTER;
    *mt = ((ProbeOutputPin*)self)->mt;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE source_pin_query_info(IPinLike* self, PinInfoLike* info)
{
    (void)self;
    if (!info) return E_POINTER;
    ZeroMemory(info, sizeof(*info));
    info->dir = PINDIR_OUTPUT;
    lstrcpyW(info->achName, L"Probe H264 Output");
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE source_pin_query_direction(IPinLike* self, PinDirection* dir)
{
    (void)self;
    if (!dir) return E_POINTER;
    *dir = PINDIR_OUTPUT;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE source_pin_query_id(IPinLike* self, LPWSTR* id)
{
    WCHAR* text;
    (void)self;
    if (!id) return E_POINTER;
    text = (WCHAR*)CoTaskMemAlloc(16 * sizeof(WCHAR));
    if (!text) return E_OUTOFMEMORY;
    lstrcpyW(text, L"Output");
    *id = text;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE source_pin_query_accept(IPinLike* self, const AMMediaType* mt)
{
    ProbeOutputPin* pin;
    if (!mt) return E_POINTER;
    pin = (ProbeOutputPin*)self;
    if (guid_equal(&mt->majortype, &pin->mt.majortype) &&
        guid_equal(&mt->subtype, &pin->mt.subtype)) {
        return S_OK;
    }
    return VFW_E_TYPE_NOT_ACCEPTED;
}

static HRESULT STDMETHODCALLTYPE source_pin_no_enum(IPinLike* self, void** out)
{
    (void)self;
    if (out) *out = NULL;
    return E_NOTIMPL;
}

static HRESULT STDMETHODCALLTYPE source_pin_query_internal(IPinLike* self, IPinLike** pins, ULONG* count)
{
    (void)self; (void)pins;
    if (count) *count = 0;
    return E_NOTIMPL;
}

static HRESULT STDMETHODCALLTYPE source_pin_ok(IPinLike* self)
{
    (void)self;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE source_pin_new_segment(IPinLike* self, REFERENCE_TIME start,
                                                        REFERENCE_TIME stop, double rate)
{
    (void)self;
    log_line("source pin NewSegment start=%ld stop=%ld rate=%d",
             (long)start, (long)stop, (int)(rate * 1000.0));
    return S_OK;
}

static const IPinVtbl g_source_pin_vtbl = {
    source_pin_qi,
    source_pin_addref,
    source_pin_release,
    source_pin_connect,
    source_pin_receive_connection,
    source_pin_disconnect,
    source_pin_connected_to,
    source_pin_connection_media_type,
    source_pin_query_info,
    source_pin_query_direction,
    source_pin_query_id,
    source_pin_query_accept,
    source_pin_no_enum,
    source_pin_query_internal,
    source_pin_ok,
    source_pin_ok,
    source_pin_ok,
    source_pin_new_segment
};

static HRESULT STDMETHODCALLTYPE sample_qi(IMediaSampleLike* self, REFIID riid, void** out)
{
    ProbeMediaSample* sample;
    if (!out) return E_POINTER;
    *out = NULL;
    sample = (ProbeMediaSample*)self;
    if (guid_equal(riid, &IID_IUnknownLocal) || guid_equal(riid, &IID_IMediaSampleLocal)) {
        *out = self;
        InterlockedIncrement(&sample->refs);
        return S_OK;
    }
    return E_NOINTERFACE;
}

static ULONG STDMETHODCALLTYPE sample_addref(IMediaSampleLike* self)
{
    return (ULONG)InterlockedIncrement(&((ProbeMediaSample*)self)->refs);
}

static ULONG STDMETHODCALLTYPE sample_release(IMediaSampleLike* self)
{
    ProbeMediaSample* sample = (ProbeMediaSample*)self;
    LONG refs = InterlockedDecrement(&sample->refs);
    if (refs <= 0) {
        if (sample->owns_data && sample->data) {
            LocalFree(sample->data);
            sample->data = NULL;
        }
        if (sample->heap_allocated) {
            LocalFree(sample);
            return 0;
        }
        sample->refs = 1;
    }
    return (ULONG)sample->refs;
}

static HRESULT STDMETHODCALLTYPE sample_get_pointer(IMediaSampleLike* self, BYTE** out)
{
    if (!out) return E_POINTER;
    *out = ((ProbeMediaSample*)self)->data;
    return S_OK;
}

static long STDMETHODCALLTYPE sample_get_size(IMediaSampleLike* self)
{
    return ((ProbeMediaSample*)self)->size;
}

static HRESULT STDMETHODCALLTYPE sample_get_time(IMediaSampleLike* self, REFERENCE_TIME* start,
                                                 REFERENCE_TIME* stop)
{
    ProbeMediaSample* sample = (ProbeMediaSample*)self;
    if (!start || !stop) return E_POINTER;
    *start = sample->start;
    *stop = sample->stop;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE sample_set_time(IMediaSampleLike* self, REFERENCE_TIME* start,
                                                 REFERENCE_TIME* stop)
{
    ProbeMediaSample* sample = (ProbeMediaSample*)self;
    if (start) sample->start = *start;
    if (stop) sample->stop = *stop;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE sample_is_sync(IMediaSampleLike* self)
{
    return ((ProbeMediaSample*)self)->sync_point ? S_OK : S_FALSE;
}

static HRESULT STDMETHODCALLTYPE sample_set_sync(IMediaSampleLike* self, BOOL sync)
{
    ((ProbeMediaSample*)self)->sync_point = sync;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE sample_false(IMediaSampleLike* self)
{
    (void)self;
    return S_FALSE;
}

static HRESULT STDMETHODCALLTYPE sample_set_bool_ok(IMediaSampleLike* self, BOOL value)
{
    (void)self; (void)value;
    return S_OK;
}

static long STDMETHODCALLTYPE sample_get_actual(IMediaSampleLike* self)
{
    return ((ProbeMediaSample*)self)->actual;
}

static HRESULT STDMETHODCALLTYPE sample_set_actual(IMediaSampleLike* self, long actual)
{
    ((ProbeMediaSample*)self)->actual = actual;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE sample_get_media_type(IMediaSampleLike* self, AMMediaType** mt)
{
    (void)self;
    if (!mt) return E_POINTER;
    *mt = NULL;
    return S_FALSE;
}

static HRESULT STDMETHODCALLTYPE sample_set_media_type(IMediaSampleLike* self, AMMediaType* mt)
{
    (void)self; (void)mt;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE sample_is_discontinuity(IMediaSampleLike* self)
{
    return ((ProbeMediaSample*)self)->discontinuity ? S_OK : S_FALSE;
}

static HRESULT STDMETHODCALLTYPE sample_set_discontinuity(IMediaSampleLike* self, BOOL value)
{
    ((ProbeMediaSample*)self)->discontinuity = value;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE sample_get_media_time(IMediaSampleLike* self, LONGLONG* start,
                                                       LONGLONG* stop)
{
    (void)self;
    if (!start || !stop) return E_POINTER;
    *start = 0;
    *stop = 1;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE sample_set_media_time(IMediaSampleLike* self, LONGLONG* start,
                                                       LONGLONG* stop)
{
    (void)self; (void)start; (void)stop;
    return S_OK;
}

static const IMediaSampleVtbl g_sample_vtbl = {
    sample_qi,
    sample_addref,
    sample_release,
    sample_get_pointer,
    sample_get_size,
    sample_get_time,
    sample_set_time,
    sample_is_sync,
    sample_set_sync,
    sample_false,
    sample_set_bool_ok,
    sample_get_actual,
    sample_set_actual,
    sample_get_media_type,
    sample_set_media_type,
    sample_is_discontinuity,
    sample_set_discontinuity,
    sample_get_media_time,
    sample_set_media_time
};

static void init_raw_video_type(AMMediaType* mt, VideoInfoHeader* vih,
                                const GUID* subtype, DWORD compression,
                                LONG width, LONG height, DWORD image_size,
                                BOOL temporal, const GUID* format_type);

static BridgeInputPin* bridge_input_from_mem(IMemInputPinLike* self)
{
    return (BridgeInputPin*)((BYTE*)self - offsetof(BridgeInputPin, mem_input));
}

static HRESULT STDMETHODCALLTYPE bridge_input_qi(IPinLike* self, REFIID riid, void** out)
{
    BridgeInputPin* pin;

    if (!out) return E_POINTER;
    *out = NULL;
    pin = (BridgeInputPin*)self;
    if (guid_equal(riid, &IID_IUnknownLocal) || guid_equal(riid, &IID_IPinLocal)) {
        *out = &pin->pin;
        InterlockedIncrement(&pin->refs);
        return S_OK;
    }
    if (guid_equal(riid, &IID_IMemInputPinLocal)) {
        *out = &pin->mem_input;
        InterlockedIncrement(&pin->refs);
        return S_OK;
    }
    return E_NOINTERFACE;
}

static ULONG STDMETHODCALLTYPE bridge_input_addref(IPinLike* self)
{
    return (ULONG)InterlockedIncrement(&((BridgeInputPin*)self)->refs);
}

static ULONG STDMETHODCALLTYPE bridge_input_release(IPinLike* self)
{
    LONG refs = InterlockedDecrement(&((BridgeInputPin*)self)->refs);
    if (refs < 1) ((BridgeInputPin*)self)->refs = 1;
    return (ULONG)((BridgeInputPin*)self)->refs;
}

static HRESULT STDMETHODCALLTYPE bridge_input_connect(IPinLike* self, IPinLike* receive_pin,
                                                      const AMMediaType* mt)
{
    (void)self; (void)receive_pin; (void)mt;
    return E_NOTIMPL;
}

static HRESULT STDMETHODCALLTYPE bridge_input_receive_connection(IPinLike* self, IPinLike* connector,
                                                                const AMMediaType* mt)
{
    BridgeInputPin* pin;

    if (!connector || !mt) return E_POINTER;
    pin = (BridgeInputPin*)self;
    if (pin->connected) return VFW_E_ALREADY_CONNECTED;
    log_line("bridge input ReceiveConnection connector=%p", connector);
    log_media_type("bridge input received", mt);
    if (!guid_equal(&mt->majortype, &MEDIATYPE_VideoLocal) ||
        !guid_equal(&mt->subtype, &MEDIASUBTYPE_NV2XLocal)) {
        return VFW_E_TYPE_NOT_ACCEPTED;
    }
    pin->mt = *mt;
    if (mt->pbFormat && mt->cbFormat >= sizeof(VideoInfoHeader)) {
        memcpy(&pin->vih, mt->pbFormat, sizeof(VideoInfoHeader));
        pin->mt.pbFormat = (BYTE*)&pin->vih;
        pin->mt.cbFormat = sizeof(VideoInfoHeader);
    }
    pin->connected = connector;
    connector->lpVtbl->AddRef(connector);
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE bridge_input_disconnect(IPinLike* self)
{
    BridgeInputPin* pin;

    pin = (BridgeInputPin*)self;
    if (!pin->connected) return VFW_E_NOT_CONNECTED;
    release_unknown(pin->connected, "bridge connected decoder output");
    pin->connected = NULL;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE bridge_input_connected_to(IPinLike* self, IPinLike** out)
{
    BridgeInputPin* pin;

    if (!out) return E_POINTER;
    pin = (BridgeInputPin*)self;
    if (!pin->connected) {
        *out = NULL;
        return VFW_E_NOT_CONNECTED;
    }
    *out = pin->connected;
    pin->connected->lpVtbl->AddRef(pin->connected);
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE bridge_input_connection_media_type(IPinLike* self, AMMediaType* mt)
{
    if (!mt) return E_POINTER;
    *mt = ((BridgeInputPin*)self)->mt;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE bridge_input_query_info(IPinLike* self, PinInfoLike* info)
{
    (void)self;
    if (!info) return E_POINTER;
    ZeroMemory(info, sizeof(*info));
    info->dir = PINDIR_INPUT;
    lstrcpyW(info->achName, L"Bridge NV2X Input");
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE bridge_input_query_direction(IPinLike* self, PinDirection* dir)
{
    (void)self;
    if (!dir) return E_POINTER;
    *dir = PINDIR_INPUT;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE bridge_input_query_id(IPinLike* self, LPWSTR* id)
{
    WCHAR* text;
    (void)self;
    if (!id) return E_POINTER;
    text = (WCHAR*)CoTaskMemAlloc(16 * sizeof(WCHAR));
    if (!text) return E_OUTOFMEMORY;
    lstrcpyW(text, L"Input");
    *id = text;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE bridge_input_query_accept(IPinLike* self, const AMMediaType* mt)
{
    (void)self;
    if (!mt) return E_POINTER;
    if (guid_equal(&mt->majortype, &MEDIATYPE_VideoLocal) &&
        guid_equal(&mt->subtype, &MEDIASUBTYPE_NV2XLocal)) {
        return S_OK;
    }
    return VFW_E_TYPE_NOT_ACCEPTED;
}

static const IPinVtbl g_bridge_input_pin_vtbl = {
    bridge_input_qi,
    bridge_input_addref,
    bridge_input_release,
    bridge_input_connect,
    bridge_input_receive_connection,
    bridge_input_disconnect,
    bridge_input_connected_to,
    bridge_input_connection_media_type,
    bridge_input_query_info,
    bridge_input_query_direction,
    bridge_input_query_id,
    bridge_input_query_accept,
    source_pin_no_enum,
    source_pin_query_internal,
    source_pin_ok,
    source_pin_ok,
    source_pin_ok,
    source_pin_new_segment
};

static HRESULT STDMETHODCALLTYPE bridge_mem_qi(IMemInputPinLike* self, REFIID riid, void** out)
{
    return bridge_input_qi(&bridge_input_from_mem(self)->pin, riid, out);
}

static ULONG STDMETHODCALLTYPE bridge_mem_addref(IMemInputPinLike* self)
{
    return bridge_input_addref(&bridge_input_from_mem(self)->pin);
}

static ULONG STDMETHODCALLTYPE bridge_mem_release(IMemInputPinLike* self)
{
    return bridge_input_release(&bridge_input_from_mem(self)->pin);
}

static HRESULT STDMETHODCALLTYPE bridge_mem_get_allocator(IMemInputPinLike* self, void** allocator)
{
    (void)self;
    if (allocator) *allocator = NULL;
    return E_NOTIMPL;
}

static HRESULT STDMETHODCALLTYPE bridge_mem_notify_allocator(IMemInputPinLike* self,
                                                            void* allocator, BOOL read_only)
{
    (void)self; (void)allocator; (void)read_only;
    log_line("bridge NotifyAllocator allocator=%p read_only=%ld", allocator, (long)read_only);
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE bridge_mem_get_requirements(IMemInputPinLike* self, void* props)
{
    (void)self; (void)props;
    return E_NOTIMPL;
}

static DWORD checksum_bytes(const BYTE* data, long length)
{
    DWORD hash;
    long i;

    hash = 2166136261UL;
    for (i = 0; i < length; ++i) {
        hash ^= data[i];
        hash *= 16777619UL;
    }
    return hash;
}

static void dump_first_decoded_sample(MediaBridge* bridge, const BYTE* data, long length)
{
    HANDLE file;
    DWORD written;

    if (!bridge || !data || length <= 0) return;
    if (InterlockedCompareExchange(&bridge->decoded_dumped, 1, 0) != 0) return;

    file = CreateFileW(L"\\Temp\\decoded_nv2x_first.bin",
                       GENERIC_WRITE,
                       FILE_SHARE_READ,
                       NULL,
                       CREATE_ALWAYS,
                       FILE_ATTRIBUTE_NORMAL,
                       NULL);
    log_line("decoded sample dump create handle=%p gle=%lu len=%ld",
             file, GetLastError(), length);
    if (file == INVALID_HANDLE_VALUE) return;

    written = 0;
    WriteFile(file, data, (DWORD)length, &written, NULL);
    log_line("decoded sample dump wrote=%lu", written);
    CloseHandle(file);
}

static void log_decoded_sample(MediaBridge* bridge, IMediaSampleLike* sample)
{
    BYTE* data;
    HRESULT hr;
    long actual;
    long size;
    long inspect_len;
    LONG index;
    DWORD checksum;
    char first[64];
    int pos;
    int i;

    if (!bridge || !sample) return;

    index = InterlockedIncrement(&bridge->decoded_samples);
    data = NULL;
    hr = sample->lpVtbl->GetPointer(sample, &data);
    actual = sample->lpVtbl->GetActualDataLength(sample);
    size = sample->lpVtbl->GetSize(sample);
    if (actual <= 0) actual = size;

    if (FAILED(hr) || !data || actual <= 0) {
        if (index <= 10 || (index % 30) == 0) {
            log_line("decoded sample inspect frame=%ld hr=0x%08lx ptr=%p actual=%ld size=%ld",
                     index, hr, data, actual, size);
        }
        return;
    }

    inspect_len = actual;
    if (inspect_len > 4096) inspect_len = 4096;
    checksum = checksum_bytes(data, inspect_len);

    pos = 0;
    first[0] = '\0';
    for (i = 0; i < 16 && i < actual && pos < (int)sizeof(first) - 4; ++i) {
        pos += _snprintf(first + pos, sizeof(first) - pos, "%02X", data[i]);
        if (i != 15 && i + 1 < actual && pos < (int)sizeof(first) - 2) {
            first[pos++] = ' ';
            first[pos] = '\0';
        }
    }

    if (index <= 10 || (index % 30) == 0) {
        log_line("decoded sample frame=%ld ptr=%p actual=%ld size=%ld checksum4096=0x%08lx first16=%s",
                 index, data, actual, size, checksum, first);
    }
    dump_first_decoded_sample(bridge, data, actual);
}

static HRESULT STDMETHODCALLTYPE bridge_mem_receive(IMemInputPinLike* self, IMediaSampleLike* sample)
{
    BridgeInputPin* pin;
    HRESULT hr;

    pin = bridge_input_from_mem(self);
    if (!pin->bridge || !pin->bridge->renderer_mem_input) {
        log_line("bridge Receive has no renderer input");
        return VFW_E_NOT_CONNECTED;
    }
    log_decoded_sample(pin->bridge, sample);
    hr = pin->bridge->renderer_mem_input->lpVtbl->Receive(pin->bridge->renderer_mem_input,
                                                          sample);
    log_line("bridge forwarded decoded sample hr=0x%08lx", hr);
    return hr;
}

static HRESULT STDMETHODCALLTYPE bridge_mem_receive_multiple(IMemInputPinLike* self,
                                                            IMediaSampleLike** samples,
                                                            long count, long* processed)
{
    HRESULT hr;
    long i;

    if (processed) *processed = 0;
    for (i = 0; i < count; ++i) {
        hr = bridge_mem_receive(self, samples[i]);
        if (FAILED(hr)) return hr;
        if (processed) *processed = i + 1;
    }
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE bridge_mem_can_block(IMemInputPinLike* self)
{
    (void)self;
    return S_FALSE;
}

static const IMemInputPinVtbl g_bridge_mem_vtbl = {
    bridge_mem_qi,
    bridge_mem_addref,
    bridge_mem_release,
    bridge_mem_get_allocator,
    bridge_mem_notify_allocator,
    bridge_mem_get_requirements,
    bridge_mem_receive,
    bridge_mem_receive_multiple,
    bridge_mem_can_block
};

static void init_bridge_input(BridgeInputPin* pin, MediaBridge* bridge,
                              LONG width, LONG height)
{
    ZeroMemory(pin, sizeof(*pin));
    pin->pin.lpVtbl = &g_bridge_input_pin_vtbl;
    pin->mem_input.lpVtbl = &g_bridge_mem_vtbl;
    pin->refs = 1;
    pin->bridge = bridge;
    init_raw_video_type(&pin->mt, &pin->vih, &MEDIASUBTYPE_NV2XLocal,
                        0x3158324e, width, height,
                        graph_nv2x_sample_size(width, height), TRUE,
                        &FORMAT_VideoInfoLocal);
}

static void init_media_type(ProbeOutputPin* pin, LONG width, LONG height)
{
    ZeroMemory(pin, sizeof(*pin));
    pin->pin.lpVtbl = &g_source_pin_vtbl;
    pin->refs = 1;
    ZeroMemory(&pin->vih, sizeof(pin->vih));
    pin->vih.AvgTimePerFrame = 333667;
    pin->vih.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    pin->vih.bmiHeader.biWidth = width;
    pin->vih.bmiHeader.biHeight = height;
    pin->vih.bmiHeader.biPlanes = 1;
    pin->vih.bmiHeader.biBitCount = 12;
    pin->vih.bmiHeader.biCompression = 0x31637661; /* 'avc1' */
    pin->vih.bmiHeader.biSizeImage = (DWORD)(width * height * 3);

    pin->mt.majortype = MEDIATYPE_VideoLocal;
    pin->mt.subtype = MEDIASUBTYPE_H264Local;
    pin->mt.bFixedSizeSamples = FALSE;
    pin->mt.bTemporalCompression = TRUE;
    pin->mt.lSampleSize = pin->vih.bmiHeader.biSizeImage;
    pin->mt.formattype = FORMAT_VideoInfoLocal;
    pin->mt.pUnk = NULL;
    pin->mt.cbFormat = sizeof(VideoInfoHeader);
    pin->mt.pbFormat = (BYTE*)&pin->vih;
}

static void init_raw_video_type(AMMediaType* mt, VideoInfoHeader* vih,
                                const GUID* subtype, DWORD compression,
                                LONG width, LONG height, DWORD image_size,
                                BOOL temporal, const GUID* format_type)
{
    DWORD default_image_size;

    default_image_size = width * height * 3 / 2;
    if (image_size == 0) image_size = default_image_size;
    ZeroMemory(mt, sizeof(*mt));
    ZeroMemory(vih, sizeof(*vih));
    vih->AvgTimePerFrame = 333667;
    vih->bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    vih->bmiHeader.biWidth = width;
    vih->bmiHeader.biHeight = height;
    vih->bmiHeader.biPlanes = 1;
    vih->bmiHeader.biBitCount = 12;
    vih->bmiHeader.biCompression = compression;
    vih->bmiHeader.biSizeImage = image_size;

    mt->majortype = MEDIATYPE_VideoLocal;
    mt->subtype = *subtype;
    mt->bFixedSizeSamples = TRUE;
    mt->bTemporalCompression = temporal;
    mt->lSampleSize = image_size;
    mt->formattype = *format_type;
    mt->pUnk = NULL;
    mt->cbFormat = sizeof(VideoInfoHeader);
    mt->pbFormat = (BYTE*)vih;
}

static void init_raw_video2_type(AMMediaType* mt, VideoInfoHeader2* vih,
                                 const GUID* subtype, DWORD compression,
                                 LONG width, LONG height, DWORD image_size,
                                 BOOL temporal)
{
    DWORD default_image_size;

    default_image_size = width * height * 3 / 2;
    if (image_size == 0) image_size = default_image_size;
    ZeroMemory(mt, sizeof(*mt));
    ZeroMemory(vih, sizeof(*vih));
    vih->AvgTimePerFrame = 333667;
    vih->dwPictAspectRatioX = (DWORD)width;
    vih->dwPictAspectRatioY = (DWORD)height;
    vih->bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    vih->bmiHeader.biWidth = width;
    vih->bmiHeader.biHeight = height;
    vih->bmiHeader.biPlanes = 1;
    vih->bmiHeader.biBitCount = 12;
    vih->bmiHeader.biCompression = compression;
    vih->bmiHeader.biSizeImage = image_size;

    mt->majortype = MEDIATYPE_VideoLocal;
    mt->subtype = *subtype;
    mt->bFixedSizeSamples = TRUE;
    mt->bTemporalCompression = temporal;
    mt->lSampleSize = image_size;
    mt->formattype = FORMAT_VideoInfo2Local;
    mt->pUnk = NULL;
    mt->cbFormat = sizeof(VideoInfoHeader2);
    mt->pbFormat = (BYTE*)vih;
}

static HRESULT find_pin(IBaseFilterLike* filter, PinDirection wanted, IPinLike** out,
                        const char* label)
{
    IEnumPinsLike* pins;
    IPinLike* pin;
    ULONG fetched;
    HRESULT hr;
    PinDirection direction;

    if (!out) return E_POINTER;
    *out = NULL;
    pins = NULL;
    hr = filter->lpVtbl->EnumPins(filter, &pins);
    log_line("%s EnumPins hr=0x%08lx enum=%p", label, hr, pins);
    if (FAILED(hr) || !pins) return hr;

    while (1) {
        pin = NULL;
        fetched = 0;
        hr = pins->lpVtbl->Next(pins, 1, &pin, &fetched);
        if (hr != S_OK || fetched != 1 || !pin) break;
        direction = PINDIR_INPUT;
        hr = pin->lpVtbl->QueryDirection(pin, &direction);
        log_line("%s pin=%p QueryDirection hr=0x%08lx dir=%ld",
                 label, pin, hr, (long)direction);
        if (SUCCEEDED(hr) && direction == wanted) {
            *out = pin;
            release_unknown(pins, "pin enum");
            return S_OK;
        }
        release_unknown(pin, "unused pin");
    }

    release_unknown(pins, "pin enum");
    return VFW_E_NO_MORE_ITEMS;
}

static void probe_pin_media_types(IPinLike* pin, const char* label)
{
    IEnumMediaTypesLike* media_enum;
    AMMediaType* mt;
    ULONG fetched;
    HRESULT hr;
    int index;

    media_enum = NULL;
    hr = pin->lpVtbl->EnumMediaTypes(pin, (void**)&media_enum);
    log_line("%s EnumMediaTypes hr=0x%08lx enum=%p", label, hr, media_enum);
    if (FAILED(hr) || !media_enum) return;

    index = 0;
    while (index < 16) {
        mt = NULL;
        fetched = 0;
        hr = media_enum->lpVtbl->Next(media_enum, 1, &mt, &fetched);
        log_line("%s EnumMediaTypes Next index=%d hr=0x%08lx fetched=%lu mt=%p",
                 label, index, hr, fetched, mt);
        if (hr != S_OK || fetched != 1 || !mt) break;
        log_media_type(label, mt);
        free_media_type(mt);
        ++index;
    }
    release_unknown(media_enum, "media type enum");
}

static HRESULT try_connect_type(IGraphBuilderLike* graph, IPinLike* out_pin,
                                IPinLike* in_pin, const char* label,
                                const GUID* subtype, DWORD compression,
                                LONG width, LONG height,
                                DWORD image_size, BOOL temporal,
                                const GUID* format_type)
{
    AMMediaType mt;
    VideoInfoHeader vih;
    HRESULT output_accept_hr;
    HRESULT accept_hr;
    HRESULT hr;

    init_raw_video_type(&mt, &vih, subtype, compression, width, height,
                        image_size, temporal, format_type);
    log_media_type(label, &mt);
    output_accept_hr = out_pin->lpVtbl->QueryAccept(out_pin, &mt);
    log_line("decoder output QueryAccept %s hr=0x%08lx", label, output_accept_hr);
    accept_hr = in_pin->lpVtbl->QueryAccept(in_pin, &mt);
    log_line("renderer QueryAccept %s hr=0x%08lx", label, accept_hr);
    hr = graph->lpVtbl->ConnectDirect(graph, out_pin, in_pin, &mt);
    log_line("decoder output -> renderer ConnectDirect %s hr=0x%08lx", label, hr);
    return hr;
}

static HRESULT try_connect_type2(IGraphBuilderLike* graph, IPinLike* out_pin,
                                 IPinLike* in_pin, const char* label,
                                 const GUID* subtype, DWORD compression,
                                 LONG width, LONG height,
                                 DWORD image_size, BOOL temporal)
{
    AMMediaType mt;
    VideoInfoHeader2 vih;
    HRESULT output_accept_hr;
    HRESULT accept_hr;
    HRESULT hr;

    init_raw_video2_type(&mt, &vih, subtype, compression, width, height,
                         image_size, temporal);
    if (graph_has_command_flag(L"--renderer-square-aspect")) {
        vih.rcSource.left = 0;
        vih.rcSource.top = 0;
        vih.rcSource.right = width;
        vih.rcSource.bottom = height;
        vih.rcTarget.left = 0;
        vih.rcTarget.top = 0;
        vih.rcTarget.right = width;
        vih.rcTarget.bottom = height;
        vih.dwPictAspectRatioX = 1;
        vih.dwPictAspectRatioY = 1;
        log_line("decoder output renderer-square-aspect enabled source=0,0,%ld,%ld target=0,0,%ld,%ld aspect=1:1",
                 width, height, width, height);
    }
    log_media_type(label, &mt);
    output_accept_hr = out_pin->lpVtbl->QueryAccept(out_pin, &mt);
    log_line("decoder output QueryAccept %s hr=0x%08lx", label, output_accept_hr);
    accept_hr = in_pin->lpVtbl->QueryAccept(in_pin, &mt);
    log_line("renderer QueryAccept %s hr=0x%08lx", label, accept_hr);
    hr = graph->lpVtbl->ConnectDirect(graph, out_pin, in_pin, &mt);
    log_line("decoder output -> renderer ConnectDirect %s hr=0x%08lx", label, hr);
    return hr;
}

static BYTE* read_file(const WCHAR* path, DWORD* out_size)
{
    HANDLE file;
    DWORD size;
    DWORD read_bytes;
    BYTE* data;

    if (out_size) *out_size = 0;
    file = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING,
                       FILE_ATTRIBUTE_NORMAL, NULL);
    log_line("CreateFile sample %ls handle=%p gle=%lu", path, file, GetLastError());
    if (file == INVALID_HANDLE_VALUE) return NULL;
    size = GetFileSize(file, NULL);
    data = (BYTE*)LocalAlloc(LPTR, size);
    if (!data) {
        CloseHandle(file);
        return NULL;
    }
    read_bytes = 0;
    if (!ReadFile(file, data, size, &read_bytes, NULL) || read_bytes != size) {
        log_line("ReadFile sample failed read=%lu size=%lu gle=%lu",
                 read_bytes, size, GetLastError());
        LocalFree(data);
        CloseHandle(file);
        return NULL;
    }
    CloseHandle(file);
    if (out_size) *out_size = size;
    return data;
}

static void init_sample(ProbeMediaSample* sample, BYTE* data, DWORD size)
{
    ZeroMemory(sample, sizeof(*sample));
    sample->sample.lpVtbl = &g_sample_vtbl;
    sample->refs = 1;
    sample->data = data;
    sample->size = (long)size;
    sample->actual = (long)size;
    sample->sync_point = TRUE;
    sample->discontinuity = TRUE;
    sample->start = 0;
    sample->stop = 333667;
}

static ProbeMediaSample* alloc_sample_copy(const BYTE* data, DWORD size)
{
    ProbeMediaSample* sample;
    BYTE* copy;

    if (!data || size == 0) return NULL;
    sample = (ProbeMediaSample*)LocalAlloc(LPTR, sizeof(ProbeMediaSample));
    if (!sample) return NULL;
    copy = (BYTE*)LocalAlloc(LPTR, size);
    if (!copy) {
        LocalFree(sample);
        return NULL;
    }
    CopyMemory(copy, data, size);
    init_sample(sample, copy, size);
    sample->heap_allocated = TRUE;
    sample->owns_data = TRUE;
    return sample;
}

HardwareH264Graph *hardware_h264_graph_create(void)
{
    HardwareH264Graph *graph;

    graph = (HardwareH264Graph*)LocalAlloc(LPTR, sizeof(HardwareH264Graph));
    return graph;
}

void hardware_h264_graph_close(HardwareH264Graph *g)
{
    HRESULT hr;
    int ret_uninit;

    if (!g) return;
    log_line("hardware graph close opened=%d frames=%ld", g->opened, g->frames_pushed);
    if (g->media_control) {
        hr = g->media_control->lpVtbl->Stop(g->media_control);
        log_line("IMediaControl::Stop hr=0x%08lx", hr);
    }
    if (g->renderer) {
        hr = g->renderer->lpVtbl->Stop(g->renderer);
        log_line("renderer Stop hr=0x%08lx", hr);
    }
    if (g->dipo_source) {
        hr = g->dipo_source->lpVtbl->Stop(g->dipo_source);
        log_line("DipoSourceFilter Stop hr=0x%08lx", hr);
    }
    if (g->decoder) {
        hr = g->decoder->lpVtbl->Stop(g->decoder);
        log_line("decoder Stop hr=0x%08lx", hr);
    }
    if (g->dipo_h264_buffer_initialized && g->dipo_uninitialize_h264_buffer) {
        ret_uninit = g->dipo_uninitialize_h264_buffer();
        log_line("DipoClient dipo_adapter_uninitialize_h264_buffer ret=%d",
                 ret_uninit);
        g->dipo_h264_buffer_initialized = 0;
    }
    if (g->graph && g->renderer_in) {
        hr = g->graph->lpVtbl->Disconnect(g->graph, g->renderer_in);
        log_line("graph Disconnect renderer input hr=0x%08lx", hr);
    }
    if (g->graph && g->decoder_out) {
        hr = g->graph->lpVtbl->Disconnect(g->graph, g->decoder_out);
        log_line("graph Disconnect decoder output hr=0x%08lx", hr);
    }
    if (g->graph && g->decoder_in) {
        hr = g->graph->lpVtbl->Disconnect(g->graph, g->decoder_in);
        log_line("graph Disconnect decoder input hr=0x%08lx", hr);
    }
    if (g->graph && g->dipo_source_out) {
        hr = g->graph->lpVtbl->Disconnect(g->graph, g->dipo_source_out);
        log_line("graph Disconnect DipoSourceFilter output hr=0x%08lx", hr);
    }
    if (g->source_pin.connected) g->source_pin.pin.lpVtbl->Disconnect(&g->source_pin.pin);
    if (g->bridge_input.connected) g->bridge_input.pin.lpVtbl->Disconnect(&g->bridge_input.pin);
    if (g->bridge_output.connected) g->bridge_output.pin.lpVtbl->Disconnect(&g->bridge_output.pin);
    if (g->dipo_source_out) g->dipo_source_out->lpVtbl->Disconnect(g->dipo_source_out);
    if (g->decoder_out) g->decoder_out->lpVtbl->Disconnect(g->decoder_out);
    if (g->renderer_in) g->renderer_in->lpVtbl->Disconnect(g->renderer_in);
    if (g->graph && g->renderer) {
        hr = g->graph->lpVtbl->RemoveFilter(g->graph, g->renderer);
        log_line("graph RemoveFilter renderer hr=0x%08lx", hr);
    }
    if (g->graph && g->decoder) {
        hr = g->graph->lpVtbl->RemoveFilter(g->graph, g->decoder);
        log_line("graph RemoveFilter decoder hr=0x%08lx", hr);
    }
    if (g->graph && g->dipo_source) {
        hr = g->graph->lpVtbl->RemoveFilter(g->graph, g->dipo_source);
        log_line("graph RemoveFilter DipoSourceFilter hr=0x%08lx", hr);
    }
    release_unknown(g->bridge.renderer_mem_input, "bridge renderer IMemInputPin");
    release_unknown(g->decoder_mem_input, "decoder IMemInputPin");
    release_unknown(g->renderer_in, "renderer input pin");
    release_unknown(g->decoder_out, "decoder output pin");
    release_unknown(g->decoder_in, "decoder input pin");
    release_unknown(g->dipo_source_out, "DipoSourceFilter output pin");
    release_unknown(g->renderer, "renderer");
    release_unknown(g->decoder, "decoder");
    release_unknown(g->dipo_source, "DipoSourceFilter");
    release_unknown(g->media_control, "IMediaControl");
    release_unknown(g->graph, "graph");
    if (g->dipo_client_dll) {
        FreeLibrary(g->dipo_client_dll);
    }
    if (g->dipo_source_dll) {
        FreeLibrary(g->dipo_source_dll);
    }
    if (g->com_initialized) CoUninitialize();
    ZeroMemory(g, sizeof(*g));
    if (g_log != INVALID_HANDLE_VALUE) {
        CloseHandle(g_log);
        g_log = INVALID_HANDLE_VALUE;
    }
}

void hardware_h264_graph_destroy(HardwareH264Graph *g)
{
    if (!g) return;
    hardware_h264_graph_close(g);
    LocalFree(g);
}

int hardware_h264_graph_open(HardwareH264Graph *g, unsigned long width,
                             unsigned long height)
{
    HRESULT hr;
    DWORD nv2x_sample_size;

    if (!g) return 0;
    if (g->opened) return 1;
    if (width == 0) width = 748;
    if (height == 0) height = 480;
    g->use_dipo_source_filter = graph_should_use_dipo_source_filter();
    nv2x_sample_size = graph_nv2x_sample_size((LONG)width, (LONG)height);

    g_log = CreateFileW(L"\\Temp\\hardware_h264_graph.log",
                        GENERIC_WRITE, FILE_SHARE_READ, NULL, CREATE_ALWAYS,
                        FILE_ATTRIBUTE_NORMAL, NULL);
    log_line("hardware graph open width=%lu height=%lu nv2x_sample_size=%lu dipo_source_filter=%d",
             width, height, nv2x_sample_size, g->use_dipo_source_filter);

    hr = CoInitializeEx(NULL, COINIT_MULTITHREADED);
    log_line("CoInitializeEx hr=0x%08lx", hr);
    if (hr == RPC_E_CHANGED_MODE) {
        log_line("COM already initialized in another mode; continuing");
    } else if (FAILED(hr)) {
        return 0;
    } else {
        g->com_initialized = 1;
    }

    register_filter_dll(L"\\Windows\\DecoderFilterH264.dll");
    register_filter_dll(L"\\Windows\\DTDVideoRenderer.dll");

    hr = CoCreateInstance(&CLSID_FilterGraphLocal, NULL, CLSCTX_INPROC_SERVER,
                          &IID_IGraphBuilderLocal, (void**)&g->graph);
    log_line("CoCreateInstance FilterGraph hr=0x%08lx graph=%p", hr, g->graph);
    if (FAILED(hr) || !g->graph) goto fail;
#if SPA_ENABLE_GRAPH_MEDIA_CONTROL
    hr = g->graph->lpVtbl->QueryInterface(g->graph, &IID_IMediaControlLocal,
                                          (void**)&g->media_control);
    log_line("FilterGraph QueryInterface IMediaControl hr=0x%08lx media_control=%p",
             hr, g->media_control);
#else
    log_line("FilterGraph IMediaControl disabled reason=SetDefaultSyncSource_blocks_on_device");
#endif

    hr = CoCreateInstance(&CLSID_RenesasH264Decoder, NULL, CLSCTX_INPROC_SERVER,
                          &IID_IBaseFilterLocal, (void**)&g->decoder);
    log_line("CoCreateInstance DecoderFilterH264 hr=0x%08lx filter=%p", hr, g->decoder);
    if (FAILED(hr) || !g->decoder) goto fail;
    hr = g->graph->lpVtbl->AddFilter(g->graph, g->decoder, L"Renesas H264 Decoder");
    log_line("IGraphBuilder::AddFilter decoder hr=0x%08lx", hr);

    hr = CoCreateInstance(&CLSID_DtdVideoRenderer, NULL, CLSCTX_INPROC_SERVER,
                          &IID_IBaseFilterLocal, (void**)&g->renderer);
    log_line("CoCreateInstance DTDVideoRenderer hr=0x%08lx filter=%p", hr, g->renderer);
    if (FAILED(hr) || !g->renderer) goto fail;
    hr = g->graph->lpVtbl->AddFilter(g->graph, g->renderer, L"DTD Video Renderer");
    log_line("IGraphBuilder::AddFilter renderer hr=0x%08lx", hr);

    hr = find_pin(g->decoder, PINDIR_INPUT, &g->decoder_in, "decoder");
    log_line("find decoder input hr=0x%08lx pin=%p", hr, g->decoder_in);
    if (FAILED(hr) || !g->decoder_in) goto fail;

    if (g->use_dipo_source_filter) {
        hr = create_dipo_source_filter(g);
        if (FAILED(hr)) goto fail;
        hr = find_pin(g->dipo_source, PINDIR_OUTPUT, &g->dipo_source_out,
                      "DipoSourceFilter");
        log_line("find DipoSourceFilter output hr=0x%08lx pin=%p",
                 hr, g->dipo_source_out);
        if (FAILED(hr) || !g->dipo_source_out) goto fail;
        probe_pin_media_types(g->dipo_source_out, "DipoSourceFilter output");
        hr = g->graph->lpVtbl->Connect(g->graph,
                                       g->dipo_source_out,
                                       g->decoder_in);
        log_line("DipoSourceFilter output -> decoder graph Connect hr=0x%08lx", hr);
        if (FAILED(hr)) {
            hr = g->dipo_source_out->lpVtbl->Connect(g->dipo_source_out,
                                                     g->decoder_in,
                                                     NULL);
            log_line("DipoSourceFilter output -> decoder pin Connect(NULL) hr=0x%08lx",
                     hr);
        }
        if (FAILED(hr)) goto fail;
        if (!dipo_client_open_queue(g)) {
            hr = E_FAIL;
            goto fail;
        }
        log_line("hardware graph using native DipoSourceFilter queue");
    } else {
        init_media_type(&g->source_pin, (LONG)width, (LONG)height);
        log_media_type("custom H264 source native-parity type", &g->source_pin.mt);
        hr = g->source_pin.pin.lpVtbl->Connect(&g->source_pin.pin,
                                               g->decoder_in,
                                               &g->source_pin.mt);
        log_line("custom source -> decoder Connect hr=0x%08lx", hr);
        if (FAILED(hr)) goto fail;
    }

    hr = find_pin(g->decoder, PINDIR_OUTPUT, &g->decoder_out, "decoder");
    log_line("find decoder output hr=0x%08lx pin=%p", hr, g->decoder_out);
    if (FAILED(hr) || !g->decoder_out) goto fail;
    hr = find_pin(g->renderer, PINDIR_INPUT, &g->renderer_in, "renderer");
    log_line("find renderer input hr=0x%08lx pin=%p", hr, g->renderer_in);
    if (FAILED(hr) || !g->renderer_in) goto fail;

    probe_pin_media_types(g->decoder_out, "decoder output");
    probe_pin_media_types(g->renderer_in, "renderer input");

#if SPA_ENABLE_DIRECT_RENDERER_CONNECT
    if (graph_has_command_flag(L"--bridge-decoder-output")) {
        log_line("direct decoder->renderer connection skipped flag=bridge-decoder-output");
        hr = VFW_E_TYPE_NOT_ACCEPTED;
    } else {
        hr = try_connect_type2(g->graph, g->decoder_out, g->renderer_in,
                               "direct NV2X/Vih2",
                               &MEDIASUBTYPE_NV2XLocal, 0x3158324e,
                               (LONG)width, (LONG)height,
                               nv2x_sample_size, TRUE);
        if (FAILED(hr)) {
            hr = try_connect_type(g->graph, g->decoder_out, g->renderer_in,
                                  "direct NV2X/Vih",
                                  &MEDIASUBTYPE_NV2XLocal, 0x3158324e,
                                  (LONG)width, (LONG)height,
                                  nv2x_sample_size, TRUE,
                                  &FORMAT_VideoInfoLocal);
        }
        if (SUCCEEDED(hr)) {
            log_line("hardware graph using direct decoder->renderer connection");
            goto filters_connected;
        }
    }
    log_line("direct decoder->renderer connection failed; falling back to bridge");
#else
    log_line("direct decoder->renderer connection disabled; using bridge");
#endif

    ZeroMemory(&g->bridge_output, sizeof(g->bridge_output));
    g->bridge_output.pin.lpVtbl = &g_source_pin_vtbl;
    g->bridge_output.refs = 1;
    init_raw_video2_type(&g->bridge_output.mt, &g->bridge_output.vih2,
                         &MEDIASUBTYPE_NV2XLocal, 0x3158324e,
                         (LONG)width, (LONG)height,
                         nv2x_sample_size, TRUE);
    if (graph_has_command_flag(L"--renderer-square-aspect")) {
        g->bridge_output.vih2.rcSource.left = 0;
        g->bridge_output.vih2.rcSource.top = 0;
        g->bridge_output.vih2.rcSource.right = (LONG)width;
        g->bridge_output.vih2.rcSource.bottom = (LONG)height;
        g->bridge_output.vih2.rcTarget.left = 0;
        g->bridge_output.vih2.rcTarget.top = 0;
        g->bridge_output.vih2.rcTarget.right = (LONG)width;
        g->bridge_output.vih2.rcTarget.bottom = (LONG)height;
        g->bridge_output.vih2.dwPictAspectRatioX = 1;
        g->bridge_output.vih2.dwPictAspectRatioY = 1;
        log_line("bridge output renderer-square-aspect enabled source=0,0,%ld,%ld target=0,0,%ld,%ld aspect=1:1",
                 (LONG)width, (LONG)height, (LONG)width, (LONG)height);
    }
    g->bridge.output = &g->bridge_output;
    g->bridge.input = &g->bridge_input;
    g->bridge.renderer_mem_input = NULL;
    init_bridge_input(&g->bridge_input, &g->bridge,
                      (LONG)width, (LONG)height);

    hr = g->bridge_output.pin.lpVtbl->Connect(&g->bridge_output.pin,
                                              g->renderer_in,
                                              &g->bridge_output.mt);
    log_line("bridge output -> renderer input Connect hr=0x%08lx", hr);
    if (FAILED(hr)) goto fail;
    hr = g->renderer_in->lpVtbl->QueryInterface(g->renderer_in,
                                                &IID_IMemInputPinLocal,
                                                (void**)&g->bridge.renderer_mem_input);
    log_line("renderer input QueryInterface IMemInputPin hr=0x%08lx mem=%p",
             hr, g->bridge.renderer_mem_input);
    if (FAILED(hr) || !g->bridge.renderer_mem_input) goto fail;
    hr = g->decoder_out->lpVtbl->Connect(g->decoder_out, &g->bridge_input.pin,
                                         &g->bridge_input.mt);
    log_line("decoder output -> bridge input Connect hr=0x%08lx", hr);
    if (FAILED(hr)) goto fail;

filters_connected:
#if SPA_ENABLE_GRAPH_MEDIA_CONTROL
    hr = g->graph->lpVtbl->SetDefaultSyncSource(g->graph);
    log_line("IGraphBuilder::SetDefaultSyncSource hr=0x%08lx", hr);
    if (g->media_control) {
        LONG state;
        hr = g->media_control->lpVtbl->Pause(g->media_control);
        log_line("IMediaControl::Pause hr=0x%08lx", hr);
        state = -1;
        hr = g->media_control->lpVtbl->GetState(g->media_control, 1000, &state);
        log_line("IMediaControl::GetState after Pause hr=0x%08lx state=%ld", hr, state);
    }
#endif
    hr = g->decoder->lpVtbl->Pause(g->decoder);
    log_line("decoder Pause hr=0x%08lx", hr);
    hr = g->renderer->lpVtbl->Pause(g->renderer);
    log_line("renderer Pause hr=0x%08lx", hr);
    if (g->dipo_source) {
        hr = g->dipo_source->lpVtbl->Pause(g->dipo_source);
        log_line("DipoSourceFilter Pause hr=0x%08lx", hr);
    }
    hr = g->decoder->lpVtbl->Run(g->decoder, 0);
    log_line("decoder Run hr=0x%08lx", hr);
    hr = g->renderer->lpVtbl->Run(g->renderer, 0);
    log_line("renderer Run hr=0x%08lx", hr);
    renderer_put_window_style(g->renderer, 5, "hardware graph");
    if (g->dipo_source) {
        hr = g->dipo_source->lpVtbl->Run(g->dipo_source, 0);
        log_line("DipoSourceFilter Run hr=0x%08lx", hr);
    }

    if (g->use_dipo_source_filter) {
        if (g->dipo_source_out) {
            hr = g->dipo_source_out->lpVtbl->NewSegment(g->dipo_source_out,
                                                        0,
                                                        0x7fffffffffffffffI64,
                                                        1.0);
            log_line("DipoSourceFilter output NewSegment hr=0x%08lx", hr);
        }
        log_line("decoder input IMemInputPin skipped reason=native_DipoSourceFilter_push_thread");
    } else {
        hr = g->decoder_in->lpVtbl->QueryInterface(g->decoder_in,
                                                   &IID_IMemInputPinLocal,
                                                   (void**)&g->decoder_mem_input);
        log_line("decoder input QueryInterface IMemInputPin hr=0x%08lx mem=%p",
                 hr, g->decoder_mem_input);
        if (FAILED(hr) || !g->decoder_mem_input) goto fail;
        hr = g->decoder_in->lpVtbl->NewSegment(g->decoder_in,
                                               0,
                                               0x7fffffffffffffffI64,
                                               1.0);
        log_line("decoder input NewSegment hr=0x%08lx", hr);
    }
#if SPA_ENABLE_GRAPH_MEDIA_CONTROL
    if (g->media_control) {
        LONG state;
        hr = g->media_control->lpVtbl->Run(g->media_control);
        log_line("IMediaControl::Run hr=0x%08lx", hr);
        state = -1;
        hr = g->media_control->lpVtbl->GetState(g->media_control, 1000, &state);
        log_line("IMediaControl::GetState after Run hr=0x%08lx state=%ld", hr, state);
    }
#endif

    g->opened = 1;
    g->next_sample_time = 0;
    log_line("hardware graph open complete");
    return 1;

fail:
    log_line("hardware graph open failed hr=0x%08lx", hr);
    hardware_h264_graph_close(g);
    return 0;
}

int hardware_h264_graph_push_avcc(HardwareH264Graph *g, const unsigned char *data,
                                  unsigned long length, unsigned long pts_low,
                                  unsigned long pts_high)
{
    ProbeMediaSample* sample;
    HRESULT hr;
    LONG frame;
    ULONG refs;
    int send_ret;

    if (!g || !g->opened || !data || length == 0) return 0;
    if (g->use_dipo_source_filter) {
        if (!g->dipo_send_h264) {
            log_line("DipoSourceFilter push failed reason=dipo_send_h264_missing");
            return 0;
        }
        frame = InterlockedIncrement(&g->frames_pushed);
        send_ret = g->dipo_send_h264(data, length, pts_low, pts_high);
        if (frame <= 10 || (frame % 60) == 0 || send_ret != 0) {
            log_line("DipoSourceFilter queue push frame=%ld len=%lu pts=%lu:%lu ret=%d",
                     frame, length, pts_high, pts_low, send_ret);
        }
        return send_ret == 0;
    }
    if (!g->decoder_mem_input) return 0;
    sample = alloc_sample_copy(data, length);
    if (!sample) {
        log_line("hardware graph push allocation failed len=%lu", length);
        return 0;
    }
    frame = InterlockedIncrement(&g->frames_pushed);
    sample->start = g->next_sample_time;
    sample->stop = sample->start + 333667;
    g->next_sample_time = sample->stop;
    sample->discontinuity = (frame == 1);
    hr = g->decoder_mem_input->lpVtbl->Receive(g->decoder_mem_input, &sample->sample);
    refs = sample->sample.lpVtbl->Release(&sample->sample);
    if (frame <= 10 || (frame % 60) == 0 || FAILED(hr)) {
        log_line("hardware graph push frame=%ld len=%lu src_pts=%lu:%lu graph_time=%ld:%ld hr=0x%08lx sample_refs=%lu",
                 frame, length, pts_high, pts_low,
                 (long)(g->next_sample_time - 333667), (long)g->next_sample_time,
                 hr, refs);
    }
    return SUCCEEDED(hr);
}

unsigned long hardware_h264_graph_frames(HardwareH264Graph *g)
{
    return g ? (unsigned long)g->frames_pushed : 0;
}

static void fill_nv2x_pattern(BYTE* data, DWORD size, LONG width, LONG height,
                              LONG stride, unsigned long frame)
{
    DWORD y_size;
    DWORD i;
    LONG x;
    LONG y;
    LONG box_x;
    LONG box_y;

    if (!data || size == 0 || width <= 0 || height <= 0 || stride <= 0) {
        return;
    }

    y_size = (DWORD)(stride * height);
    if (y_size > size) {
        y_size = size;
    }

    box_x = (LONG)((frame * 13) % (unsigned long)(width > 80 ? width - 80 : width));
    box_y = (LONG)((frame * 7) % (unsigned long)(height > 80 ? height - 80 : height));

    for (y = 0; y < height && (DWORD)(y * stride) < y_size; ++y) {
        BYTE* row = data + y * stride;
        for (x = 0; x < width && (DWORD)(y * stride + x) < y_size; ++x) {
            BYTE value = (BYTE)(32 + ((x + frame * 3) % 160));
            if (x >= box_x && x < box_x + 80 && y >= box_y && y < box_y + 80) {
                value = (BYTE)(200 + (frame % 40));
            }
            row[x] = value;
        }
        for (; x < stride && (DWORD)(y * stride + x) < y_size; ++x) {
            row[x] = row[width - 1];
        }
    }

    for (i = y_size; i + 1 < size; i += 2) {
        data[i] = (BYTE)(64 + ((frame * 5) & 0x7f));
        data[i + 1] = (BYTE)(192 - ((frame * 3) & 0x7f));
    }
}

static void fill_nv2x_solid(BYTE* data, DWORD size, LONG height, LONG stride)
{
    DWORD y_size;
    DWORD i;

    if (!data || size == 0 || height <= 0 || stride <= 0) {
        return;
    }

    y_size = (DWORD)(stride * height);
    if (y_size > size) {
        y_size = size;
    }

    memset(data, 0xd8, y_size);
    for (i = y_size; i + 1 < size; i += 2) {
        data[i] = 0x80;
        data[i + 1] = 0x80;
    }
}

static LONG align_up_long(LONG value, LONG alignment)
{
    if (alignment <= 0) {
        return value;
    }
    return ((value + alignment - 1) / alignment) * alignment;
}

int hardware_h264_renderer_pattern_run(unsigned long width,
                                       unsigned long height,
                                       unsigned long duration_ms)
{
    IGraphBuilderLike* graph;
    IBaseFilterLike* renderer;
    IPinLike* renderer_in;
    IMemInputPinLike* renderer_mem_input;
    ProbeOutputPin source;
    ProbeMediaSample sample;
    AMMediaType mt;
    VideoInfoHeader2 vih2;
    BYTE* buffer;
    BYTE* phys_buffer;
    BYTE* localmem_buffer;
    DWORD phys_address;
    DWORD localmem_address;
    DWORD sample_size;
    LONG stride;
    LONG plane_height;
    int native_vsp_layout;
    int address_sample_mode;
    int solid_color_mode;
    int physmem_sample_mode;
    int localmem_sample_mode;
    AllocPhysMemFn alloc_phys_mem;
    FreePhysMemFn free_phys_mem;
    CacheRangeFlushFn cache_range_flush;
    HMODULE localmem_dll;
    PhysicalMemoryIoControlFn localmem_io_control;
    HRESULT hr;
    DWORD start_tick;
    unsigned long frame;
    int ok;
    int com_initialized;

    graph = NULL;
    renderer = NULL;
    renderer_in = NULL;
    renderer_mem_input = NULL;
    buffer = NULL;
    phys_buffer = NULL;
    localmem_buffer = NULL;
    phys_address = 0;
    localmem_address = 0;
    sample_size = 0;
    ZeroMemory(&source, sizeof(source));
    ok = 0;
    com_initialized = 0;
    alloc_phys_mem = NULL;
    free_phys_mem = NULL;
    cache_range_flush = NULL;
    localmem_dll = NULL;
    localmem_io_control = NULL;

    if (width == 0) width = 748;
    if (height == 0) height = 480;
    if (duration_ms == 0) duration_ms = 30000;
    native_vsp_layout = !graph_has_command_flag(L"--renderer-tight-stride");
    address_sample_mode = !graph_has_command_flag(L"--renderer-raw-payload");
    solid_color_mode = graph_has_command_flag(L"--solid-color");
    physmem_sample_mode = graph_has_command_flag(L"--physmem-sample");
    localmem_sample_mode = graph_has_command_flag(L"--localmem-sample");
    if (localmem_sample_mode && physmem_sample_mode) {
        log_line("DISPLAY_LAB_ERROR reason=conflicting_memory_modes localmem_sample=1 physmem_sample=1");
        physmem_sample_mode = 0;
    }

    g_log = CreateFileW(L"\\Temp\\hardware_h264_graph.log",
                        GENERIC_WRITE, FILE_SHARE_READ, NULL, CREATE_ALWAYS,
                        FILE_ATTRIBUTE_NORMAL, NULL);
    log_line("DISPLAY_LAB_EDGE=DTDVideoRenderer.IMemInputPin");
    log_line("DISPLAY_LAB_SOURCE=synthetic_nv2x no_carplay=1 no_dipo=1 no_decoder=1");
    log_line("renderer pattern open width=%lu height=%lu duration=%lu",
             width, height, duration_ms);

    hr = CoInitializeEx(NULL, COINIT_MULTITHREADED);
    log_line("renderer pattern CoInitializeEx hr=0x%08lx", hr);
    if (hr == RPC_E_CHANGED_MODE) {
        log_line("renderer pattern COM already initialized in another mode; continuing");
    } else if (FAILED(hr)) {
        goto cleanup;
    } else {
        com_initialized = 1;
    }

    register_filter_dll(L"\\Windows\\DTDVideoRenderer.dll");
    hr = CoCreateInstance(&CLSID_FilterGraphLocal, NULL, CLSCTX_INPROC_SERVER,
                          &IID_IGraphBuilderLocal, (void**)&graph);
    log_line("renderer pattern CoCreateInstance FilterGraph hr=0x%08lx graph=%p",
             hr, graph);
    if (FAILED(hr) || !graph) goto cleanup;

    hr = CoCreateInstance(&CLSID_DtdVideoRenderer, NULL, CLSCTX_INPROC_SERVER,
                          &IID_IBaseFilterLocal, (void**)&renderer);
    log_line("renderer pattern CoCreateInstance DTDVideoRenderer hr=0x%08lx filter=%p",
             hr, renderer);
    if (FAILED(hr) || !renderer) goto cleanup;

    hr = graph->lpVtbl->AddFilter(graph, renderer, L"DTD Video Renderer");
    log_line("renderer pattern AddFilter renderer hr=0x%08lx", hr);

    hr = find_pin(renderer, PINDIR_INPUT, &renderer_in, "renderer pattern renderer");
    log_line("renderer pattern find renderer input hr=0x%08lx pin=%p", hr, renderer_in);
    if (FAILED(hr) || !renderer_in) goto cleanup;
    probe_pin_media_types(renderer_in, "renderer pattern renderer input");

    if (native_vsp_layout) {
        stride = 2048;
        plane_height = align_up_long((LONG)height, 32);
    } else {
        stride = ((LONG)width + 15) & ~15;
        plane_height = align_up_long((LONG)height, 32);
    }
    sample_size = (DWORD)(stride * plane_height * 3 / 2);
    if (!native_vsp_layout && sample_size < 539520 && width == 748 && height == 480) {
        sample_size = 539520;
    }
    log_line("DISPLAY_LAB_BUFFER_LAYOUT format=NV2X stride=%ld plane_height=%ld sample_size=%lu native_vsp_layout=%d sample_payload=%s fill=%s physmem=%d localmem=%d",
             stride,
             plane_height,
             sample_size,
             native_vsp_layout,
             address_sample_mode ? "address32" : "raw_pixels",
             solid_color_mode ? "solid_y216_uv128" : "moving_pattern",
             physmem_sample_mode,
             localmem_sample_mode);

    init_raw_video2_type(&mt, &vih2, &MEDIASUBTYPE_NV2XLocal, 0x3158324e,
                         (LONG)width, (LONG)height, sample_size, TRUE);
    if (graph_has_command_flag(L"--native-player-media") ||
        graph_has_command_flag(L"--show-rect-media")) {
        vih2.rcSource.left = 0;
        vih2.rcSource.top = 0;
        vih2.rcSource.right = (LONG)width;
        vih2.rcSource.bottom = (LONG)height;
        vih2.rcTarget.left = 0;
        vih2.rcTarget.top = 0;
        vih2.rcTarget.right = (LONG)width;
        vih2.rcTarget.bottom = (LONG)height;
        vih2.dwPictAspectRatioX = 1;
        vih2.dwPictAspectRatioY = 1;
        log_line("DISPLAY_LAB_MEDIA_RECTS source=0,0,%ld,%ld target=0,0,%ld,%ld aspect=1:1",
                 (LONG)width, (LONG)height, (LONG)width, (LONG)height);
    }
    log_media_type("renderer pattern direct NV2X/Vih2", &mt);

    ZeroMemory(&source, sizeof(source));
    source.pin.lpVtbl = &g_source_pin_vtbl;
    source.refs = 1;
    source.mt = mt;
    source.vih2 = vih2;
    source.mt.pbFormat = (BYTE*)&source.vih2;

    hr = source.pin.lpVtbl->Connect(&source.pin, renderer_in, &source.mt);
    log_line("renderer pattern source -> renderer Connect hr=0x%08lx", hr);
    if (FAILED(hr)) goto cleanup;

    hr = renderer_in->lpVtbl->QueryInterface(renderer_in, &IID_IMemInputPinLocal,
                                             (void**)&renderer_mem_input);
    log_line("renderer pattern renderer input QueryInterface IMemInputPin hr=0x%08lx mem=%p",
             hr, renderer_mem_input);
    if (FAILED(hr) || !renderer_mem_input) goto cleanup;

    hr = renderer->lpVtbl->Pause(renderer);
    log_line("renderer pattern renderer Pause hr=0x%08lx", hr);
    hr = renderer->lpVtbl->Run(renderer, 0);
    log_line("renderer pattern renderer Run hr=0x%08lx", hr);
    renderer_put_window_style(renderer, 5, "renderer pattern");
    hr = renderer_in->lpVtbl->NewSegment(renderer_in, 0, 0x7fffffffffffffffI64, 1.0);
    log_line("renderer pattern renderer input NewSegment hr=0x%08lx", hr);

    if (localmem_sample_mode) {
        cache_range_flush = (CacheRangeFlushFn)graph_get_coredll_proc(L"CacheRangeFlush");
        localmem_address = graph_get_localmem_address_flag();
        localmem_io_control = graph_get_physical_memory_iocontrol(&localmem_dll);
        if (!graph_map_local_memory(localmem_io_control,
                                    localmem_address,
                                    sample_size,
                                    &localmem_buffer)) {
            log_line("DISPLAY_LAB_LOCALMEM_MAP failed aborting local=0x%08lx size=%lu",
                     localmem_address,
                     sample_size);
            goto cleanup;
        }
        log_line("DISPLAY_LAB_LOCALMEM_SAMPLE local=0x%08lx mapped=%p size=%lu",
                 localmem_address,
                 localmem_buffer,
                 sample_size);
    } else if (physmem_sample_mode) {
        alloc_phys_mem = (AllocPhysMemFn)graph_get_coredll_proc(L"AllocPhysMem");
        free_phys_mem = (FreePhysMemFn)graph_get_coredll_proc(L"FreePhysMem");
        cache_range_flush = (CacheRangeFlushFn)graph_get_coredll_proc(L"CacheRangeFlush");
        graph_try_alloc_physmem(alloc_phys_mem,
                                free_phys_mem,
                                cache_range_flush,
                                sample_size,
                                0x00000004,
                                0x00000fff,
                                0,
                                &phys_buffer,
                                &phys_address);
        if (!phys_buffer || phys_address == 0) {
            log_line("DISPLAY_LAB_PHYSMEM_ALLOC failed aborting_without_virtual_fallback=1");
            goto cleanup;
        }
    }

    buffer = localmem_buffer ? localmem_buffer : (phys_buffer ? phys_buffer : (BYTE*)LocalAlloc(LPTR, sample_size));
    if (!buffer) {
        log_line("renderer pattern allocation failed size=%lu", sample_size);
        goto cleanup;
    }

    start_tick = GetTickCount();
    frame = 0;
    while (GetTickCount() - start_tick < duration_ms) {
        ULONG refs;
        DWORD source_address;

        if (solid_color_mode) {
            fill_nv2x_solid(buffer, sample_size, plane_height, stride);
        } else {
            fill_nv2x_pattern(buffer, sample_size, (LONG)width, plane_height, stride, frame);
        }
        if (cache_range_flush && (phys_buffer || localmem_buffer)) {
            cache_range_flush(buffer, sample_size, 0x1);
        }
        source_address = localmem_buffer ? localmem_address : (phys_buffer ? phys_address : (DWORD)buffer);
        if (address_sample_mode) {
            init_sample(&sample, (BYTE*)&source_address, sizeof(source_address));
        } else {
            init_sample(&sample, buffer, sample_size);
        }
        sample.sync_point = TRUE;
        sample.discontinuity = (frame == 0);
        sample.start = (REFERENCE_TIME)frame * 333667;
        sample.stop = sample.start + 333667;

        hr = renderer_mem_input->lpVtbl->Receive(renderer_mem_input, &sample.sample);
        refs = sample.sample.lpVtbl->Release(&sample.sample);
        if (frame < 10 || (frame % 30) == 0 || FAILED(hr)) {
            log_line("renderer pattern push frame=%lu pixel_size=%lu sample_actual=%ld stride=%ld source=0x%08lx source_kind=%s hr=0x%08lx refs=%lu",
                     frame + 1,
                     sample_size,
                     sample.actual,
                     stride,
                     source_address,
                     localmem_buffer ? "localmem" : (phys_buffer ? "physical" : "virtual"),
                     hr,
                     refs);
        }
        if (FAILED(hr)) {
            goto cleanup;
        }
        ++frame;
        Sleep(33);
    }

    log_line("renderer pattern complete frames=%lu", frame);
    ok = 1;

cleanup:
    if (renderer) {
        hr = renderer->lpVtbl->Stop(renderer);
        log_line("renderer pattern renderer Stop hr=0x%08lx", hr);
    }
    if (graph && renderer_in) {
        hr = graph->lpVtbl->Disconnect(graph, renderer_in);
        log_line("renderer pattern graph Disconnect renderer input hr=0x%08lx", hr);
    }
    if (source.connected) source.pin.lpVtbl->Disconnect(&source.pin);
    release_unknown(renderer_mem_input, "renderer pattern renderer IMemInputPin");
    release_unknown(renderer_in, "renderer pattern renderer input pin");
    if (graph && renderer) {
        hr = graph->lpVtbl->RemoveFilter(graph, renderer);
        log_line("renderer pattern RemoveFilter renderer hr=0x%08lx", hr);
    }
    release_unknown(renderer, "renderer pattern renderer");
    release_unknown(graph, "renderer pattern graph");
    if (phys_buffer && free_phys_mem) {
        BOOL freed;

        freed = free_phys_mem(phys_buffer);
        log_line("DISPLAY_LAB_PHYSMEM_FREE virt=%p phys=0x%08lx ret=%d",
                 phys_buffer, phys_address, freed);
        buffer = NULL;
    }
    if (localmem_buffer && localmem_io_control) {
        graph_unmap_local_memory(localmem_io_control,
                                 localmem_buffer,
                                 sample_size);
        buffer = NULL;
    }
    if (buffer && buffer != phys_buffer) LocalFree(buffer);
    if (com_initialized) {
        CoUninitialize();
    }
    log_line("renderer pattern close ok=%d", ok);
    if (g_log != INVALID_HANDLE_VALUE) {
        CloseHandle(g_log);
        g_log = INVALID_HANDLE_VALUE;
    }
    return ok;
}
