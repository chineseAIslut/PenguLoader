#include "pengu.h"
#include "hook.h"
#include "browser/browser.h"
#include "include/cef_version.h"

bool check_libcef_version(bool is_browser);
void HookBrowserProcess();
void HookRendererProcess();

#if OS_WIN

EXTERN_C IMAGE_DOS_HEADER __ImageBase;
void InjectThisDll(HANDLE hProcess);

static bool wcsfindi(const wchar_t *str, const wchar_t *sub)
{
    if (!str || !sub)
        return false;
    size_t str_len = wcslen(str), sub_len = wcslen(sub);
    if (sub_len > str_len)
        return false;
    for (size_t i = 0; i <= str_len - sub_len; ++i) {
        for (size_t j = 0; j < sub_len; ++j)
            if (towlower(str[i + j]) != towlower(sub[j]))
                goto next;
        return true;
        next:;
    }
    return false;
}

typedef LONG (WINAPI *RtlGetVersion_t)(PRTL_OSVERSIONINFOW);
typedef LONG (WINAPI *RtlVerifyVersionInfo_t)(PRTL_OSVERSIONINFOEXW, ULONG, ULONGLONG);

static BOOL WINAPI Hooked_GetVersionExW(LPOSVERSIONINFOW lpVersionInformation)
{
    if (!lpVersionInformation)
        return FALSE;

    static auto pRtlGetVersion = reinterpret_cast<RtlGetVersion_t>(
        GetProcAddress(GetModuleHandleA("ntdll.dll"), "RtlGetVersion"));

    if (pRtlGetVersion)
    {
        // LeagueClientUx.exe and LeagueClientUxRender.exe omit the Windows 10/11
        // <supportedOS> manifest GUID, causing GetVersionExW to report Windows 8.0 (6.2)
        // and Chromium's gpu_driver_bug_list to disable DirectComposition, DX12 & overlays.
        if (pRtlGetVersion(reinterpret_cast<PRTL_OSVERSIONINFOW>(lpVersionInformation)) == 0)
            return TRUE;
    }

#pragma warning(push)
#pragma warning(disable: 4996)
    return GetVersionExW(lpVersionInformation);
#pragma warning(pop)
}

