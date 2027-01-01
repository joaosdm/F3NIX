// ============================================================================
// F3NIX Universal Translation VFS Plugin (f3nix_vfs.xex)
// DashLaunch System DLL Plugin for Xbox 360 (RGH / JTAG)
//
// Transparently redirects game file opens (GOD, XEX, XBLA, or Disc) to
// Hdd1:\F3NIX\Translations\<TITLEID>\<relativePath> whenever a translated
// override exists — zero modification to original game files!
// ============================================================================

#ifdef _XBOX
#include <xtl.h>
#include <xboxmath.h>
#include <cstdio>
#include <cstring>

typedef LONG NTSTATUS;
#define NT_SUCCESS(Status) (((NTSTATUS)(Status)) >= 0)

typedef struct _STRING {
    USHORT Length;
    USHORT MaximumLength;
    PCHAR Buffer;
} STRING, *PSTRING, ANSI_STRING, *PANSI_STRING;

typedef struct _OBJECT_ATTRIBUTES {
    HANDLE RootDirectory;
    PANSI_STRING ObjectName;
    ULONG Attributes;
} OBJECT_ATTRIBUTES, *POBJECT_ATTRIBUTES;

typedef struct _IO_STATUS_BLOCK {
    union {
        NTSTATUS Status;
        PVOID Pointer;
    };
    ULONG_PTR Information;
} IO_STATUS_BLOCK, *PIO_STATUS_BLOCK;

extern "C" {
    DWORD __stdcall XamGetCurrentTitleId(void);
    VOID __stdcall RtlInitAnsiString(PANSI_STRING DestinationString, PCSZ SourceString);
    NTSTATUS __stdcall NtOpenFile(
        PHANDLE FileHandle,
        ACCESS_MASK DesiredAccess,
        POBJECT_ATTRIBUTES ObjectAttributes,
        PIO_STATUS_BLOCK IoStatusBlock,
        ULONG ShareAccess,
        ULONG OpenOptions
    );
    NTSTATUS __stdcall NtCreateFile(
        PHANDLE FileHandle,
        ACCESS_MASK DesiredAccess,
        POBJECT_ATTRIBUTES ObjectAttributes,
        PIO_STATUS_BLOCK IoStatusBlock,
        PLARGE_INTEGER AllocationSize,
        ULONG FileAttributes,
        ULONG ShareAccess,
        ULONG CreateDisposition,
        ULONG CreateOptions
    );
    VOID __stdcall ExCreateThread(
        PHANDLE pHandle,
        DWORD dwStackSize,
        LPDWORD lpThreadId,
        VOID* apiThreadStartup,
        LPTHREAD_START_ROUTINE lpStartAddress,
        LPVOID lpParameter,
        DWORD dwCreationFlagsMod
    );
}

static volatile LONG g_inHook = 0;

static bool IsDashboardOrSystemTitle(DWORD tid) {
    return (tid == 0x00000000 || tid == 0xFFFE07D1 || tid == 0xFFFE07D2 || tid == 0xF3141337);
}

// Extracts relative game asset path from "game:\...", "\Device\CdRom0\...", or mounted GOD paths
static bool ExtractGameRelativePath(const char* raw, char* outRel, size_t outSize) {
    if (!raw || !outRel || outSize < 4) return false;
    const char* p = NULL;

    // Case 1: "game:\foo\bar"
    if (_strnicmp(raw, "game:\\", 6) == 0) {
        p = raw + 6;
    } else if (_strnicmp(raw, "\\??\\game:\\", 10) == 0) {
        p = raw + 10;
    } else if (_strnicmp(raw, "\\Device\\CdRom0\\", 15) == 0) {
        p = raw + 15;
    } else {
        // Case 2: GOD / STFS mounted paths or XEX paths under \Games\<Name>\...
        const char* gamesMarker = strstr(raw, "\\Games\\");
        if (gamesMarker) {
            const char* after = strchr(gamesMarker + 7, '\\');
            if (after && after[1] != '\0') p = after + 1;
        }
    }

    if (!p || !*p) return false;
    // Never redirect executable binaries or our own translation tree
    if (_strnicmp(p, "default.xex", 11) == 0 || strstr(raw, "\\F3NIX\\Translations\\") != NULL) {
        return false;
    }
    size_t len = strlen(p);
    if (len >= outSize) return false;
    memcpy(outRel, p, len + 1);
    return true;
}

