#ifdef _WIN32
#include <windows.h>
#include <tlhelp32.h>
#include <cstdio>
#include <cstring>

DWORD find_pid(const char* exe_name) {
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) return 0;
    PROCESSENTRY32 pe{};
    pe.dwSize = sizeof(pe);
    DWORD pid = 0;
    if (Process32First(snap, &pe)) {
        do {
            if (_stricmp(pe.szExeFile, exe_name) == 0) {
                pid = pe.th32ProcessID;
                break;
            }
        } while (Process32Next(snap, &pe));
    }
    CloseHandle(snap);
    return pid;
}

int main() {
    const char* dll_path = "C:\\NovaMenu\\libNovaMenu.dll";
    DWORD pid = find_pid("GTA5_Enhanced.exe");
    if (!pid) {
        std::printf("[!] GTA5_Enhanced.exe not running. Load Story Mode first.\n");
        std::getchar();
        return 1;
    }
    HANDLE proc = OpenProcess(PROCESS_CREATE_THREAD | PROCESS_QUERY_INFORMATION |
                              PROCESS_VM_OPERATION | PROCESS_VM_WRITE | PROCESS_VM_READ, FALSE, pid);
    if (!proc) {
        std::printf("[!] OpenProcess failed (err %lu). Right-click -> Run as Administrator.\n", GetLastError());
        std::getchar();
        return 1;
    }
    size_t len = std::strlen(dll_path) + 1;
    void* remote = VirtualAllocEx(proc, nullptr, len, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    WriteProcessMemory(proc, remote, dll_path, len, nullptr);
    auto load_lib = reinterpret_cast<LPTHREAD_START_ROUTINE>(
        GetProcAddress(GetModuleHandleA("kernel32.dll"), "LoadLibraryA"));
    HANDLE thread = CreateRemoteThread(proc, nullptr, 0, load_lib, remote, 0, nullptr);
    if (thread) {
        WaitForSingleObject(thread, 5000);
        CloseHandle(thread);
        std::printf("[+] Injected %s into GTA5_Enhanced.exe (PID %lu)!\n", dll_path, pid);
    } else {
        std::printf("[!] CreateRemoteThread failed (err %lu).\n", GetLastError());
    }
    VirtualFreeEx(proc, remote, 0, MEM_RELEASE);
    CloseHandle(proc);
    std::printf("Press Enter to close...");
    std::getchar();
    return 0;
}
#endif
