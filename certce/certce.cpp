// certce.cpp : Certificate Management Tool for Windows CE 7
//

#include "stdafx.h"

// Command types
typedef enum {
    CMD_NONE,
    CMD_HELP,
    CMD_STORES,
    CMD_LIST,
    CMD_SHOW,
    CMD_IMPORT,
    CMD_EXPORT,
    CMD_DELETE
} CommandType;

// Command options structure
typedef struct {
    CommandType command;
    WCHAR storeName[64];
    DWORD storeLocation;
    WCHAR pfxFile[MAX_PATH];
    WCHAR password[256];
    WCHAR thumbprint[128];
    WCHAR outputFile[MAX_PATH];
    WCHAR subjectFilter[256];
    WCHAR issuerFilter[256];
    BOOL validOnly;
    BOOL exportable;
    BOOL includeChain;
} CommandOptions;

// Function declarations
void PrintHelp();
void PrintError(const WCHAR* message);
BOOL ParseArguments(int argc, WCHAR* argv[], CommandOptions* options);
void BytesToHex(BYTE* data, DWORD dataLen, WCHAR* hexString, DWORD hexSize);
BOOL HexToBytes(const WCHAR* hexString, BYTE* data, DWORD* dataLen);
void GetCertThumbprint(PCCERT_CONTEXT certContext, WCHAR* thumbprint, DWORD thumbprintSize);
void GetCertProperty(PCCERT_CONTEXT certContext, DWORD propId, WCHAR* buffer, DWORD bufferSize);
BOOL IsValidCert(PCCERT_CONTEXT certContext);
BOOL MatchesFilter(const WCHAR* text, const WCHAR* filter);
int CmdStores(CommandOptions* options);
int CmdList(CommandOptions* options);
int CmdShow(CommandOptions* options);
int CmdImport(CommandOptions* options);
int CmdExport(CommandOptions* options);
int CmdDelete(CommandOptions* options);

// Main entry point
int _tmain(int argc, _TCHAR* argv[])
{
    CommandOptions options;
    ZeroMemory(&options, sizeof(CommandOptions));
    
    // Set defaults
    wcscpy(options.storeName, L"MY");
    options.storeLocation = CERT_SYSTEM_STORE_CURRENT_USER;
    options.includeChain = TRUE;
    options.exportable = FALSE;
    options.validOnly = FALSE;
    
    if (argc < 2) {
        PrintHelp();
        return 0;
    }
    
    if (!ParseArguments(argc, argv, &options)) {
        PrintError(L"Invalid arguments. Use 'certce help' for usage information.");
        return 1;
    }
    
    int result = 0;
    switch (options.command) {
        case CMD_HELP:
            PrintHelp();
            break;
        case CMD_STORES:
            result = CmdStores(&options);
            break;
        case CMD_LIST:
            result = CmdList(&options);
            break;
        case CMD_SHOW:
            result = CmdShow(&options);
            break;
        case CMD_IMPORT:
            result = CmdImport(&options);
            break;
        case CMD_EXPORT:
            result = CmdExport(&options);
            break;
        case CMD_DELETE:
            result = CmdDelete(&options);
            break;
        default:
            PrintError(L"Unknown command.");
            result = 1;
            break;
    }
    
    return result;
}

// Print help message
void PrintHelp()
{
    wprintf(L"\n");
    wprintf(L"Certificate Management Tool for Windows CE 7\n");
    wprintf(L"==============================================\n\n");
    wprintf(L"Usage: certce.exe [command] [options]\n\n");
    wprintf(L"Commands:\n");
    wprintf(L"  help                          - Display this help message\n");
    wprintf(L"  stores                        - List available certificate stores\n");
    wprintf(L"  list [options]                - List certificates\n");
    wprintf(L"  show <thumbprint>             - Display certificate details\n");
    wprintf(L"  import <file> [options]       - Import PFX/CRT/CER certificate\n");
    wprintf(L"  export <thumbprint> [options] - Export certificate to PFX\n");
    wprintf(L"  delete <thumbprint> [options] - Delete certificate from store\n\n");
    wprintf(L"Options for 'list':\n");
    wprintf(L"  -store <name>                 - Certificate store (MY, ROOT, CA, etc.)\n");
    wprintf(L"  -location <loc>               - CURRENT_USER or LOCAL_MACHINE\n");
    wprintf(L"  -subject <text>               - Filter by subject (partial match)\n");
    wprintf(L"  -issuer <text>                - Filter by issuer (partial match)\n");
    wprintf(L"  -valid                        - Show only valid certificates\n\n");
    wprintf(L"Options for 'import':\n");
    wprintf(L"  -store <name>                 - Target store (default: MY)\n");
    wprintf(L"  -location <loc>               - CURRENT_USER or LOCAL_MACHINE\n");
    wprintf(L"  -password <pwd>               - PFX password (PFX files only)\n");
    wprintf(L"  -exportable                   - Mark private key as exportable (PFX only)\n\n");
    wprintf(L"Options for 'export':\n");
    wprintf(L"  -output <file>                - Output file path\n");
    wprintf(L"  -password <pwd>               - Password for exported PFX\n");
    wprintf(L"  -chain                        - Include certificate chain (default: yes)\n\n");
    wprintf(L"Options for 'delete':\n");
    wprintf(L"  -store <name>                 - Certificate store (default: MY)\n");
    wprintf(L"  -location <loc>               - CURRENT_USER or LOCAL_MACHINE\n\n");
    wprintf(L"Examples:\n");
    wprintf(L"  certce.exe stores\n");
    wprintf(L"  certce.exe list\n");
    wprintf(L"  certce.exe list -store ROOT -location LOCAL_MACHINE\n");
    wprintf(L"  certce.exe list -subject Contoso -valid\n");
    wprintf(L"  certce.exe show 1A2B3C4D5E6F...\n");
    wprintf(L"  certce.exe import mycert.pfx -password secret123 -exportable\n");
    wprintf(L"  certce.exe import server.crt -store ROOT -location LOCAL_MACHINE\n");
    wprintf(L"  certce.exe import mycert.cer -store CA\n");
    wprintf(L"  certce.exe export 1A2B3C4D... -output backup.pfx -password newpass\n");
    wprintf(L"  certce.exe delete 1A2B3C4D... -store MY\n\n");
}

