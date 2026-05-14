#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif

#include <windows.h>
#include <initguid.h>
#include <fwpmu.h>

#ifndef RPC_C_AUTHN_WINNT
#define RPC_C_AUTHN_WINNT 10
#endif

#ifndef FWP_E_ALREADY_EXISTS
#define FWP_E_ALREADY_EXISTS ((DWORD)0x80320009L)
#endif

#ifndef FWP_E_FILTER_NOT_FOUND
#define FWP_E_FILTER_NOT_FOUND ((DWORD)0x80320003L)
#endif

#define MAX_ARGS 24
#define MAX_LINE 512
#define MAX_FILTER_IDS 256
#define PROTO_ICMP 1
#define PROTO_TCP 6
#define PROTO_UDP 17

// {9C9E6A74-3844-4887-8C52-10527B9CC6CE}
DEFINE_GUID(
    CE_FW_MANAGER_SUBLAYER,
    0x9c9e6a74, 0x3844, 0x4887, 0x8c, 0x52, 0x10, 0x52, 0x7b, 0x9c, 0xc6, 0xce);

static const UINT64 FILTER_WEIGHT_HIGH = 0xffffffffffffffffui64;

typedef struct CommandArgs {
    WCHAR* value[MAX_ARGS];
    UINT32 count;
} CommandArgs;

typedef struct AddRule {
    BOOL inbound;
    UINT8 protocol;
    UINT16 port;
    BOOL hasPort;
    BOOL hasRemote;
    BOOL hasInterface;
    UINT32 remoteAddress;
    UINT32 remoteMask;
    UINT32 interfaceIndex;
    WCHAR name[96];
} AddRule;

static void ClearMemoryLocal(void* ptr, DWORD size)
{
    BYTE* p = (BYTE*)ptr;
    while (size != 0) {
        *p++ = 0;
        --size;
    }
}

static UINT32 TextLen(const WCHAR* text)
{
    UINT32 len = 0;
    if (text == NULL) return 0;
    while (text[len] != 0) ++len;
    return len;
}

static WCHAR ToLowerAscii(WCHAR ch)
{
    if (ch >= L'A' && ch <= L'Z') return (WCHAR)(ch + 32);
    return ch;
}

static BOOL TextEqualsI(const WCHAR* left, const WCHAR* right)
{
    UINT32 i = 0;
    if (left == NULL || right == NULL) return FALSE;
    while (left[i] != 0 && right[i] != 0) {
        if (ToLowerAscii(left[i]) != ToLowerAscii(right[i])) return FALSE;
        ++i;
    }
    return left[i] == 0 && right[i] == 0;
}

static void CopyText(WCHAR* dst, UINT32 dstCount, const WCHAR* src)
{
    UINT32 i = 0;
    if (dstCount == 0) return;
    if (src != NULL) {
        while (src[i] != 0 && i + 1 < dstCount) {
            dst[i] = src[i];
            ++i;
        }
    }
    dst[i] = 0;
}

static void LogText(const WCHAR* text)
{
    HANDLE file;
    DWORD written;
    CHAR buffer[256];
    DWORD inIndex;
    DWORD outIndex;

    OutputDebugStringW(text);
    OutputDebugStringW(L"\r\n");

    file = CreateFileW(
        L"\\Temp\\CeFirewallManager.log",
        GENERIC_WRITE,
        FILE_SHARE_READ,
        NULL,
        OPEN_ALWAYS,
        FILE_ATTRIBUTE_NORMAL,
        NULL);
    if (file == INVALID_HANDLE_VALUE) return;

    SetFilePointer(file, 0, NULL, FILE_END);

    inIndex = 0;
    while (text[inIndex] != 0) {
        outIndex = 0;
        while (text[inIndex] != 0 && outIndex < sizeof(buffer) - 2) {
            WCHAR ch = text[inIndex++];
            buffer[outIndex++] = (ch >= 0x20 && ch <= 0x7e) ? (CHAR)ch : '?';
        }
        WriteFile(file, buffer, outIndex, &written, NULL);
    }

    buffer[0] = '\r';
    buffer[1] = '\n';
    WriteFile(file, buffer, 2, &written, NULL);
    CloseHandle(file);
}

static void LogStatus(const WCHAR* action, DWORD status)
{
    WCHAR buffer[192];
    wsprintfW(buffer, L"CeFirewallManager: %s returned 0x%08X", action, status);
    LogText(buffer);
}

