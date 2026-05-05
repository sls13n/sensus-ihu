# Diag.exe SWDL / Firmware Update Analysis

## Executive Summary

`Diag.exe` is CONFIRMED as the DIAG-side SWDL / OTA install controller. In the cross-binary update path, `OTAManager.exe` triggers install through `IPI_Diag::NotifyInstall`; `Diag.exe` receives that event, starts the SWDL OTA state machine, validates/parses VBF/CDI/security metadata, writes/stages update data, updates boot-area/loading information, and reports install progress/status back to `OTAManager.exe` via `IPI_OTAManager::NotifyInstallStatusEx`.

`OTAManager.exe` is therefore best classified as OTA orchestrator/UI-owner/status manager, while `Diag.exe` is the SWDL install executor/control component.

## Binary Overview

- Binary: `/Users/saki/Documents/projects/sensus-dipo-dependencies/extracted/SD2/APL/Diag.exe`
- Platform: Windows Embedded CE PE, ARM code. `_start` at `0x21e98c` begins with ARM `push {r4, r5, r6, r7, lr}`.
- Entry point: `_start` `0x21e98c`.
- Relevant imports/classes observed:
  - `IPI_OTAManager::NotifyInstallStatusEx`
  - IPI DIAG event receiver/import strings for `IPI_DiagNotifyInstallEvent`
  - `NSystem::GetLoadingInfo`, `NSystem::SetLoadingInfo`, `NSystem::FlushSystemInfo`
  - `NLOADINGINFO::GetBootArea`, `NLOADINGINFO::SetBootArea`
  - `NFile::{OpenFile, Read, Write, Seek, Flush, Delete}`
  - `NBlockDevice::{Open, Read, Write, Seek, GetSectorSize}`
  - `NFileManager::SearchFile`

## Evidence Summary

### Strong Evidence For Diag.exe Orchestrating SWDL

- CONFIRMED: `Diag.exe` contains explicit SWDL/OTA handlers:
  - `UISwdlOTA_OnIPI_DiagNotifyInstallEvent` at `0x1c7fc0`, xref string `0x457bc0`: `UISwdl_OTA::OnIPI_DiagNotifyInstallEvent ... eOTA_EVENT_INSTALL`.
  - `UISwdlOTA_OnIPI_DiagNotifyInstallCancelEvent` at `0x1c3530`, xref string `0x455d60`: `UISwdl_OTA::OnIPI_DiagNotifyInstallCancelEvent ... eOTA_EVENT_CANCEL`.
  - `UISwdlOTA_RequestChangeSideEvent` at `0x1c9860`, xref string `0x458458`: `SwdlOTA_RequestChangeSideEvent`.
- CONFIRMED: `Diag.exe` reports install state back to OTA Manager:
  - `Diag_OnIPI_NotifyInstall_StatusAndStart` at `0x484c0` calls `IPI_OTAManager::NotifyInstallStatusEx` with app name `DIAG` and status `6`.
  - `UISwdlProgress_CheckAndNotifyOTAManager` at `0x20a96c` calls `IPI_OTAManager::NotifyInstallStatusEx`, with success/failure log strings at `0x489648` and `0x489588`.
- CONFIRMED: `Diag.exe` changes firmware boot areas/loading info:
  - `UISwdlOTA_SetDownloadBootArea` at `0x1c61f8` calls `NLOADINGINFO::GetBootArea`, `NLOADINGINFO::SetBootArea`, `NSystem::SetLoadingInfo`, and `NSystem::FlushSystemInfo`.
  - Success string at `0x4572d8`: `[SetDownloadBootArea] SetBootArea Complete::SWDL[%d] OS[%d] APP[%d] SH[%d]`.
- CONFIRMED: `Diag.exe` performs update package/file parsing and validation:
  - `UISwdlOTA_SearchVbfFile` at `0x1c7a58` searches for `*.vbf`.
  - `SwdlVBF_ParseDescriptionEntry` at `0x212010` parses VBF `description`, `CRC32`, storage location, file count, submodule size/name, start address.
  - `SwdlParser_SetParserError` at `0x20c798` references `CONFIG.CDI`, `SECURITY.DEF`, `CD_INF.CDI`, `Signature`, `HwSnrZgs`, `SwSnrZgs`, `CD-Name`, and `Path-name`.
