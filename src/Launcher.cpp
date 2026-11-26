#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <filesystem>
#include <string>
#include <vector>
#include <sstream>

namespace fs = std::filesystem;

static std::wstring GetExeDirectory() {
    std::wstring buffer(32768, L'\0');
    DWORD n = GetModuleFileNameW(nullptr, buffer.data(), static_cast<DWORD>(buffer.size()));
    if (n == 0 || n >= buffer.size()) return L".";
    buffer.resize(n);
    return fs::path(buffer).parent_path().wstring();
}

static std::wstring WinErrorText(DWORD code) {
    wchar_t* message = nullptr;
    DWORD n = FormatMessageW(FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM |
                             FORMAT_MESSAGE_IGNORE_INSERTS,
                             nullptr, code, 0, reinterpret_cast<LPWSTR>(&message), 0, nullptr);
    std::wstring result = n && message ? message : L"Unknown Windows error";
    if (message) LocalFree(message);
    while (!result.empty() && (result.back() == L'\r' || result.back() == L'\n')) result.pop_back();
    return result;
}

static bool EnsureDirectory(const fs::path& path) {
    std::error_code ec;
    fs::create_directories(path, ec);
    return !ec && fs::is_directory(path, ec);
}

static bool SetPortableEnvironment(const fs::path& root) {
    const fs::path profile = root / L"profile";
    const fs::path roaming = profile / L"Roaming";
    const fs::path local = profile / L"Local";
    const fs::path config = root / L"config";
    const fs::path cache = root / L"cache";
    const fs::path data = root / L"data";
    const fs::path logs = root / L"logs";

    for (const auto& p : { roaming, local, config, cache, data, logs }) {
        if (!EnsureDirectory(p)) return false;
    }

    // Go's Windows UserConfigDir/UserCacheDir use APPDATA/LOCALAPPDATA.
    // These are inherited by Sideloadly and its child processes (including the daemon).
    if (!SetEnvironmentVariableW(L"APPDATA", roaming.c_str())) return false;
    if (!SetEnvironmentVariableW(L"LOCALAPPDATA", local.c_str())) return false;

    // Also support libraries that follow the XDG environment variables.
    if (!SetEnvironmentVariableW(L"XDG_CONFIG_HOME", config.c_str())) return false;
    if (!SetEnvironmentVariableW(L"XDG_CACHE_HOME", cache.c_str())) return false;
    if (!SetEnvironmentVariableW(L"XDG_DATA_HOME", data.c_str())) return false;

    return true;
}

static bool LaunchInKillOnCloseJob(const fs::path& app, const fs::path& workingDir) {
    HANDLE job = CreateJobObjectW(nullptr, nullptr);
    if (!job) {
        const DWORD e = GetLastError();
        MessageBoxW(nullptr, (L"CreateJobObject failed:\n" + WinErrorText(e)).c_str(),
                    L"Sideloadly Portable", MB_ICONERROR | MB_OK);
        return false;
    }

    JOBOBJECT_EXTENDED_LIMIT_INFORMATION limits{};
    limits.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
    if (!SetInformationJobObject(job, JobObjectExtendedLimitInformation, &limits, sizeof(limits))) {
        const DWORD e = GetLastError();
        CloseHandle(job);
        MessageBoxW(nullptr, (L"SetInformationJobObject failed:\n" + WinErrorText(e)).c_str(),
                    L"Sideloadly Portable", MB_ICONERROR | MB_OK);
        return false;
    }

    std::wstring commandLine = L"\"" + app.wstring() + L"\"";
    STARTUPINFOW si{};
    si.cb = sizeof(si);
    PROCESS_INFORMATION pi{};

    // Start suspended so the main process is assigned to the job before it can
    // create the daemon. Normal child processes inherit job membership.
    BOOL created = CreateProcessW(
        app.c_str(), commandLine.data(), nullptr, nullptr, FALSE,
        CREATE_SUSPENDED, nullptr, workingDir.c_str(), &si, &pi);

    if (!created) {
        const DWORD e = GetLastError();
        CloseHandle(job);
        MessageBoxW(nullptr, (L"Could not start Sideloadly.exe:\n" + WinErrorText(e)).c_str(),
                    L"Sideloadly Portable", MB_ICONERROR | MB_OK);
        return false;
    }

    if (!AssignProcessToJobObject(job, pi.hProcess)) {
        const DWORD e = GetLastError();
        TerminateProcess(pi.hProcess, 1);
        WaitForSingleObject(pi.hProcess, 5000);
        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);
        CloseHandle(job);
        MessageBoxW(nullptr,
            (L"Could not place Sideloadly in the lifetime-management job.\n"
             L"The application was not started, to avoid leaving its daemon behind.\n\n" +
             WinErrorText(e)).c_str(), L"Sideloadly Portable", MB_ICONERROR | MB_OK);
        return false;
    }

    if (ResumeThread(pi.hThread) == static_cast<DWORD>(-1)) {
        const DWORD e = GetLastError();
        TerminateJobObject(job, 1);
        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);
        CloseHandle(job);
        MessageBoxW(nullptr, (L"ResumeThread failed:\n" + WinErrorText(e)).c_str(),
                    L"Sideloadly Portable", MB_ICONERROR | MB_OK);
        return false;
    }
    CloseHandle(pi.hThread);

    // Keep the job handle alive while Sideloadly runs. If this launcher is
    // closed/crashes, Windows closes the handle and kills all job processes.
    WaitForSingleObject(pi.hProcess, INFINITE);
    CloseHandle(pi.hProcess);
    CloseHandle(job); // KILL_ON_JOB_CLOSE terminates remaining daemon/children.
    return true;
}

int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR, int) {
    const fs::path root = GetExeDirectory();
    const fs::path app = root / L"Sideloadly.exe";

    if (!fs::exists(app)) {
        MessageBoxW(nullptr,
            (L"Sideloadly.exe was not found next to Launcher.exe:\n" + app.wstring()).c_str(),
            L"Sideloadly Portable", MB_ICONERROR | MB_OK);
        return 2;
    }

    if (!SetPortableEnvironment(root)) {
        const DWORD e = GetLastError();
        MessageBoxW(nullptr, (L"Could not prepare portable directories:\n" + WinErrorText(e)).c_str(),
                    L"Sideloadly Portable", MB_ICONERROR | MB_OK);
        return 3;
    }

    return LaunchInKillOnCloseJob(app, root) ? 0 : 4;
}