static BOOL SameGuid(const GUID* left, const GUID* right)
{
    return left->Data1 == right->Data1 &&
        left->Data2 == right->Data2 &&
        left->Data3 == right->Data3 &&
        left->Data4[0] == right->Data4[0] &&
        left->Data4[1] == right->Data4[1] &&
        left->Data4[2] == right->Data4[2] &&
        left->Data4[3] == right->Data4[3] &&
        left->Data4[4] == right->Data4[4] &&
        left->Data4[5] == right->Data4[5] &&
        left->Data4[6] == right->Data4[6] &&
        left->Data4[7] == right->Data4[7];
}

static const WCHAR* LayerName(const GUID* key)
{
    if (SameGuid(key, &FWPM_LAYER_ALE_AUTH_RECV_ACCEPT_V4)) return L"ALE_AUTH_RECV_ACCEPT_V4";
    if (SameGuid(key, &FWPM_LAYER_ALE_AUTH_CONNECT_V4)) return L"ALE_AUTH_CONNECT_V4";
    if (SameGuid(key, &FWPM_LAYER_INBOUND_TRANSPORT_V4)) return L"INBOUND_TRANSPORT_V4";
    if (SameGuid(key, &FWPM_LAYER_OUTBOUND_TRANSPORT_V4)) return L"OUTBOUND_TRANSPORT_V4";
    if (SameGuid(key, &FWPM_LAYER_INBOUND_ICMP_ERROR_V4)) return L"INBOUND_ICMP_ERROR_V4";
    if (SameGuid(key, &FWPM_LAYER_OUTBOUND_ICMP_ERROR_V4)) return L"OUTBOUND_ICMP_ERROR_V4";
    return L"unknown-layer";
}

static const WCHAR* ConditionName(const GUID* key)
{
    if (SameGuid(key, &FWPM_CONDITION_INTERFACE_INDEX)) return L"INTERFACE_INDEX";
    if (SameGuid(key, &FWPM_CONDITION_IP_PROTOCOL)) return L"IP_PROTOCOL";
    if (SameGuid(key, &FWPM_CONDITION_IP_LOCAL_PORT)) return L"LOCAL_PORT";
    if (SameGuid(key, &FWPM_CONDITION_IP_REMOTE_PORT)) return L"REMOTE_PORT";
    if (SameGuid(key, &FWPM_CONDITION_IP_LOCAL_ADDRESS)) return L"LOCAL_ADDRESS";
    if (SameGuid(key, &FWPM_CONDITION_IP_REMOTE_ADDRESS)) return L"REMOTE_ADDRESS";
    return L"unknown-condition";
}

static const WCHAR* ActionName(UINT32 action)
{
    if (action == FWP_ACTION_PERMIT) return L"PERMIT";
    if (action == FWP_ACTION_BLOCK) return L"BLOCK";
    if (action == FWP_ACTION_CALLOUT_TERMINATING) return L"CALLOUT_TERMINATING";
    if (action == FWP_ACTION_CALLOUT_INSPECTION) return L"CALLOUT_INSPECTION";
    if (action == FWP_ACTION_CALLOUT_UNKNOWN) return L"CALLOUT_UNKNOWN";
    return L"unknown-action";
}

static void LogIpMask(const WCHAR* prefix, UINT32 index, const FWPM_FILTER_CONDITION0* condition)
{
    WCHAR buffer[256];
    UINT32 addr = condition->conditionValue.v4AddrMask->addr;
    UINT32 mask = condition->conditionValue.v4AddrMask->mask;

    wsprintfW(
        buffer,
        L"CeFirewallManager: %s cond %u %s match %u type V4_ADDR_MASK addr %u.%u.%u.%u mask %u.%u.%u.%u raw 0x%08X/0x%08X",
        prefix,
        index,
        ConditionName(&condition->fieldKey),
        condition->matchType,
        (addr >> 24) & 0xff,
        (addr >> 16) & 0xff,
        (addr >> 8) & 0xff,
        addr & 0xff,
        (mask >> 24) & 0xff,
        (mask >> 16) & 0xff,
        (mask >> 8) & 0xff,
        mask & 0xff,
        addr,
        mask);
    LogText(buffer);
}