// Print error message
void PrintError(const WCHAR* message)
{
    wprintf(L"ERROR: %s\n", message);
    DWORD error = GetLastError();
    if (error != 0) {
        wprintf(L"System error code: 0x%08X\n", error);
    }
}

// Parse command-line arguments
BOOL ParseArguments(int argc, WCHAR* argv[], CommandOptions* options)
{
    if (argc < 2) {
        return FALSE;
    }
    
    // Parse command
    if (_wcsicmp(argv[1], L"help") == 0) {
        options->command = CMD_HELP;
        return TRUE;
    } else if (_wcsicmp(argv[1], L"stores") == 0) {
        options->command = CMD_STORES;
        return TRUE;
    } else if (_wcsicmp(argv[1], L"list") == 0) {
        options->command = CMD_LIST;
    } else if (_wcsicmp(argv[1], L"show") == 0) {
        options->command = CMD_SHOW;
        if (argc < 3) return FALSE;
        wcsncpy(options->thumbprint, argv[2], 127);
    } else if (_wcsicmp(argv[1], L"import") == 0) {
        options->command = CMD_IMPORT;
        if (argc < 3) return FALSE;
        wcsncpy(options->pfxFile, argv[2], MAX_PATH - 1);
    } else if (_wcsicmp(argv[1], L"export") == 0) {
        options->command = CMD_EXPORT;
        if (argc < 3) return FALSE;
        wcsncpy(options->thumbprint, argv[2], 127);
    } else if (_wcsicmp(argv[1], L"delete") == 0) {
        options->command = CMD_DELETE;
        if (argc < 3) return FALSE;
        wcsncpy(options->thumbprint, argv[2], 127);
    } else {
        return FALSE;
    }
    
    // Parse options
    for (int i = 2; i < argc; i++) {
        if (_wcsicmp(argv[i], L"-store") == 0 && i + 1 < argc) {
            wcsncpy(options->storeName, argv[++i], 63);
        } else if (_wcsicmp(argv[i], L"-location") == 0 && i + 1 < argc) {
            i++;
            if (_wcsicmp(argv[i], L"LOCAL_MACHINE") == 0) {
                options->storeLocation = CERT_SYSTEM_STORE_LOCAL_MACHINE;
            } else {
                options->storeLocation = CERT_SYSTEM_STORE_CURRENT_USER;
            }
        } else if (_wcsicmp(argv[i], L"-password") == 0 && i + 1 < argc) {
            wcsncpy(options->password, argv[++i], 255);
        } else if (_wcsicmp(argv[i], L"-output") == 0 && i + 1 < argc) {
            wcsncpy(options->outputFile, argv[++i], MAX_PATH - 1);
        } else if (_wcsicmp(argv[i], L"-subject") == 0 && i + 1 < argc) {
            wcsncpy(options->subjectFilter, argv[++i], 255);
        } else if (_wcsicmp(argv[i], L"-issuer") == 0 && i + 1 < argc) {
            wcsncpy(options->issuerFilter, argv[++i], 255);
        } else if (_wcsicmp(argv[i], L"-valid") == 0) {
            options->validOnly = TRUE;
        } else if (_wcsicmp(argv[i], L"-exportable") == 0) {
            options->exportable = TRUE;
        } else if (_wcsicmp(argv[i], L"-chain") == 0) {
            options->includeChain = TRUE;
        }
    }
    
    return TRUE;
}

// Convert bytes to hex string
void BytesToHex(BYTE* data, DWORD dataLen, WCHAR* hexString, DWORD hexSize)
{
    DWORD i;
    for (i = 0; i < dataLen && (i * 2 + 2) < hexSize; i++) {
        swprintf(hexString + (i * 2), L"%02X", data[i]);
    }
    hexString[i * 2] = L'\0';
}

// Convert hex string to bytes
BOOL HexToBytes(const WCHAR* hexString, BYTE* data, DWORD* dataLen)
{
    DWORD len = wcslen(hexString);
    if (len % 2 != 0) return FALSE;
    
    *dataLen = len / 2;
    for (DWORD i = 0; i < *dataLen; i++) {
        WCHAR byteStr[3];
        byteStr[0] = hexString[i * 2];
        byteStr[1] = hexString[i * 2 + 1];
        byteStr[2] = L'\0';
        data[i] = (BYTE)wcstol(byteStr, NULL, 16);
    }
    
    return TRUE;
}

// Get certificate thumbprint (SHA1 hash)
void GetCertThumbprint(PCCERT_CONTEXT certContext, WCHAR* thumbprint, DWORD thumbprintSize)
{
    if (!certContext || !thumbprint || thumbprintSize == 0) {
        if (thumbprint && thumbprintSize > 0) {
            thumbprint[0] = L'\0';
        }
        return;
    }
    
    BYTE hash[20];
    DWORD hashLen = 20;
    
    if (CertGetCertificateContextProperty(certContext, CERT_HASH_PROP_ID, hash, &hashLen)) {
        BytesToHex(hash, hashLen, thumbprint, thumbprintSize);
    } else {
        wcsncpy(thumbprint, L"UNKNOWN", thumbprintSize - 1);
        thumbprint[thumbprintSize - 1] = L'\0';
    }
}