- CONFIRMED: `Diag.exe` performs CRC/checksum enforcement:
  - `UISwdlOTA_SwdlFileGetDataAndCRC` at `0x1c9d1c` updates CRC state and checks calculated CRC against module metadata.
  - `sub_1c9f78` logs `ERROR**CRC ERROR data[%#x] calc[%#x]` at string `0x4587d8`.
  - Strings include `file_checksum`, `CRC`, `CRC32`, `Signature`, and parser errors for missing/malformed fields.
- CONFIRMED: `Diag.exe` writes/stages update payloads:
  - `SwdlFLManager_SelectTargetAndDownload` at `0x209c38` selects target regions using boot area and NAND memory map items for SWDL, NAVI, APPIMAGE, SHCORE, SNAPSHOT, etc.
  - `SwdlFLManager_StartHddSectorWrite` at `0x207a80` obtains `DataManagerOtherNBlockDevice`, starts a SWDL file/write thread, and logs `Write Hdd Sect Start`.
  - `SwdlFLManager_HddReadWriteThreadBody` at `0x207624` performs `NFile::Write`, `NFile::Flush`, `NFile::Seek`, `NFile::Read`, and CRC update.
  - `NBlockDevice_WriteSectWrapper` at `0x197338` calls `NBlockDevice::Write`.

### Evidence Against Diag.exe Being the Network Downloader

- CONFIRMED: No `http` strings were found in `Diag.exe`.
- CONFIRMED: No direct `KernelIoControl`, `DeviceIoControl`, `SetSystemPowerState`, or `CreateProcess` strings were found in `Diag.exe`.
- INFERRED: Network download/server endpoint discovery is likely outside `Diag.exe`; `Diag.exe` handles SWDL install from staged/local package data.

## Update-Related Functions

### `Diag_OnIPI_NotifyInstall_StatusAndStart` at `0x484c0`

- Purpose: Receives/handles DIAG-side install notification and transitions into SWDL processing.
- Evidence:
  - Sets `NString` to `DIAG`.
  - Calls `IPI_OTAManager::NotifyInstallStatusEx`.
  - Logs `NotifyInstallStatus send Success/Failed [appName:DIAG ...]`.
  - Creates/gets a SWDL-related instance and invokes virtual methods before starting processing.
- Confidence: CONFIRMED.

### `UISwdlOTA_OnIPI_DiagNotifyInstallEvent` at `0x1c7fc0`

- Purpose: IPI event handler for install request from OTA Manager/DIAG IPC.
- Evidence:
  - Referenced by dispatch wrapper `sub_1c97c4` and data table entry `0x507cd0`.
  - Copies install path/folder from event object: `NString::Set(arg1 - 0x10990, *(arg2 + 0x20) + 0xc)`.
  - Logs `UISwdl_OTA::OnIPI_DiagNotifyInstallEvent ... eOTA_EVENT_INSTALL ...`.
  - Calls `UISwdlOTA_ChangeState(..., 0)`.
- Confidence: CONFIRMED.

### `UISwdlOTA_OnIPI_DiagNotifyInstallCancelEvent` at `0x1c3530`

- Purpose: Handles OTA/SWDL cancellation.
- Evidence:
  - Calls `APS_EditorSub::SetSwdlLCSharedMemoryWithMcpuData` when needed.
  - Sets cancel flag and logs `eOTA_EVENT_CANCEL`.
  - Cancel/resume strings include `DeleteResumeFile` and `Swdl_ResumeInfo NULL buffer`.
- Confidence: CONFIRMED.

### `UISwdlOTA_InitializeAndSaveBootAreas` at `0x1c8088`

- Purpose: Initializes SWDL OTA state and snapshots current boot areas.
- Evidence:
  - Reads HW sample/HW ID using `APS_SystemSetting` / `APS_SharedMemoryGetter::GetHwID`.
  - Calls `NSystem::GetLoadingInfo`.
  - Calls `NLOADINGINFO::GetBootArea` for modules:
    - `0`: SWDL
    - `1`: OS/NAVI
    - `4`: SH
    - `2`: APP
  - Logs `[SaveDownloadBootArea] module[%d] area[%d]`.