static void LogCondition(const WCHAR* prefix, UINT32 index, const FWPM_FILTER_CONDITION0* condition)
{
    WCHAR buffer[256];
    const WCHAR* name = ConditionName(&condition->fieldKey);

    if (condition->conditionValue.type == FWP_UINT8) {
        wsprintfW(buffer, L"CeFirewallManager: %s cond %u %s match %u type UINT8 value %u", prefix, index, name, condition->matchType, condition->conditionValue.uint8);
    } else if (condition->conditionValue.type == FWP_UINT16) {
        wsprintfW(buffer, L"CeFirewallManager: %s cond %u %s match %u type UINT16 value %u", prefix, index, name, condition->matchType, condition->conditionValue.uint16);
    } else if (condition->conditionValue.type == FWP_UINT32) {
        wsprintfW(buffer, L"CeFirewallManager: %s cond %u %s match %u type UINT32 value %u", prefix, index, name, condition->matchType, condition->conditionValue.uint32);
    } else if (condition->conditionValue.type == FWP_V4_ADDR_MASK && condition->conditionValue.v4AddrMask != NULL) {
        LogIpMask(prefix, index, condition);
        return;
    } else {
        wsprintfW(buffer, L"CeFirewallManager: %s cond %u %s match %u type %u", prefix, index, name, condition->matchType, condition->conditionValue.type);
    }
    LogText(buffer);
}

static void LogFilter(const FWPM_FILTER0* filter)
{
    WCHAR buffer[256];
    DWORD idLow = (DWORD)(filter->filterId & 0xffffffff);
    DWORD idHigh = (DWORD)((filter->filterId >> 32) & 0xffffffff);
    const WCHAR* name = filter->displayData.name != NULL ? filter->displayData.name : L"(no name)";
    UINT32 i;

    wsprintfW(
        buffer,
        L"CeFirewallManager: filter id %08X%08X action %s(0x%08X) layer %s conds %u name %s",
        idHigh,
        idLow,
        ActionName(filter->action.type),
        filter->action.type,
        LayerName(&filter->layerKey),
        filter->numFilterConditions,
        name);
    LogText(buffer);

    for (i = 0; i < filter->numFilterConditions; ++i) {
        LogCondition(L"filter", i, &filter->filterCondition[i]);
    }
}

static DWORD OpenEngine(HANDLE* engine)
{
    return FwpmEngineOpen0(NULL, RPC_C_AUTHN_WINNT, NULL, NULL, engine);
}

static DWORD AddManagerSublayer(HANDLE engine)
{
    FWPM_SUBLAYER0 subLayer;
    DWORD status;

    ClearMemoryLocal(&subLayer, sizeof(subLayer));
    subLayer.subLayerKey = CE_FW_MANAGER_SUBLAYER;
    subLayer.displayData.name = L"CE Firewall Manager";
    subLayer.displayData.description = L"Runtime rules installed by CeFirewallManager";
    subLayer.weight = 0xffff;

    status = FwpmSubLayerAdd0(engine, &subLayer, NULL);
    if (status == FWP_E_ALREADY_EXISTS) return 0;
    return status;
}

static DWORD ListFilters(HANDLE engine)
{
    HANDLE enumHandle = NULL;
    DWORD status;
    UINT32 total = 0;
    WCHAR buffer[160];

    status = FwpmFilterCreateEnumHandle0(engine, NULL, &enumHandle);
    if (status != 0) {
        LogStatus(L"FwpmFilterCreateEnumHandle0", status);
        return status;
    }

    for (;;) {
        FWPM_FILTER0** entries = NULL;
        UINT32 returned = 0;
        UINT32 i;

        status = FwpmFilterEnum0(engine, enumHandle, 16, &entries, &returned);
        if (status != 0) {
            LogStatus(L"FwpmFilterEnum0", status);
            break;
        }

        if (returned == 0) {
            if (entries != NULL) FwpmFreeMemory0((void**)&entries);
            break;
        }

        for (i = 0; i < returned; ++i) {
            if (entries[i] != NULL) {
                LogFilter(entries[i]);
                ++total;
            }
        }

        FwpmFreeMemory0((void**)&entries);
    }

    FwpmFilterDestroyEnumHandle0(engine, enumHandle);
    wsprintfW(buffer, L"CeFirewallManager: list finished count %u status 0x%08X", total, status);
    LogText(buffer);
    return status;
}