// Get certificate name property
void GetCertProperty(PCCERT_CONTEXT certContext, DWORD propId, WCHAR* buffer, DWORD bufferSize)
{
    if (!certContext || !buffer || bufferSize == 0) {
        if (buffer && bufferSize > 0) {
            buffer[0] = L'\0';
        }
        return;
    }
    
    DWORD nameLen = CertGetNameStringW(certContext, CERT_NAME_SIMPLE_DISPLAY_TYPE, 
                                        propId, NULL, NULL, 0);
    if (nameLen > 0 && nameLen <= bufferSize) {
        CertGetNameStringW(certContext, CERT_NAME_SIMPLE_DISPLAY_TYPE, 
                          propId, NULL, buffer, nameLen);
    } else {
        wcsncpy(buffer, L"N/A", bufferSize - 1);
        buffer[bufferSize - 1] = L'\0';
    }
}

// Check if certificate is currently valid
BOOL IsValidCert(PCCERT_CONTEXT certContext)
{
    if (!certContext || !certContext->pCertInfo) {
        return FALSE;
    }
    
    FILETIME ft;
    GetSystemTimeAsFileTime(&ft);
    
    LONG result1 = CompareFileTime(&ft, &certContext->pCertInfo->NotBefore);
    LONG result2 = CompareFileTime(&ft, &certContext->pCertInfo->NotAfter);
    
    return (result1 >= 0 && result2 <= 0);
}

// Check if text matches filter (case-insensitive substring)
BOOL MatchesFilter(const WCHAR* text, const WCHAR* filter)
{
    if (filter[0] == L'\0') return TRUE;
    
    WCHAR textLower[512], filterLower[256];
    wcsncpy(textLower, text, 511);
    textLower[511] = L'\0';
    wcsncpy(filterLower, filter, 255);
    filterLower[255] = L'\0';
    
    _wcslwr(textLower);
    _wcslwr(filterLower);
    
    return wcsstr(textLower, filterLower) != NULL;
}

// List available certificate stores command
int CmdStores(CommandOptions* options)
{
    const WCHAR* storeNames[] = { 
        L"MY", L"ROOT", L"CA", L"TRUST", L"DISALLOWED", 
        L"TRUSTEDPEOPLE", L"ADDRESSBOOK", L"AUTHROOT", 
        L"TRUSTEDPUBLISHER", L"SMARTCARDROOT"
    };
    const WCHAR* storeDescriptions[] = {
        L"Personal certificates",
        L"Trusted Root Certification Authorities",
        L"Intermediate Certification Authorities",
        L"Trust list",
        L"Disallowed certificates",
        L"Trusted People",
        L"Other People (Address Book)",
        L"Third-Party Root Certification Authorities",
        L"Trusted Publishers",
        L"Smart Card Trusted Roots"
    };
    const int storeCount = 10;
    DWORD locations[] = { CERT_SYSTEM_STORE_CURRENT_USER, CERT_SYSTEM_STORE_LOCAL_MACHINE };
    const WCHAR* locationNames[] = { L"CURRENT_USER", L"LOCAL_MACHINE" };
    
    wprintf(L"\nAvailable Certificate Stores:\n");
    wprintf(L"==============================\n\n");
    
    for (int loc = 0; loc < 2; loc++) {
        wprintf(L"Location: %s\n", locationNames[loc]);
        wprintf(L"--------------------\n");
        
        for (int i = 0; i < storeCount; i++) {
            HCERTSTORE hStore = CertOpenStore(
                CERT_STORE_PROV_SYSTEM,
                0,
                NULL,
                locations[loc] | CERT_STORE_READONLY_FLAG | CERT_STORE_OPEN_EXISTING_FLAG,
                storeNames[i]
            );
            
            if (hStore) {
                // Count certificates
                int certCount = 0;
                PCCERT_CONTEXT certContext = NULL;
                while ((certContext = CertEnumCertificatesInStore(hStore, certContext)) != NULL) {
                    certCount++;
                }
                
                wprintf(L"  %-20s - %s (%d certificates)\n", 
                        storeNames[i], storeDescriptions[i], certCount);
                CertCloseStore(hStore, 0);
            }
        }
        
        wprintf(L"\n");
    }
    
    return 0;
}