static bool TryResolveTranslationOverride(const char* rawPath, char* outDevicePath, size_t outSize) {
    DWORD tid = XamGetCurrentTitleId();
    if (IsDashboardOrSystemTitle(tid)) return false;

    char rel[260];
    if (!ExtractGameRelativePath(rawPath, rel, sizeof(rel))) return false;

    char winPath[320];
    // 1. Check Mods overlay first (Hdd1:\F3NIX\Mods\<TitleID>\<rel>)
    _snprintf(winPath, sizeof(winPath), "Hdd1:\\F3NIX\\Mods\\%08X\\%s", tid, rel);
    winPath[sizeof(winPath) - 1] = '\0';
    DWORD attr = GetFileAttributesA(winPath);
    if (attr != INVALID_FILE_ATTRIBUTES && !(attr & FILE_ATTRIBUTE_DIRECTORY)) {
        _snprintf(outDevicePath, outSize, "\\Device\\Harddisk0\\Partition1\\F3NIX\\Mods\\%08X\\%s", tid, rel);
        outDevicePath[outSize - 1] = '\0';
        return true;
    }

    // 2. Check Translations overlay (Hdd1:\F3NIX\Translations\<TitleID>\<rel>)
    _snprintf(winPath, sizeof(winPath), "Hdd1:\\F3NIX\\Translations\\%08X\\%s", tid, rel);
    winPath[sizeof(winPath) - 1] = '\0';
    attr = GetFileAttributesA(winPath);
    if (attr == INVALID_FILE_ATTRIBUTES || (attr & FILE_ATTRIBUTE_DIRECTORY)) {
        return false;
    }

    _snprintf(outDevicePath, outSize, "\\Device\\Harddisk0\\Partition1\\F3NIX\\Translations\\%08X\\%s", tid, rel);
    outDevicePath[outSize - 1] = '\0';
    return true;
}

typedef NTSTATUS (__stdcall *NtOpenFile_t)(
    PHANDLE, ACCESS_MASK, POBJECT_ATTRIBUTES, PIO_STATUS_BLOCK, ULONG, ULONG
);
typedef NTSTATUS (__stdcall *NtCreateFile_t)(
    PHANDLE, ACCESS_MASK, POBJECT_ATTRIBUTES, PIO_STATUS_BLOCK,
    PLARGE_INTEGER, ULONG, ULONG, ULONG, ULONG
);

static NtOpenFile_t g_origNtOpenFile = NULL;
static NtCreateFile_t g_origNtCreateFile = NULL;

static NTSTATUS __stdcall HookedNtOpenFile(
    PHANDLE FileHandle,
    ACCESS_MASK DesiredAccess,
    POBJECT_ATTRIBUTES ObjectAttributes,
    PIO_STATUS_BLOCK IoStatusBlock,
    ULONG ShareAccess,
    ULONG OpenOptions
) {
    if (g_origNtOpenFile && ObjectAttributes && ObjectAttributes->ObjectName &&
        ObjectAttributes->ObjectName->Buffer && InterlockedCompareExchange(&g_inHook, 1, 0) == 0) {
        char overridePath[340];
        if (TryResolveTranslationOverride(ObjectAttributes->ObjectName->Buffer, overridePath, sizeof(overridePath))) {
            ANSI_STRING newName;
            OBJECT_ATTRIBUTES newAttr = *ObjectAttributes;
            RtlInitAnsiString(&newName, overridePath);
            newAttr.RootDirectory = NULL;
            newAttr.ObjectName = &newName;
            NTSTATUS st = g_origNtOpenFile(FileHandle, DesiredAccess, &newAttr, IoStatusBlock, ShareAccess, OpenOptions);
            InterlockedExchange(&g_inHook, 0);
            if (NT_SUCCESS(st)) return st;
        } else {
            InterlockedExchange(&g_inHook, 0);
        }
    }
    return g_origNtOpenFile(FileHandle, DesiredAccess, ObjectAttributes, IoStatusBlock, ShareAccess, OpenOptions);
}