static DWORD QueueAllFilterIds(HANDLE engine, UINT64* ids, UINT32 maxIds, UINT32* count)
{
    HANDLE enumHandle = NULL;
    DWORD status;

    *count = 0;
    status = FwpmFilterCreateEnumHandle0(engine, NULL, &enumHandle);
    if (status != 0) return status;

    for (;;) {
        FWPM_FILTER0** entries = NULL;
        UINT32 returned = 0;
        UINT32 i;

        status = FwpmFilterEnum0(engine, enumHandle, 16, &entries, &returned);
        if (status != 0) break;

        if (returned == 0) {
            if (entries != NULL) FwpmFreeMemory0((void**)&entries);
            break;
        }

        for (i = 0; i < returned && *count < maxIds; ++i) {
            if (entries[i] != NULL) ids[(*count)++] = entries[i]->filterId;
        }

        FwpmFreeMemory0((void**)&entries);
        if (*count == maxIds) {
            LogText(L"CeFirewallManager: clear all reached filter id queue limit");
            break;
        }
    }

    FwpmFilterDestroyEnumHandle0(engine, enumHandle);
    return status;
}

static DWORD DeleteFilterByIdLogged(HANDLE engine, UINT64 id)
{
    DWORD status;
    WCHAR buffer[160];
    DWORD idLow = (DWORD)(id & 0xffffffff);
    DWORD idHigh = (DWORD)((id >> 32) & 0xffffffff);

    status = FwpmFilterDeleteById0(engine, id);
    wsprintfW(buffer, L"CeFirewallManager: delete id %08X%08X returned 0x%08X", idHigh, idLow, status);
    LogText(buffer);
    if (status == FWP_E_FILTER_NOT_FOUND) return 0;
    return status;
}

static DWORD ClearAllFilters(HANDLE engine)
{
    UINT64 ids[MAX_FILTER_IDS];
    UINT32 count = 0;
    UINT32 i;
    DWORD status;
    WCHAR buffer[160];

    ClearMemoryLocal(ids, sizeof(ids));
    status = QueueAllFilterIds(engine, ids, MAX_FILTER_IDS, &count);
    if (status != 0) {
        LogStatus(L"queue all filter ids", status);
        return status;
    }

    wsprintfW(buffer, L"CeFirewallManager: clear all queued %u filters", count);
    LogText(buffer);

    for (i = 0; i < count; ++i) {
        status = DeleteFilterByIdLogged(engine, ids[i]);
        if (status != 0) return status;
    }

    return 0;
}

static BOOL ParseUInt64(const WCHAR* text, UINT64* value)
{
    UINT64 result = 0;
    UINT32 i = 0;
    BOOL hex = FALSE;

    if (text == NULL || text[0] == 0) return FALSE;
    if (text[0] == L'0' && (text[1] == L'x' || text[1] == L'X')) {
        hex = TRUE;
        i = 2;
    }

    for (; text[i] != 0; ++i) {
        WCHAR ch = text[i];
        UINT32 digit;
        if (ch >= L'0' && ch <= L'9') digit = ch - L'0';
        else if (hex && ch >= L'a' && ch <= L'f') digit = 10 + ch - L'a';
        else if (hex && ch >= L'A' && ch <= L'F') digit = 10 + ch - L'A';
        else return FALSE;

        if (!hex && digit > 9) return FALSE;
        result = hex ? ((result << 4) + digit) : ((result * 10) + digit);
    }

    *value = result;
    return TRUE;
}

static BOOL ParseUInt32(const WCHAR* text, UINT32* value)
{
    UINT64 wide;
    if (!ParseUInt64(text, &wide) || wide > 0xffffffffui64) return FALSE;
    *value = (UINT32)wide;
    return TRUE;
}

static BOOL ParsePort(const WCHAR* text, UINT16* port)
{
    UINT32 value;
    if (!ParseUInt32(text, &value) || value > 65535) return FALSE;
    *port = (UINT16)value;
    return TRUE;
}