// List certificates command
int CmdList(CommandOptions* options)
{
    HCERTSTORE hStore = CertOpenStore(
        CERT_STORE_PROV_SYSTEM,
        0,
        NULL,
        options->storeLocation | CERT_STORE_READONLY_FLAG,
        options->storeName
    );
    
    if (!hStore) {
        PrintError(L"Failed to open certificate store.");
        return 1;
    }
    
    wprintf(L"\nCertificates in store '%s' (Location: %s):\n", 
            options->storeName,
            options->storeLocation == CERT_SYSTEM_STORE_LOCAL_MACHINE ? L"LOCAL_MACHINE" : L"CURRENT_USER");
    wprintf(L"=============================================================================\n\n");
    
    PCCERT_CONTEXT certContext = NULL;
    int index = 0;
    int displayedCount = 0;
    
    while ((certContext = CertEnumCertificatesInStore(hStore, certContext)) != NULL) {
        index++;
        
        // Verify certificate context and info
        if (!certContext->pCertInfo) {
            continue;
        }
        
        // Get certificate properties
        WCHAR subject[256], issuer[256], thumbprint[64];
        subject[0] = L'\0';
        issuer[0] = L'\0';
        thumbprint[0] = L'\0';
        
        GetCertProperty(certContext, 0, subject, 256);
        GetCertProperty(certContext, CERT_NAME_ISSUER_FLAG, issuer, 256);
        GetCertThumbprint(certContext, thumbprint, 64);
        
        // Apply filters
        if (options->validOnly && !IsValidCert(certContext)) continue;
        if (!MatchesFilter(subject, options->subjectFilter)) continue;
        if (!MatchesFilter(issuer, options->issuerFilter)) continue;
        
        displayedCount++;
        
        // Format dates
        SYSTEMTIME stNotBefore, stNotAfter;
        ZeroMemory(&stNotBefore, sizeof(SYSTEMTIME));
        ZeroMemory(&stNotAfter, sizeof(SYSTEMTIME));
        FileTimeToSystemTime(&certContext->pCertInfo->NotBefore, &stNotBefore);
        FileTimeToSystemTime(&certContext->pCertInfo->NotAfter, &stNotAfter);
        
        // Check for private key - skip for ROOT store to avoid crashes
        BOOL hasPrivateKey = FALSE;
        if (_wcsicmp(options->storeName, L"ROOT") != 0 && 
            _wcsicmp(options->storeName, L"CA") != 0) {
            DWORD keySpec = 0;
            HCRYPTPROV_OR_NCRYPT_KEY_HANDLE hKey = 0;
            BOOL mustFree = FALSE;
            hasPrivateKey = CryptAcquireCertificatePrivateKey(
                certContext, 
                CRYPT_ACQUIRE_CACHE_FLAG | CRYPT_ACQUIRE_COMPARE_KEY_FLAG | CRYPT_ACQUIRE_SILENT_FLAG,
                NULL, &hKey, &keySpec, &mustFree);
            if (hasPrivateKey && mustFree && hKey) {
                CryptReleaseContext(hKey, 0);
            }
        }
        
        wprintf(L"[%d] Subject: %s\n", index, subject);
        wprintf(L"    Issuer: %s\n", issuer);
        wprintf(L"    Thumbprint: %s\n", thumbprint);
        wprintf(L"    Valid From: %04d-%02d-%02d %02d:%02d:%02d\n",
                stNotBefore.wYear, stNotBefore.wMonth, stNotBefore.wDay,
                stNotBefore.wHour, stNotBefore.wMinute, stNotBefore.wSecond);
        wprintf(L"    Valid To: %04d-%02d-%02d %02d:%02d:%02d\n",
                stNotAfter.wYear, stNotAfter.wMonth, stNotAfter.wDay,
                stNotAfter.wHour, stNotAfter.wMinute, stNotAfter.wSecond);
        wprintf(L"    Status: %s\n", IsValidCert(certContext) ? L"Valid" : L"Expired/Not Yet Valid");
        wprintf(L"    Private Key: %s\n", hasPrivateKey ? L"Yes" : L"No");
        wprintf(L"\n");
    }
    
    wprintf(L"Total certificates: %d (displayed: %d)\n\n", index, displayedCount);
    
    CertCloseStore(hStore, 0);
    return 0;
}

// Show certificate details command
int CmdShow(CommandOptions* options)
{
    // Try to find certificate in common stores
    const WCHAR* storeNames[] = { L"MY", L"ROOT", L"CA", L"TRUST", L"DISALLOWED" };
    DWORD locations[] = { CERT_SYSTEM_STORE_CURRENT_USER, CERT_SYSTEM_STORE_LOCAL_MACHINE };
    
    PCCERT_CONTEXT certContext = NULL;
    HCERTSTORE hStore = NULL;
    const WCHAR* foundStoreName = NULL;
    
    BYTE thumbprintBytes[20];
    DWORD thumbprintLen = 0;
    
    if (!HexToBytes(options->thumbprint, thumbprintBytes, &thumbprintLen) || thumbprintLen != 20) {
        PrintError(L"Invalid thumbprint format. Expected 40 hex characters.");
        return 1;
    }
    
    CRYPT_HASH_BLOB hashBlob;
    hashBlob.cbData = thumbprintLen;
    hashBlob.pbData = thumbprintBytes;
    
    // Search for certificate
    for (int loc = 0; loc < 2 && !certContext; loc++) {
        for (int st = 0; st < 5 && !certContext; st++) {
            hStore = CertOpenStore(CERT_STORE_PROV_SYSTEM, 0, NULL,
                                   locations[loc] | CERT_STORE_READONLY_FLAG,
                                   storeNames[st]);
            if (hStore) {
                certContext = CertFindCertificateInStore(hStore, X509_ASN_ENCODING | PKCS_7_ASN_ENCODING,
                                                         0, CERT_FIND_HASH, &hashBlob, NULL);
                if (!certContext) {
                    CertCloseStore(hStore, 0);
                    hStore = NULL;
                } else {
                    foundStoreName = storeNames[st];
                }
            }
        }
    }
    
    if (!certContext) {
        PrintError(L"Certificate not found.");
        return 1;
    }
    
    // Verify certificate context
    if (!certContext->pCertInfo) {
        CertFreeCertificateContext(certContext);
        if (hStore) CertCloseStore(hStore, 0);
        PrintError(L"Invalid certificate context.");
        return 1;
    }
    
    // Display certificate details
    WCHAR subject[256], issuer[256], thumbprint[64], serialNumber[128];
    subject[0] = L'\0';
    issuer[0] = L'\0';
    thumbprint[0] = L'\0';
    serialNumber[0] = L'\0';
    
    GetCertProperty(certContext, 0, subject, 256);
    GetCertProperty(certContext, CERT_NAME_ISSUER_FLAG, issuer, 256);
    GetCertThumbprint(certContext, thumbprint, 64);
    
    if (certContext->pCertInfo->SerialNumber.pbData && certContext->pCertInfo->SerialNumber.cbData > 0) {
        BytesToHex(certContext->pCertInfo->SerialNumber.pbData,
                   certContext->pCertInfo->SerialNumber.cbData, serialNumber, 128);
    } else {
        wcscpy(serialNumber, L"N/A");
    }
    
    SYSTEMTIME stNotBefore, stNotAfter;
    ZeroMemory(&stNotBefore, sizeof(SYSTEMTIME));
    ZeroMemory(&stNotAfter, sizeof(SYSTEMTIME));
    FileTimeToSystemTime(&certContext->pCertInfo->NotBefore, &stNotBefore);
    FileTimeToSystemTime(&certContext->pCertInfo->NotAfter, &stNotAfter);
    
    // Check for private key - skip for ROOT/CA stores to avoid crashes
    BOOL hasPrivateKey = FALSE;
    DWORD keySpec = 0;
    if (foundStoreName && 
        _wcsicmp(foundStoreName, L"ROOT") != 0 && 
        _wcsicmp(foundStoreName, L"CA") != 0) {
        HCRYPTPROV_OR_NCRYPT_KEY_HANDLE hKey = 0;
        BOOL mustFree = FALSE;
        hasPrivateKey = CryptAcquireCertificatePrivateKey(
            certContext, 
            CRYPT_ACQUIRE_CACHE_FLAG | CRYPT_ACQUIRE_COMPARE_KEY_FLAG | CRYPT_ACQUIRE_SILENT_FLAG,
            NULL, &hKey, &keySpec, &mustFree);
        if (hasPrivateKey && mustFree && hKey) {
            CryptReleaseContext(hKey, 0);
        }
    }
    
    wprintf(L"\nCertificate Details:\n");
    wprintf(L"===================\n\n");
    wprintf(L"Subject: %s\n", subject);
    wprintf(L"Issuer: %s\n", issuer);
    wprintf(L"Serial Number: %s\n", serialNumber);
    wprintf(L"Thumbprint (SHA1): %s\n", thumbprint);
    wprintf(L"Valid From: %04d-%02d-%02d %02d:%02d:%02d\n",
            stNotBefore.wYear, stNotBefore.wMonth, stNotBefore.wDay,
            stNotBefore.wHour, stNotBefore.wMinute, stNotBefore.wSecond);
    wprintf(L"Valid To: %04d-%02d-%02d %02d:%02d:%02d\n",
            stNotAfter.wYear, stNotAfter.wMonth, stNotAfter.wDay,
            stNotAfter.wHour, stNotAfter.wMinute, stNotAfter.wSecond);
    wprintf(L"Status: %s\n", IsValidCert(certContext) ? L"Valid" : L"Expired/Not Yet Valid");
    wprintf(L"Private Key: %s\n", hasPrivateKey ? L"Yes" : L"No");
    wprintf(L"Key Spec: 0x%08X\n", keySpec);
    wprintf(L"\n");
    
    CertFreeCertificateContext(certContext);
    if (hStore) CertCloseStore(hStore, 0);
    
    return 0;
}