static NTSTATUS __stdcall HookedNtCreateFile(
    PHANDLE FileHandle,
    ACCESS_MASK DesiredAccess,
    POBJECT_ATTRIBUTES ObjectAttributes,
    PIO_STATUS_BLOCK IoStatusBlock,
    PLARGE_INTEGER AllocationSize,
    ULONG FileAttributes,
    ULONG ShareAccess,
    ULONG CreateDisposition,
    ULONG CreateOptions
) {
    // Only redirect read-only opens (FILE_OPEN = 1) so game saves/writes are never touched
    if (g_origNtCreateFile && CreateDisposition == 1 && ObjectAttributes &&
        ObjectAttributes->ObjectName && ObjectAttributes->ObjectName->Buffer &&
        InterlockedCompareExchange(&g_inHook, 1, 0) == 0) {
        char overridePath[340];
        if (TryResolveTranslationOverride(ObjectAttributes->ObjectName->Buffer, overridePath, sizeof(overridePath))) {
            ANSI_STRING newName;
            OBJECT_ATTRIBUTES newAttr = *ObjectAttributes;
            RtlInitAnsiString(&newName, overridePath);
            newAttr.RootDirectory = NULL;
            newAttr.ObjectName = &newName;
            NTSTATUS st = g_origNtCreateFile(FileHandle, DesiredAccess, &newAttr, IoStatusBlock,
                                             AllocationSize, FileAttributes, ShareAccess, CreateDisposition, CreateOptions);
            InterlockedExchange(&g_inHook, 0);
            if (NT_SUCCESS(st)) return st;
        } else {
            InterlockedExchange(&g_inHook, 0);
        }
    }
    return g_origNtCreateFile(FileHandle, DesiredAccess, ObjectAttributes, IoStatusBlock,
                              AllocationSize, FileAttributes, ShareAccess, CreateDisposition, CreateOptions);
}

// Lightweight PPC trampoline patcher for kernel export hooking
static void PatchKernelFunction(DWORD* addr, DWORD dest, DWORD* stubOut) {
    // Save first 4 instructions + branch back to addr + 4 in stubOut
    for (int i = 0; i < 4; ++i) stubOut[i] = addr[i];
    DWORD retAddr = reinterpret_cast<DWORD>(addr + 4);
    stubOut[4] = 0x3D600000 | ((retAddr >> 16) & 0xFFFF); // lis r11, hi
    stubOut[5] = 0x616B0000 | (retAddr & 0xFFFF);         // ori r11, r11, lo
    stubOut[6] = 0x7D6903A6;                              // mtctr r11
    stubOut[7] = 0x4E800420;                              // bctr

    addr[0] = 0x3D600000 | ((dest >> 16) & 0xFFFF);       // lis r11, hi
    addr[1] = 0x616B0000 | (dest & 0xFFFF);               // ori r11, r11, lo
    addr[2] = 0x7D6903A6;                                 // mtctr r11
    addr[3] = 0x4E800420;                                 // bctr
}

static DWORD g_stubOpenFile[8];
static DWORD g_stubCreateFile[8];

static DWORD WINAPI PluginInitThread(LPVOID) {
    Sleep(3000);
    g_origNtOpenFile = reinterpret_cast<NtOpenFile_t>(g_stubOpenFile);
    g_origNtCreateFile = reinterpret_cast<NtCreateFile_t>(g_stubCreateFile);
    PatchKernelFunction(reinterpret_cast<DWORD*>(NtOpenFile), reinterpret_cast<DWORD>(HookedNtOpenFile), g_stubOpenFile);
    PatchKernelFunction(reinterpret_cast<DWORD*>(NtCreateFile), reinterpret_cast<DWORD>(HookedNtCreateFile), g_stubCreateFile);
    return 0;
}

BOOL APIENTRY DllMain(HANDLE hModule, DWORD ulReason, LPVOID) {
    (void)hModule;
    if (ulReason == DLL_PROCESS_ATTACH) {
        HANDLE hThread = NULL;
        DWORD tid = 0;
        ExCreateThread(&hThread, 0, &tid, (VOID*)0, PluginInitThread, NULL, 0x02);
        if (hThread) CloseHandle(hThread);
    }
    return TRUE;
}
#endif