- Confidence: CONFIRMED.

### `UISwdlOTA_SetDownloadBootArea` at `0x1c61f8`

- Purpose: Writes boot-area/loading-info changes needed for update side switching.
- Evidence:
  - Calls `NLOADINGINFO::GetBootArea` and `NLOADINGINFO::SetBootArea`.
  - Calls `NSystem::SetLoadingInfo`.
  - Calls `NSystem::FlushSystemInfo`.
  - Logs `[SetDownloadBootArea] SetBootArea Complete::SWDL[%d] OS[%d] APP[%d] SH[%d]`.
- Confidence: CONFIRMED.

### `UISwdlOTA_RequestChangeSideEvent` at `0x1c9860`

- Purpose: Handles OTA side-change event and triggers boot-area update.
- Evidence:
  - Calls `UISwdlOTA_SetDownloadBootArea`.
  - On success calls `UISwdlOTA_ChangeState(..., 2)`.
  - Stops/starts related processing object at `arg1 + sub_1137c+0xb8`.
  - Logs `UISwdl_OTA::SwdlOTA_RequestChangeSideEvent`.
- Confidence: CONFIRMED.

### `UISwdlOTA_DownloadNextModule` at `0x1ca2bc`

- Purpose: Main OTA/SWDL module download loop.
- Evidence:
  - References `OTA_Download()`.
  - Handles resume info through `OTA_Resume_SetParameters` / `OTA_Resume_GetResumeInfo`.
  - Special-cases module/storage types `0x16` local config, `0x25` owners manual image, and `0x2b` traffic info.
  - Calls `SwdlMainCpu_InitializeAndDownloadMainModule` and `sub_205b84` for module processing.
- Confidence: CONFIRMED.

### `SwdlMainCpu_InitializeAndDownloadMainModule` at `0x1c5aa0`

- Purpose: Initializes and downloads main CPU SWDL module.
- Evidence:
  - Logs `ERROR***SwdlMainCpu::Initialize`.
  - Calls virtual operation at offset `0xd4`.
  - Calls `sub_209c38` / renamed `SwdlFLManager_SelectTargetAndDownload`.
  - Logs `ERROR***SwdlMainCpu::DownloadMainModule` on failure.
- Confidence: CONFIRMED.

### `SwdlFLManager_SelectTargetAndDownload` at `0x209c38`

- Purpose: Chooses the update target partition/region and dispatches writes.
- Evidence:
  - Uses `NLOADINGINFO::GetBootArea`.
  - Uses NAND memory map items:
    - `NAND_MEM_ITEM_SWDL_SIZE`, `NAND_MEM_ITEM_SWDL2_SIZE`
    - `NAND_MEM_ITEM_NAVI_SIZE`, `NAND_MEM_ITEM_NAVI2_SIZE`
    - `NAND_MEM_ITEM_APPIMAGE1_SIZE`, `NAND_MEM_ITEM_APPIMAGE2_SIZE`
    - `NAND_MEM_ITEM_SHCORE_SIZE`, `NAND_MEM_ITEM_SHCORE2_SIZE`
    - snapshot variants
  - Logs module-specific downloads:
    - `SWDL APPL DOWNLOAD`
    - `NAVI APPL DOWNLOAD`
    - `SH Core DOWNLOAD`
    - `AppImage for SWDL DOWNLOAD`
    - `SnapShotImage for SWDL DOWNLOAD`
- Confidence: CONFIRMED.

### `SwdlFLManager_StartHddSectorWrite` at `0x207a80`

- Purpose: Starts the lower-level sector/file write operation.
- Evidence:
  - Obtains `DataManagerOtherNBlockDevice`.
  - Logs `Write Hdd Sect Start`.
  - Creates a `SwdlFile` worker object/thread.
  - Uses sector size and write offsets.
- Confidence: CONFIRMED.