static BOOL ParseIpv4Token(const WCHAR* text, UINT32* address, UINT32* mask)
{
    UINT32 octets[4];
    UINT32 octetIndex = 0;
    UINT32 value = 0;
    UINT32 prefix = 32;
    UINT32 i = 0;
    BOOL sawDigit = FALSE;

    ClearMemoryLocal(octets, sizeof(octets));
    while (text[i] != 0 && text[i] != L'/') {
        WCHAR ch = text[i];
        if (ch >= L'0' && ch <= L'9') {
            value = (value * 10) + (ch - L'0');
            sawDigit = TRUE;
            if (value > 255) return FALSE;
        } else if (ch == L'.') {
            if (!sawDigit || octetIndex >= 3) return FALSE;
            octets[octetIndex++] = value;
            value = 0;
            sawDigit = FALSE;
        } else {
            return FALSE;
        }
        ++i;
    }

    if (!sawDigit || octetIndex != 3) return FALSE;
    octets[3] = value;

    if (text[i] == L'/') {
        UINT64 parsedPrefix;
        if (!ParseUInt64(&text[i + 1], &parsedPrefix) || parsedPrefix > 32) return FALSE;
        prefix = (UINT32)parsedPrefix;
    }

    *address = (octets[0] << 24) | (octets[1] << 16) | (octets[2] << 8) | octets[3];
    *mask = prefix == 0 ? 0 : (0xffffffffu << (32 - prefix));
    return TRUE;
}

static void Tokenize(WCHAR* line, CommandArgs* args)
{
    WCHAR* p = line;
    args->count = 0;

    while (*p != 0 && args->count < MAX_ARGS) {
        while (*p == L' ' || *p == L'\t' || *p == L'\r' || *p == L'\n') ++p;
        if (*p == 0 || *p == L'#') break;

        if (*p == L'"') {
            ++p;
            args->value[args->count++] = p;
            while (*p != 0 && *p != L'"') ++p;
            if (*p == L'"') *p++ = 0;
        } else {
            args->value[args->count++] = p;
            while (*p != 0 && *p != L' ' && *p != L'\t' && *p != L'\r' && *p != L'\n') ++p;
            if (*p != 0) *p++ = 0;
        }
    }
}

static BOOL ParseAddRule(const CommandArgs* args, UINT32 start, AddRule* rule)
{
    UINT32 i;

    ClearMemoryLocal(rule, sizeof(*rule));
    rule->inbound = TRUE;
    rule->protocol = PROTO_TCP;
    CopyText(rule->name, 96, L"CeFirewallManager rule");

    if (start + 2 > args->count) return FALSE;

    if (TextEqualsI(args->value[start], L"in")) rule->inbound = TRUE;
    else if (TextEqualsI(args->value[start], L"out")) rule->inbound = FALSE;
    else return FALSE;

    if (TextEqualsI(args->value[start + 1], L"tcp")) rule->protocol = PROTO_TCP;
    else if (TextEqualsI(args->value[start + 1], L"udp")) rule->protocol = PROTO_UDP;
    else if (TextEqualsI(args->value[start + 1], L"icmp")) rule->protocol = PROTO_ICMP;
    else return FALSE;

    i = start + 2;
    while (i < args->count) {
        if (TextEqualsI(args->value[i], L"port") && i + 1 < args->count) {
            if (!ParsePort(args->value[i + 1], &rule->port)) return FALSE;
            rule->hasPort = TRUE;
            i += 2;
        } else if (TextEqualsI(args->value[i], L"remote") && i + 1 < args->count) {
            if (!ParseIpv4Token(args->value[i + 1], &rule->remoteAddress, &rule->remoteMask)) return FALSE;
            rule->hasRemote = TRUE;
            i += 2;
        } else if (TextEqualsI(args->value[i], L"if") && i + 1 < args->count) {
            if (!ParseUInt32(args->value[i + 1], &rule->interfaceIndex)) return FALSE;
            rule->hasInterface = TRUE;
            i += 2;
        } else if (TextEqualsI(args->value[i], L"name") && i + 1 < args->count) {
            CopyText(rule->name, 96, args->value[i + 1]);
            i += 2;
        } else {
            return FALSE;
        }
    }

    if (rule->protocol != PROTO_ICMP && !rule->hasPort) return FALSE;
    return TRUE;
}