// Base64 decoding table
static const BYTE base64DecodeTable[256] = {
    255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,
    255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,
    255,255,255,255,255,255,255,255,255,255,255, 62,255,255,255, 63,
     52, 53, 54, 55, 56, 57, 58, 59, 60, 61,255,255,255,  0,255,255,
    255,  0,  1,  2,  3,  4,  5,  6,  7,  8,  9, 10, 11, 12, 13, 14,
     15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25,255,255,255,255,255,
    255, 26, 27, 28, 29, 30, 31, 32, 33, 34, 35, 36, 37, 38, 39, 40,
     41, 42, 43, 44, 45, 46, 47, 48, 49, 50, 51,255,255,255,255,255,
    255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,
    255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,
    255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,
    255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,
    255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,
    255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,
    255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,
    255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255
};

// Decode Base64 string
BOOL DecodeBase64(const char* input, DWORD inputLen, BYTE** output, DWORD* outputLen)
{
    // Calculate output length
    DWORD padding = 0;
    if (inputLen >= 2) {
        if (input[inputLen - 1] == '=') padding++;
        if (input[inputLen - 2] == '=') padding++;
    }
    
    *outputLen = (inputLen / 4) * 3 - padding;
    *output = (BYTE*)malloc(*outputLen);
    if (!*output) return FALSE;
    
    DWORD outIdx = 0;
    BYTE block[4];
    int blockIdx = 0;
    
    for (DWORD i = 0; i < inputLen; i++) {
        BYTE c = input[i];
        
        // Skip whitespace and newlines
        if (c == ' ' || c == '\t' || c == '\r' || c == '\n') continue;
        if (c == '=') break;
        
        BYTE val = base64DecodeTable[c];
        if (val == 255) continue; // Invalid character
        
        block[blockIdx++] = val;
        
        if (blockIdx == 4) {
            (*output)[outIdx++] = (block[0] << 2) | (block[1] >> 4);
            if (outIdx < *outputLen) (*output)[outIdx++] = (block[1] << 4) | (block[2] >> 2);
            if (outIdx < *outputLen) (*output)[outIdx++] = (block[2] << 6) | block[3];
            blockIdx = 0;
        }
    }
    
    *outputLen = outIdx;
    return TRUE;
}

// Detect certificate file format
BOOL IsPFXFile(const WCHAR* filename)
{
    // Check file extension
    const WCHAR* ext = wcsrchr(filename, L'.');
    if (ext) {
        if (_wcsicmp(ext, L".pfx") == 0 || _wcsicmp(ext, L".p12") == 0) {
            return TRUE;
        }
    }
    return FALSE;
}