static BOOL WINAPI Hooked_VerifyVersionInfoW(LPOSVERSIONINFOEXW lpVersionInformation,
    DWORD dwTypeMask, DWORDLONG dwlConditionMask)
{
    if (!lpVersionInformation)
        return FALSE;

    static auto pRtlVerifyVersionInfo = reinterpret_cast<RtlVerifyVersionInfo_t>(
        GetProcAddress(GetModuleHandleA("ntdll.dll"), "RtlVerifyVersionInfo"));

    if (pRtlVerifyVersionInfo)
    {
        LONG status = pRtlVerifyVersionInfo(
            reinterpret_cast<PRTL_OSVERSIONINFOEXW>(lpVersionInformation),
            dwTypeMask, dwlConditionMask);
        if (status == 0)
            return TRUE;

        // STATUS_REVISION_MISMATCH (0xC0000059) -> ERROR_OLD_WIN_VERSION
        SetLastError(status == static_cast<LONG>(0xC0000059)
            ? ERROR_OLD_WIN_VERSION : ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    return VerifyVersionInfoW(lpVersionInformation, dwTypeMask, dwlConditionMask);
}

static HWND WINAPI Hooked_CreateWindowExW(DWORD dwExStyle, LPCWSTR lpClassName, LPCWSTR lpWindowName,
    DWORD dwStyle, int X, int Y, int nWidth, int nHeight, HWND hWndParent, HMENU hMenu,
    HINSTANCE hInstance, LPVOID lpParam)
{
    HWND hwnd = CreateWindowExW(dwExStyle, lpClassName, lpWindowName, dwStyle,
        X, Y, nWidth, nHeight, hWndParent, hMenu, hInstance, lpParam);

    // Without a Windows 8/10 <supportedOS> manifest on LeagueClientUxRender.exe,
    // win32k rejects WS_EX_LAYERED on WS_CHILD windows (such as Chromium's
    // "Intermediate D3D Window" created with WS_EX_NOREDIRECTIONBITMAP | WS_EX_LAYERED).
    // Retrying without WS_EX_LAYERED preserves WS_EX_NOREDIRECTIONBITMAP + DirectComposition.
    if (!hwnd && (dwStyle & WS_CHILD) && (dwExStyle & WS_EX_LAYERED))
    {
        hwnd = CreateWindowExW(dwExStyle & ~WS_EX_LAYERED, lpClassName, lpWindowName, dwStyle,
            X, Y, nWidth, nHeight, hWndParent, hMenu, hInstance, lpParam);
    }

    return hwnd;
}

static void FixLibcefOsVersion(bool patch_child_window)
{
    if (HMODULE libcef = GetModuleHandleA(LIBCEF_MODULE_NAME))
    {
        dylib::patch_iat(libcef, "KERNEL32.dll", "GetVersionExW", reinterpret_cast<void *>(&Hooked_GetVersionExW));
        dylib::patch_iat(libcef, "KERNEL32.dll", "VerifyVersionInfoW", reinterpret_cast<void *>(&Hooked_VerifyVersionInfoW));
        if (patch_child_window)
            dylib::patch_iat(libcef, "USER32.dll", "CreateWindowExW", reinterpret_cast<void *>(&Hooked_CreateWindowExW));
    }
}

static hook::Hook<decltype(&CreateProcessW)> Old_CreateProcessW;
static BOOL WINAPI Hooked_CreateProcessW(LPCWSTR lpApplicationName, LPWSTR lpCommandLine,
    LPSECURITY_ATTRIBUTES lpProcessAttributes, LPSECURITY_ATTRIBUTES lpThreadAttributes,
    BOOL bInheritHandles, DWORD dwCreationFlags, LPVOID lpEnvironment, LPCWSTR lpCurrentDirectory,
    LPSTARTUPINFOW lpStartupInfo, LPPROCESS_INFORMATION lpProcessInformation)
{
    bool is_ux_render = wcsfindi(lpCommandLine, L"LeagueClientUxRender.exe")
        || wcsfindi(lpApplicationName, L"LeagueClientUxRender.exe");
    bool is_renderer = is_ux_render && wcsfindi(lpCommandLine, L"--type=renderer");
    bool is_gpu = is_ux_render && wcsfindi(lpCommandLine, L"--type=gpu-process");
    bool should_inject = is_renderer || (is_gpu && config::options::fix_os_version());
    bool already_suspended = (dwCreationFlags & CREATE_SUSPENDED) != 0;

    if (should_inject)
        dwCreationFlags |= CREATE_SUSPENDED;

    BOOL success = Old_CreateProcessW(lpApplicationName, lpCommandLine, lpProcessAttributes, lpThreadAttributes,
        bInheritHandles, dwCreationFlags, lpEnvironment, lpCurrentDirectory, lpStartupInfo, lpProcessInformation);

    if (success && should_inject)
    {
        InjectThisDll(lpProcessInformation->hProcess);
        if (!already_suspended)
            ResumeThread(lpProcessInformation->hThread);
    }

    return success;
}

static void Initialize()
{
    WCHAR exe_path[2048]{};
    GetModuleFileNameW(nullptr, exe_path, _countof(exe_path));

    // Determine which process to be hooked.
    // Browser process.
    if (wcsfindi(exe_path, L"LeagueClientUx.exe"))
    {
        if (config::options::fix_os_version())
            FixLibcefOsVersion(false);

        if (config::options::native_window_drag())
            browser::hook_native_drag();

        if (config::options::fix_remoting_poll())
            browser::fix_remoting_poll();

        if (check_libcef_version(true))
        {
            HookBrowserProcess();

            // Hook CreateProcessW.
            Old_CreateProcessW.hook(&CreateProcessW, Hooked_CreateProcessW);
        }
    }
    // Render & GPU subprocesses.
    else if (wcsfindi(exe_path, L"LeagueClientUxRender.exe"))
    {
        const wchar_t *cmdline = GetCommandLineW();
        bool is_gpu = wcsfindi(cmdline, L"--type=gpu-process");
        if (config::options::fix_os_version())
            FixLibcefOsVersion(is_gpu);

        // Renderer only.
        if (wcsfindi(cmdline, L"--type=renderer"))
        {
            if (check_libcef_version(false))
                HookRendererProcess();
        }
    }
}

// DLL entry point.
BOOL APIENTRY DllMain(HMODULE module, DWORD reason, LPVOID reserved)
{
    switch (reason)
    {
        case DLL_PROCESS_ATTACH:
            DisableThreadLibraryCalls(module);
            Initialize();
            break;

        case DLL_THREAD_ATTACH:
        case DLL_THREAD_DETACH:
        case DLL_PROCESS_DETACH:
            break;
    }

    return TRUE;
}

static void InjectThisDll(HANDLE hProcess)
{
    HMODULE kernel32 = GetModuleHandleA("kernel32");
    auto pVirtualAllocEx = (decltype(&VirtualAllocEx))GetProcAddress(kernel32, "VirtualAllocEx");
    auto pVirtualFreeEx = (decltype(&VirtualFreeEx))GetProcAddress(kernel32, "VirtualFreeEx");
    auto pWriteProcessMemory = (decltype(&WriteProcessMemory))GetProcAddress(kernel32, "WriteProcessMemory");
    auto pCreateRemoteThread = (decltype(&CreateRemoteThread))GetProcAddress(kernel32, "CreateRemoteThread");

    WCHAR thisDllPath[2048]{};
    GetModuleFileNameW((HMODULE)&__ImageBase, thisDllPath, _countof(thisDllPath));

    size_t pathSize = (wcslen(thisDllPath) + 1) * sizeof(WCHAR);
    LPVOID pathAddr = pVirtualAllocEx(hProcess, NULL, pathSize, MEM_COMMIT, PAGE_READWRITE);
    if (!pathAddr)
        return;

    if (pWriteProcessMemory(hProcess, pathAddr, thisDllPath, pathSize, NULL))
    {
        HANDLE loader = pCreateRemoteThread(hProcess, NULL, 0, (LPTHREAD_START_ROUTINE)&LoadLibraryW, pathAddr, 0, NULL);
        if (loader)
        {
            WaitForSingleObject(loader, INFINITE);
            CloseHandle(loader);
        }
    }

    if (pVirtualFreeEx)
        pVirtualFreeEx(hProcess, pathAddr, 0, MEM_RELEASE);
}

int APIENTRY _BootstrapEntry(HWND, HINSTANCE, LPWSTR commandLine, int)
{
    LONG (NTAPI *NtQueryInformationProcess)(HANDLE, DWORD, PVOID, ULONG, PULONG);
    LONG (NTAPI *NtRemoveProcessDebug)(HANDLE, HANDLE);
    LONG (NTAPI *NtClose)(HANDLE Handle);

    STARTUPINFOW si;
    PROCESS_INFORMATION pi;
    ZeroMemory(&si, sizeof(si));
    si.cb = sizeof(si);

    if (!CreateProcessW(NULL, commandLine, NULL, NULL, FALSE,
        CREATE_SUSPENDED | DEBUG_ONLY_THIS_PROCESS, NULL, NULL, &si, &pi))
    {
        char msg[128];
        sprintf_s(msg, "Failed to create LeagueClientUx process, last error: 0x%08X.", GetLastError());
        MessageBoxA(NULL, msg, "Pengu Loader bootstrapper", MB_ICONWARNING | MB_OK | MB_TOPMOST);
        return 1;
    }

    HMODULE ntdll = GetModuleHandleA("ntdll");
    (LPVOID &)NtQueryInformationProcess = GetProcAddress(ntdll, "NtQueryInformationProcess");
    (LPVOID &)NtRemoveProcessDebug = GetProcAddress(ntdll, "NtRemoveProcessDebug");
    (LPVOID &)NtClose = GetProcAddress(ntdll, "NtClose");

    HANDLE hDebug;
    if (NtQueryInformationProcess(pi.hProcess, 30, &hDebug, sizeof(HANDLE), 0) >= 0)
    {
        NtRemoveProcessDebug(pi.hProcess, hDebug);
        NtClose(hDebug);
    }

    InjectThisDll(pi.hProcess);
    ResumeThread(pi.hThread);
    WaitForSingleObject(pi.hProcess, INFINITE);

    CloseHandle(pi.hProcess);
    CloseHandle(pi.hThread);
    return 0;
}

#elif OS_MAC

__attribute__((constructor)) static void dllmain(int argc, const char **argv)
{
    std::string prog(argv[0]);
    prog = prog.substr(prog.rfind('/') + 1);

    if (prog == "LeagueClientUx")
    {
#if _DEBUG
        char msg[128];
        snprintf(msg, sizeof(msg)-1, "Debug me: %d", getpid());
        dialog::alert("Continue debugging...", msg);
#endif
        if (check_libcef_version(true))
        {
            HookBrowserProcess();
        }
    }
    else if (prog == "LeagueClientUx Helper (Renderer)")
    {
        if (check_libcef_version(false))
        {
            HookRendererProcess();
        }
    }
}

#endif

int _GetCefVersion()
{
    return CEF_VERSION_MAJOR;
}