static DWORD AddRuleToEngine(HANDLE engine, const AddRule* rule)
{
    FWPM_FILTER0 filter;
    FWPM_FILTER_CONDITION0 conditions[5];
    FWP_V4_ADDR_AND_MASK remote;
    UINT32 conditionCount = 0;
    UINT64 filterId = 0;
    DWORD status;
    WCHAR buffer[192];

    ClearMemoryLocal(&filter, sizeof(filter));
    ClearMemoryLocal(conditions, sizeof(conditions));
    ClearMemoryLocal(&remote, sizeof(remote));

    status = AddManagerSublayer(engine);
    if (status != 0) return status;

    if (rule->hasInterface) {
        conditions[conditionCount].fieldKey = FWPM_CONDITION_INTERFACE_INDEX;
        conditions[conditionCount].matchType = FWP_MATCH_EQUAL;
        conditions[conditionCount].conditionValue.type = FWP_UINT32;
        conditions[conditionCount].conditionValue.uint32 = rule->interfaceIndex;
        ++conditionCount;
    }

    if (rule->hasRemote) {
        remote.addr = rule->remoteAddress;
        remote.mask = rule->remoteMask;
        conditions[conditionCount].fieldKey = FWPM_CONDITION_IP_REMOTE_ADDRESS;
        conditions[conditionCount].matchType = FWP_MATCH_EQUAL;
        conditions[conditionCount].conditionValue.type = FWP_V4_ADDR_MASK;
        conditions[conditionCount].conditionValue.v4AddrMask = &remote;
        ++conditionCount;
    }

    conditions[conditionCount].fieldKey = FWPM_CONDITION_IP_PROTOCOL;
    conditions[conditionCount].matchType = FWP_MATCH_EQUAL;
    conditions[conditionCount].conditionValue.type = FWP_UINT8;
    conditions[conditionCount].conditionValue.uint8 = rule->protocol;
    ++conditionCount;

    if (rule->hasPort) {
        conditions[conditionCount].fieldKey = rule->inbound ? FWPM_CONDITION_IP_LOCAL_PORT : FWPM_CONDITION_IP_REMOTE_PORT;
        conditions[conditionCount].matchType = FWP_MATCH_EQUAL;
        conditions[conditionCount].conditionValue.type = FWP_UINT16;
        conditions[conditionCount].conditionValue.uint16 = rule->port;
        ++conditionCount;
    }

    filter.displayData.name = (WCHAR*)rule->name;
    filter.displayData.description = L"Added by CeFirewallManager";
    filter.layerKey = rule->inbound ? FWPM_LAYER_ALE_AUTH_RECV_ACCEPT_V4 : FWPM_LAYER_ALE_AUTH_CONNECT_V4;
    filter.subLayerKey = CE_FW_MANAGER_SUBLAYER;
    filter.weight.type = FWP_UINT64;
    filter.weight.uint64 = (UINT64*)&FILTER_WEIGHT_HIGH;
    filter.numFilterConditions = conditionCount;
    filter.filterCondition = conditions;
    filter.action.type = FWP_ACTION_PERMIT;

    status = FwpmFilterAdd0(engine, &filter, NULL, &filterId);
    wsprintfW(
        buffer,
        L"CeFirewallManager: add %s %s port %u name %s returned 0x%08X id %08X%08X",
        rule->inbound ? L"in" : L"out",
        rule->protocol == PROTO_TCP ? L"tcp" : (rule->protocol == PROTO_UDP ? L"udp" : L"icmp"),
        rule->port,
        rule->name,
        status,
        (DWORD)((filterId >> 32) & 0xffffffff),
        (DWORD)(filterId & 0xffffffff));
    LogText(buffer);
    return status;
}

static DWORD RunTransaction(HANDLE engine, DWORD (*fn)(HANDLE, void*), void* ctx)
{
    DWORD status = FwpmTransactionBegin0(engine, 0);
    if (status != 0) {
        LogStatus(L"FwpmTransactionBegin0", status);
        return status;
    }

    status = fn(engine, ctx);
    if (status == 0) {
        status = FwpmTransactionCommit0(engine);
        LogStatus(L"transaction commit", status);
    } else {
        FwpmTransactionAbort0(engine);
        LogStatus(L"transaction abort after command failure", status);
    }
    return status;
}

static DWORD TxClearAll(HANDLE engine, void* ctx)
{
    (void)ctx;
    return ClearAllFilters(engine);
}

static DWORD TxDeleteId(HANDLE engine, void* ctx)
{
    return DeleteFilterByIdLogged(engine, *(UINT64*)ctx);
}

static DWORD TxAddRule(HANDLE engine, void* ctx)
{
    return AddRuleToEngine(engine, (const AddRule*)ctx);
}

static DWORD ExecuteArgs(HANDLE engine, const CommandArgs* args);

static DWORD ExecuteLine(HANDLE engine, WCHAR* line)
{
    CommandArgs args;
    Tokenize(line, &args);
    if (args.count == 0) return 0;
    return ExecuteArgs(engine, &args);
}