### `SwdlFLManager_HddReadWriteThreadBody` at `0x207624`

- Purpose: Performs read/write/flush/seek loop and CRC update during install.
- Evidence:
  - Calls `NFile::Write`, `NFile::Flush`, `NFile::Seek`, `NFile::Read`.
  - Logs `Data Write(HDD)`, `Data Read(HDD)`, and write loop errors.
  - Calls CRC update helper and reports `ERROR**comSecCRCUpdate`.
- Confidence: CONFIRMED.

### `NBlockDevice_WriteSectWrapper` at `0x197338`

- Purpose: Raw/sector write wrapper.
- Evidence:
  - Calls `NBlockDevice::Write`.
  - Logs `[WriteSect] Error NBlockDevice::Write()` and `[WriteSect] Error NBlockDevice::Seek()`.
- Confidence: CONFIRMED.

### `UISwdlOTA_SearchVbfFile` at `0x1c7a58`

- Purpose: Searches update path for VBF files.
- Evidence:
  - Logs `VBF File Search Start [SearchPath=[%s]]`.
  - Builds `%s\\*.vbf`.
  - Calls `NFileManager::SearchFile`.
  - Stores result into an internal path string.
- Confidence: CONFIRMED.

### `SwdlVBF_ParseDescriptionEntry` at `0x212010`

- Purpose: Parses VBF description fields.
- Evidence:
  - Parses `description` data fields for CRC32, storage location, number of file, submodule name/size, and start address.
  - Logs `***VBF Error CRC32***`, `***VBF Error CRC32 NOT HEX***`, etc.
- Confidence: CONFIRMED.

### `SwdlParser_SetParserError` at `0x20c798`

- Purpose: Maps parser/security/config errors into SWDL parser status.
- Evidence:
  - References `CONFIG.CDI`, `SECURITY.DEF`, `CD_INF.CDI`, `Signature`, `HwSnrZgs`, `SwSnrZgs`, `CD-Name`, `Path-name`, and `Size`.
  - Logs `>>>SWDL<<<PARSER@SetErrorOfPaserError`.
- Confidence: CONFIRMED.

### `UISwdlProgress_CheckAndNotifyOTAManager` at `0x20a96c`

- Purpose: Polls/checks SWDL progress and notifies OTA Manager.
- Evidence:
  - Calls progress getter `sub_1c6bcc`.
  - Sends `IPI_OTAManager::NotifyInstallStatusEx`.
  - Logs progress transitions and `NotifyInstallStatus send Success/Failed [appName:DIAG status:%d progress:%d path:%s]`.
  - Sets completion/failure flags for states `3`, `4`, `5`, `6`.
- Confidence: CONFIRMED.

## Package / Download Findings

- CONFIRMED: Diag.exe handles local/staged SWDL package data, especially VBF-based update content.
- CONFIRMED file/package artifacts:
  - `*.vbf`
  - `CONFIG.CDI`
  - `SECURITY.DEF`
  - `CD_INF.CDI`
  - `\\PartNumber\\PartNumber1.bin`
  - `\\PartNumber\\PartNumber2.bin`
  - `\\PartNumber\\PartNumber3.bin`
  - `SD\\OTARESUME.DAT`
  - `SD\\temp_OTARESUME.DAT`
- CONFIRMED validation artifacts:
  - `Signature`
  - `CRC`
  - `CRC32`
  - `file_checksum`
  - `HwSnrZgs`
  - `SwSnrZgs`
  - `CD-Name`
  - `Path-name`
- UNCERTAIN: No network endpoint or HTTP behavior was found in Diag.exe. The actual OTA network download may be owned by `OTAManager.exe` or another component.

## Firmware Flashing / Storage Findings

- CONFIRMED: Diag.exe reaches low-level storage write paths.
- CONFIRMED: It references `NBlockDevice` and has a direct write wrapper at `0x197338`.
- CONFIRMED: It selects target storage sizes/regions using NAND memory map names.
- INFERRED: The lower-level physical flash/NAND/eMMC driver access is abstracted behind `NBlockDevice`, `DataManagerOtherNBlockDevice`, and related NDeviceLib/data-manager classes. No direct `DeviceIoControl` or raw WinCE IOCTL string was found in Diag.exe.