// Import certificate from CRT/CER file (DER or PEM encoded)
int ImportCertFile(const WCHAR* filename, HCERTSTORE hTargetStore)
{
    // Read certificate file
    HANDLE hFile = CreateFile(filename, GENERIC_READ, FILE_SHARE_READ,
                              NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (hFile == INVALID_HANDLE_VALUE) {
        PrintError(L"Failed to open certificate file.");
        return 0;
    }
    
    DWORD fileSize = GetFileSize(hFile, NULL);
    BYTE* certData = (BYTE*)malloc(fileSize + 1);
    if (!certData) {
        CloseHandle(hFile);
        PrintError(L"Memory allocation failed.");
        return 0;
    }
    
    DWORD bytesRead;
    if (!ReadFile(hFile, certData, fileSize, &bytesRead, NULL)) {
        free(certData);
        CloseHandle(hFile);
        PrintError(L"Failed to read certificate file.");
        return 0;
    }
    CloseHandle(hFile);
    certData[fileSize] = 0;
    
    PCCERT_CONTEXT certContext = NULL;
    
    // Try to decode as DER first
    certContext = CertCreateCertificateContext(X509_ASN_ENCODING | PKCS_7_ASN_ENCODING,
                                               certData, fileSize);
    
    // If DER failed, try PEM (Base64)
    if (!certContext) {
        // Look for PEM headers
        char* beginMarker = strstr((char*)certData, "-----BEGIN CERTIFICATE-----");
        char* endMarker = strstr((char*)certData, "-----END CERTIFICATE-----");
        
        if (beginMarker && endMarker) {
            // Extract Base64 content
            char* base64Start = beginMarker + strlen("-----BEGIN CERTIFICATE-----");
            DWORD base64Len = endMarker - base64Start;
            
            BYTE* decodedData = NULL;
            DWORD decodedSize = 0;
            
            if (DecodeBase64(base64Start, base64Len, &decodedData, &decodedSize)) {
                certContext = CertCreateCertificateContext(
                    X509_ASN_ENCODING | PKCS_7_ASN_ENCODING,
                    decodedData, decodedSize);
                free(decodedData);
            }
        }
    }
    
    free(certData);
    
    if (!certContext) {
        PrintError(L"Failed to parse certificate. File may be corrupted or in unsupported format.");
        return 0;
    }
    
    // Add certificate to store
    if (CertAddCertificateContextToStore(hTargetStore, certContext,
                                         CERT_STORE_ADD_REPLACE_EXISTING, NULL)) {
        WCHAR subject[256], thumbprint[64];
        GetCertProperty(certContext, 0, subject, 256);
        GetCertThumbprint(certContext, thumbprint, 64);
        wprintf(L"Imported: %s\n", subject);
        wprintf(L"Thumbprint: %s\n\n", thumbprint);
        
        CertFreeCertificateContext(certContext);
        return 1;
    }
    
    CertFreeCertificateContext(certContext);
    PrintError(L"Failed to add certificate to store.");
    return 0;
}

// Import PFX/CRT/CER command
int CmdImport(CommandOptions* options)
{
    // Open target store
    HCERTSTORE hTargetStore = CertOpenStore(CERT_STORE_PROV_SYSTEM, 0, NULL,
                                            options->storeLocation, options->storeName);
    if (!hTargetStore) {
        PrintError(L"Failed to open target certificate store.");
        return 1;
    }
    
    int importedCount = 0;
    
    // Determine file type and import accordingly
    if (IsPFXFile(options->pfxFile)) {
        // Import PFX file
        wprintf(L"Importing PFX file...\n");
        
        // Read PFX file
        HANDLE hFile = CreateFile(options->pfxFile, GENERIC_READ, FILE_SHARE_READ,
                                  NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
        if (hFile == INVALID_HANDLE_VALUE) {
            CertCloseStore(hTargetStore, 0);
            PrintError(L"Failed to open PFX file.");
            return 1;
        }
        
        DWORD fileSize = GetFileSize(hFile, NULL);
        BYTE* pfxData = (BYTE*)malloc(fileSize);
        if (!pfxData) {
            CloseHandle(hFile);
            CertCloseStore(hTargetStore, 0);
            PrintError(L"Memory allocation failed.");
            return 1;
        }
        
        DWORD bytesRead;
        if (!ReadFile(hFile, pfxData, fileSize, &bytesRead, NULL)) {
            free(pfxData);
            CloseHandle(hFile);
            CertCloseStore(hTargetStore, 0);
            PrintError(L"Failed to read PFX file.");
            return 1;
        }
        CloseHandle(hFile);
        
        // Import PFX
        CRYPT_DATA_BLOB pfxBlob;
        pfxBlob.cbData = fileSize;
        pfxBlob.pbData = pfxData;
        
        DWORD flags = CRYPT_USER_KEYSET;
        if (options->exportable) {
            flags |= CRYPT_EXPORTABLE;
        }
        if (options->storeLocation == CERT_SYSTEM_STORE_LOCAL_MACHINE) {
            flags = CRYPT_MACHINE_KEYSET;
            if (options->exportable) {
                flags |= CRYPT_EXPORTABLE;
            }
        }
        
        HCERTSTORE hPfxStore = PFXImportCertStore(&pfxBlob, options->password, flags);
        free(pfxData);
        
        if (!hPfxStore) {
            CertCloseStore(hTargetStore, 0);
            PrintError(L"Failed to import PFX. Check password and file format.");
            return 1;
        }
        
        // Import all certificates from PFX to target store
        PCCERT_CONTEXT certContext = NULL;
        
        while ((certContext = CertEnumCertificatesInStore(hPfxStore, certContext)) != NULL) {
            if (CertAddCertificateContextToStore(hTargetStore, certContext,
                                                 CERT_STORE_ADD_REPLACE_EXISTING, NULL)) {
                WCHAR subject[256], thumbprint[64];
                GetCertProperty(certContext, 0, subject, 256);
                GetCertThumbprint(certContext, thumbprint, 64);
                wprintf(L"Imported: %s\n", subject);
                wprintf(L"Thumbprint: %s\n\n", thumbprint);
                importedCount++;
            }
        }
        
        CertCloseStore(hPfxStore, 0);
    } else {
        // Import CRT/CER file
        wprintf(L"Importing CRT/CER file...\n");
        importedCount = ImportCertFile(options->pfxFile, hTargetStore);
    }
    
    if (importedCount > 0) {
        wprintf(L"Successfully imported %d certificate(s) to store '%s'\n", 
                importedCount, options->storeName);
    } else {
        CertCloseStore(hTargetStore, 0);
        PrintError(L"No certificates were imported.");
        return 1;
    }
    
    CertCloseStore(hTargetStore, 0);
    return 0;
}

// Export certificate command
int CmdExport(CommandOptions* options)
{
    // Find certificate
    const WCHAR* storeNames[] = { L"MY", L"ROOT", L"CA", L"TRUST", L"DISALLOWED" };
    DWORD locations[] = { CERT_SYSTEM_STORE_CURRENT_USER, CERT_SYSTEM_STORE_LOCAL_MACHINE };
    
    PCCERT_CONTEXT certContext = NULL;
    HCERTSTORE hStore = NULL;
    const WCHAR* foundStoreName = NULL;
    
    BYTE thumbprintBytes[20];
    DWORD thumbprintLen = 0;
    
    if (!HexToBytes(options->thumbprint, thumbprintBytes, &thumbprintLen) || thumbprintLen != 20) {
        PrintError(L"Invalid thumbprint format.");
        return 1;
    }
    
    CRYPT_HASH_BLOB hashBlob;
    hashBlob.cbData = thumbprintLen;
    hashBlob.pbData = thumbprintBytes;
    
    for (int loc = 0; loc < 2 && !certContext; loc++) {
        for (int st = 0; st < 5 && !certContext; st++) {
            hStore = CertOpenStore(CERT_STORE_PROV_SYSTEM, 0, NULL,
                                   locations[loc] | CERT_STORE_READONLY_FLAG,
                                   storeNames[st]);
            if (hStore) {
                certContext = CertFindCertificateInStore(hStore, X509_ASN_ENCODING | PKCS_7_ASN_ENCODING,
                                                         0, CERT_FIND_HASH, &hashBlob, NULL);
                if (!certContext) {
                    CertCloseStore(hStore, 0);
                    hStore = NULL;
                } else {
                    foundStoreName = storeNames[st];
                }
            }
        }
    }
    
    if (!certContext) {
        PrintError(L"Certificate not found.");
        return 1;
    }
    
    // Create memory store for export
    HCERTSTORE hMemoryStore = CertOpenStore(CERT_STORE_PROV_MEMORY, 0, NULL, 0, NULL);
    if (!hMemoryStore) {
        CertFreeCertificateContext(certContext);
        CertCloseStore(hStore, 0);
        PrintError(L"Failed to create memory store.");
        return 1;
    }
    
    // Add certificate to memory store with private key link
    PCCERT_CONTEXT exportCert = NULL;
    if (!CertAddCertificateContextToStore(hMemoryStore, certContext, 
                                          CERT_STORE_ADD_ALWAYS, &exportCert)) {
        CertCloseStore(hMemoryStore, 0);
        CertFreeCertificateContext(certContext);
        CertCloseStore(hStore, 0);
        PrintError(L"Failed to add certificate to export store.");
        return 1;
    }
    
    // If certificate has private key, set the property - skip for ROOT/CA stores
    DWORD keySpec = 0;
    HCRYPTPROV hProv = 0;
    BOOL freeProvider = FALSE;
    BOOL hasPrivateKey = FALSE;
    
    if (foundStoreName && 
        _wcsicmp(foundStoreName, L"ROOT") != 0 && 
        _wcsicmp(foundStoreName, L"CA") != 0) {
        hasPrivateKey = CryptAcquireCertificatePrivateKey(certContext, 
                                              CRYPT_ACQUIRE_CACHE_FLAG | CRYPT_ACQUIRE_COMPARE_KEY_FLAG | CRYPT_ACQUIRE_SILENT_FLAG,
                                              NULL, &hProv, &keySpec, &freeProvider);
        if (hasPrivateKey) {
            CRYPT_KEY_PROV_INFO keyProvInfo;
            ZeroMemory(&keyProvInfo, sizeof(keyProvInfo));
            
            DWORD provInfoLen = 0;
            if (CertGetCertificateContextProperty(certContext, CERT_KEY_PROV_INFO_PROP_ID,
                                                  NULL, &provInfoLen)) {
                BYTE* provInfoData = (BYTE*)malloc(provInfoLen);
                if (provInfoData) {
                    if (CertGetCertificateContextProperty(certContext, CERT_KEY_PROV_INFO_PROP_ID,
                                                          provInfoData, &provInfoLen)) {
                        CertSetCertificateContextProperty(exportCert, CERT_KEY_PROV_INFO_PROP_ID,
                                                          0, provInfoData);
                    }
                    free(provInfoData);
                }
            }
            
            if (freeProvider && hProv) {
                CryptReleaseContext(hProv, 0);
            }
            
            wprintf(L"Certificate has private key - will be included in export.\n");
        }
    }
    
    // Build and add certificate chain if requested
    if (options->includeChain) {
        CERT_CHAIN_PARA chainPara;
        ZeroMemory(&chainPara, sizeof(chainPara));
        chainPara.cbSize = sizeof(chainPara);
        
        PCCERT_CHAIN_CONTEXT chainContext = NULL;
        if (CertGetCertificateChain(NULL, certContext, NULL, hStore,
                                    &chainPara, 0, NULL, &chainContext)) {
            if (chainContext->cChain > 0) {
                PCERT_SIMPLE_CHAIN simpleChain = chainContext->rgpChain[0];
                for (DWORD i = 0; i < simpleChain->cElement; i++) {
                    PCCERT_CONTEXT chainCert = simpleChain->rgpElement[i]->pCertContext;
                    if (chainCert != certContext) {
                        CertAddCertificateContextToStore(hMemoryStore, chainCert,
                                                        CERT_STORE_ADD_REPLACE_EXISTING, NULL);
                    }
                }
                wprintf(L"Certificate chain added (%d certificates).\n", simpleChain->cElement);
            }
            CertFreeCertificateChain(chainContext);
        }
    }
    
    // Export to PFX
    CRYPT_DATA_BLOB pfxBlob;
    pfxBlob.cbData = 0;
    pfxBlob.pbData = NULL;
    
    DWORD exportFlags = EXPORT_PRIVATE_KEYS | REPORT_NOT_ABLE_TO_EXPORT_PRIVATE_KEY;
    
    if (!PFXExportCertStoreEx(hMemoryStore, &pfxBlob, options->password[0] ? options->password : NULL,
                              NULL, exportFlags)) {
        CertFreeCertificateContext(exportCert);
        CertCloseStore(hMemoryStore, 0);
        CertFreeCertificateContext(certContext);
        CertCloseStore(hStore, 0);
        PrintError(L"Failed to calculate PFX export size.");
        return 1;
    }
    
    pfxBlob.pbData = (BYTE*)malloc(pfxBlob.cbData);
    if (!pfxBlob.pbData) {
        CertFreeCertificateContext(exportCert);
        CertCloseStore(hMemoryStore, 0);
        CertFreeCertificateContext(certContext);
        CertCloseStore(hStore, 0);
        PrintError(L"Memory allocation failed.");
        return 1;
    }
    
    if (!PFXExportCertStoreEx(hMemoryStore, &pfxBlob, options->password[0] ? options->password : NULL,
                              NULL, exportFlags)) {
        free(pfxBlob.pbData);
        CertFreeCertificateContext(exportCert);
        CertCloseStore(hMemoryStore, 0);
        CertFreeCertificateContext(certContext);
        CertCloseStore(hStore, 0);
        PrintError(L"Failed to export PFX.");
        return 1;
    }
    
    // Generate output filename if not specified
    WCHAR outputFile[MAX_PATH];
    if (options->outputFile[0] == L'\0') {
        WCHAR thumbprint[64];
        GetCertThumbprint(certContext, thumbprint, 64);
        swprintf(outputFile, L"cert_%s.pfx", thumbprint);
    } else {
        wcscpy(outputFile, options->outputFile);
    }
    
    // Write to file
    HANDLE hFile = CreateFile(outputFile, GENERIC_WRITE, 0, NULL,
                              CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (hFile == INVALID_HANDLE_VALUE) {
        free(pfxBlob.pbData);
        CertFreeCertificateContext(exportCert);
        CertCloseStore(hMemoryStore, 0);
        CertFreeCertificateContext(certContext);
        CertCloseStore(hStore, 0);
        PrintError(L"Failed to create output file.");
        return 1;
    }
    
    DWORD bytesWritten;
    BOOL writeSuccess = WriteFile(hFile, pfxBlob.pbData, pfxBlob.cbData, &bytesWritten, NULL);
    CloseHandle(hFile);
    free(pfxBlob.pbData);
    
    if (!writeSuccess) {
        CertFreeCertificateContext(exportCert);
        CertCloseStore(hMemoryStore, 0);
        CertFreeCertificateContext(certContext);
        CertCloseStore(hStore, 0);
        PrintError(L"Failed to write PFX file.");
        return 1;
    }
    
    wprintf(L"Certificate exported successfully to: %s\n", outputFile);
    wprintf(L"Size: %d bytes\n", pfxBlob.cbData);
    
    CertFreeCertificateContext(exportCert);
    CertCloseStore(hMemoryStore, 0);
    CertFreeCertificateContext(certContext);
    CertCloseStore(hStore, 0);
    
    return 0;
}

// Delete certificate command
int CmdDelete(CommandOptions* options)
{
    // Open store
    HCERTSTORE hStore = CertOpenStore(CERT_STORE_PROV_SYSTEM, 0, NULL,
                                      options->storeLocation, options->storeName);
    if (!hStore) {
        PrintError(L"Failed to open certificate store.");
        return 1;
    }
    
    // Find certificate
    BYTE thumbprintBytes[20];
    DWORD thumbprintLen = 0;
    
    if (!HexToBytes(options->thumbprint, thumbprintBytes, &thumbprintLen) || thumbprintLen != 20) {
        CertCloseStore(hStore, 0);
        PrintError(L"Invalid thumbprint format.");
        return 1;
    }
    
    CRYPT_HASH_BLOB hashBlob;
    hashBlob.cbData = thumbprintLen;
    hashBlob.pbData = thumbprintBytes;
    
    PCCERT_CONTEXT certContext = CertFindCertificateInStore(
        hStore, X509_ASN_ENCODING | PKCS_7_ASN_ENCODING,
        0, CERT_FIND_HASH, &hashBlob, NULL);
    
    if (!certContext) {
        CertCloseStore(hStore, 0);
        PrintError(L"Certificate not found in specified store.");
        return 1;
    }
    
    // Get certificate info before deletion
    WCHAR subject[256];
    GetCertProperty(certContext, 0, subject, 256);
    
    // Delete certificate
    if (!CertDeleteCertificateFromStore(certContext)) {
        CertCloseStore(hStore, 0);
        PrintError(L"Failed to delete certificate.");
        return 1;
    }
    
    wprintf(L"Certificate deleted successfully.\n");
    wprintf(L"Subject: %s\n", subject);
    wprintf(L"Store: %s\n", options->storeName);
    
    CertCloseStore(hStore, 0);
    return 0;
}