static DWORD ApplyFile(HANDLE engine, const WCHAR* path)
{
    HANDLE file;
    BYTE bytes[8192];
    DWORD read = 0;
    DWORD i;
    WCHAR line[MAX_LINE];
    UINT32 lineLen = 0;
    DWORD status = 0;

    file = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (file == INVALID_HANDLE_VALUE) {
        status = GetLastError();
        LogStatus(L"open config file", status);
        return status;
    }

    if (!ReadFile(file, bytes, sizeof(bytes), &read, NULL)) {
        status = GetLastError();
        CloseHandle(file);
        LogStatus(L"read config file", status);
        return status;
    }
    CloseHandle(file);

    for (i = 0; i < read; ++i) {
        CHAR ch = (CHAR)bytes[i];
        if (ch == '\n' || ch == '\r') {
            if (lineLen != 0) {
                line[lineLen] = 0;
                status = ExecuteLine(engine, line);
                if (status != 0) return status;
                lineLen = 0;
            }
        } else if (lineLen + 1 < MAX_LINE) {
            line[lineLen++] = (WCHAR)(BYTE)ch;
        }
    }

    if (lineLen != 0) {
        line[lineLen] = 0;
        status = ExecuteLine(engine, line);
    }

    return status;
}

static DWORD ExecuteArgs(HANDLE engine, const CommandArgs* args)
{
    UINT64 id;
    AddRule rule;

    if (TextEqualsI(args->value[0], L"list")) {
        return ListFilters(engine);
    }

    if (TextEqualsI(args->value[0], L"clear")) {
        if (args->count >= 2 && TextEqualsI(args->value[1], L"all")) {
            return RunTransaction(engine, TxClearAll, NULL);
        }
        if (args->count >= 3 && TextEqualsI(args->value[1], L"id") && ParseUInt64(args->value[2], &id)) {
            return RunTransaction(engine, TxDeleteId, &id);
        }
    }

    if (TextEqualsI(args->value[0], L"add")) {
        if (!ParseAddRule(args, 1, &rule)) {
            LogText(L"CeFirewallManager: invalid add command");
            return ERROR_INVALID_PARAMETER;
        }
        return RunTransaction(engine, TxAddRule, &rule);
    }

    if (TextEqualsI(args->value[0], L"apply") && args->count >= 2) {
        return ApplyFile(engine, args->value[1]);
    }

    LogText(L"CeFirewallManager: unknown command");
    return ERROR_INVALID_PARAMETER;
}

static BOOL LooksLikeExeName(const WCHAR* token)
{
    UINT32 len = TextLen(token);
    if (len < 4) return FALSE;
    return ToLowerAscii(token[len - 4]) == L'.' &&
        ToLowerAscii(token[len - 3]) == L'e' &&
        ToLowerAscii(token[len - 2]) == L'x' &&
        ToLowerAscii(token[len - 1]) == L'e';
}

static DWORD RunCommandLine(LPWSTR commandLine)
{
    WCHAR buffer[1024];
    CommandArgs allArgs;
    CommandArgs args;
    HANDLE engine = NULL;
    DWORD status;
    UINT32 start = 0;
    UINT32 i;

    CopyText(buffer, 1024, commandLine);
    Tokenize(buffer, &allArgs);
    if (allArgs.count == 0) {
        LogText(L"CeFirewallManager: no command");
        return ERROR_INVALID_PARAMETER;
    }

    if (LooksLikeExeName(allArgs.value[0])) start = 1;
    if (start >= allArgs.count) {
        LogText(L"CeFirewallManager: no command");
        return ERROR_INVALID_PARAMETER;
    }

    args.count = allArgs.count - start;
    for (i = 0; i < args.count; ++i) args.value[i] = allArgs.value[start + i];

    status = OpenEngine(&engine);
    if (status != 0) {
        LogStatus(L"FwpmEngineOpen0", status);
        return status;
    }

    status = ExecuteArgs(engine, &args);
    FwpmEngineClose0(engine);
    return status;
}

int WINAPI WinMain(HINSTANCE instance, HINSTANCE previous, LPWSTR commandLine, int showCommand)
{
    DWORD status;
    (void)instance;
    (void)previous;
    (void)showCommand;

    LogText(L"CeFirewallManager: start");
    status = RunCommandLine(commandLine);
    LogStatus(L"finished", status);
    return (int)status;
}

int WINAPI WinMainCRTStartup(void)
{
    return WinMain(GetModuleHandleW(NULL), NULL, GetCommandLineW(), SW_SHOW);
}