## Reboot / Update Mode Findings

- CONFIRMED: Diag.exe sets boot/update side state via `NLOADINGINFO::SetBootArea` and persists it with `NSystem::SetLoadingInfo` / `NSystem::FlushSystemInfo`.
- CONFIRMED: It explicitly tracks boot areas for `SWDL`, `OS`, `APP`, and `SH`.
- NOT FOUND in Diag.exe string search:
  - `KernelIoControl`
  - `IOCTL_HAL_REBOOT`
  - `SetSystemPowerState`
  - `Reboot`
- INFERRED: Diag.exe prepares update mode/side selection but likely does not directly reboot the system. Reboot may be initiated by another system component after Diag reports state/completion.

## Registry and Filesystem Artifacts

- CONFIRMED filesystem artifacts:
  - `SD\\OTARESUME.DAT`
  - `SD\\temp_OTARESUME.DAT`
  - `*.vbf`
  - `CONFIG.CDI`
  - `SECURITY.DEF`
  - `CD_INF.CDI`
  - `\\PartNumber\\PartNumber1.bin`
  - `\\PartNumber\\PartNumber2.bin`
  - `\\PartNumber\\PartNumber3.bin`
  - `\\SD\\Navi\\Traffic\\temp\\`
- CONFIRMED file APIs:
  - `NFile::OpenFile`
  - `NFile::Read`
  - `NFile::Write`
  - `NFile::Seek`
  - `NFile::Flush`
  - `NFile::Delete`
  - `NFileManager::SearchFile`
- Registry artifacts: not confirmed in the inspected SWDL path.

## Cross-Binary Relationship

- `OTAManager.exe`:
  - Calls `IPI_Diag::NotifyInstall` from its system install sequence.
  - Calls `IPI_Diag::NotifyInstallCancel` for cancellation.
  - Receives progress/status from `Diag.exe` through `IPI_OTAManager::NotifyInstallStatusEx`.
- `IPILib.dll`:
  - Implements IPI transport/event construction for `IPI_Diag::NotifyInstall`.
  - Does not itself perform SWDL install.
- `Diag.exe`:
  - Receives the DIAG install event.
  - Owns SWDL OTA state machine, VBF/CDI/security parsing, CRC/checksum validation, resume state, boot-area setup, and write/progress execution.
- `NDeviceLib.dll` / NSystem/NLOADINGINFO:
  - Provides boot/loading-info and storage abstractions used by Diag.exe.

## Role Classification

- `OTAManager.exe`: CONFIRMED OTA/SWDL orchestrator and status owner, not the low-level SWDL executor.
- `Diag.exe`: CONFIRMED SWDL install controller/executor.
- `NDeviceLib.dll` / storage/data-manager components: CONFIRMED provider of boot-area/loading-info and block-device abstractions used by Diag.exe.

## Confidence Assessment

- `Diag.exe` receives and executes SWDL install workflow: CONFIRMED.
- `Diag.exe` reports progress/status to `OTAManager.exe`: CONFIRMED.
- `Diag.exe` parses VBF/CDI/security metadata: CONFIRMED.
- `Diag.exe` performs CRC/checksum validation: CONFIRMED.
- `Diag.exe` stages/writes update data through file/block abstractions: CONFIRMED.
- `Diag.exe` sets boot/update side information: CONFIRMED.
- `Diag.exe` directly reboots the unit: NOT FOUND / UNCERTAIN.
- `Diag.exe` performs network OTA download from remote server: NOT FOUND / UNCERTAIN.

## Next Components to Analyze

- The `DataManagerOtherNBlockDevice` provider / owning binary or DLL, to resolve `NBlockDevice` open paths and physical media mapping.
- `NDeviceLib.dll`, if deeper detail is needed on `NSystem::SetLoadingInfo`, `NLOADINGINFO::SetBootArea`, and actual persistent boot flag storage.
- Any binary receiving completion/status from `OTAManager.exe` and responsible for reboot, since `Diag.exe` shows boot-area setup but no direct reboot API strings.
