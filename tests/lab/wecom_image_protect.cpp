// Diagnostic: compare image page protection on native Windows and PocketNT.
// No proprietary app or DLL is required. Run as a 32-bit program.
#include <windows.h>
#include <cstdio>
#include <cstring>

alignas(4096) static volatile unsigned char private_page[4096] __attribute__((section(".pntrw"))) = {17};
alignas(4096) static volatile unsigned char shared_page[4096] __attribute__((section(".pntshr"))) = {19};
alignas(4096) static const unsigned char readonly_page[4096] __attribute__((section(".pntro"))) = {23};

static bool query(const char* label, const void* address) {
    MEMORY_BASIC_INFORMATION mbi{};
    if (!VirtualQuery(address, &mbi, sizeof(mbi))) {
        std::printf("%s query failed %lu\n", label, GetLastError());
        return false;
    }
    std::printf("%s Protect=0x%lx AllocationProtect=0x%lx Type=0x%lx State=0x%lx\n",
                label, mbi.Protect, mbi.AllocationProtect, mbi.Type, mbi.State);
    return true;
}

static bool freeze(const char* label, volatile unsigned char* page) {
    auto address = const_cast<unsigned char*>(page);
    DWORD old = 0, was_readonly = 0;
    if (!VirtualProtect(address, 4096, PAGE_READONLY, &old)) {
        std::printf("%s freeze failed %lu\n", label, GetLastError());
        return false;
    }
    std::printf("%s freeze old=0x%lx\n", label, old);
    bool ok = query("frozen", address);
    if (!VirtualProtect(address, 4096, old, &was_readonly)) {
        std::printf("%s restore failed %lu\n", label, GetLastError());
        return false;
    }
    std::printf("%s restore old=0x%lx\n", label, was_readonly);
    return query("restored", address) && ok;
}

int main(int argc, char** argv) {
    auto priv = const_cast<unsigned char*>(private_page);
    auto shared = const_cast<unsigned char*>(shared_page);
    if (argc == 2 && std::strcmp(argv[1], "child") == 0) {
        std::printf("child initial private=%u shared=%u\n", unsigned(private_page[0]), unsigned(shared_page[0]));
        if (private_page[0] != 17) return 2;
        private_page[0] = 41; shared_page[0] = 43;
        return 0;
    }
    SYSTEM_INFO si{}; GetSystemInfo(&si);
    std::printf("pointer_bits=%u page_size=%lu\n", unsigned(sizeof(void*) * 8), si.dwPageSize);
    if (sizeof(void*) != 4 || si.dwPageSize != 4096) return 3;
    bool ok = query("private before write", priv) && query("shared before write", shared) &&
              query("read-only", readonly_page) && query("code", reinterpret_cast<const void*>(&main));
    ok = freeze("private before write", private_page) && ok;
    private_page[0] = 37; shared_page[0] = 39;
    ok = query("private after write", priv) && query("shared after write", shared) && ok;
    ok = freeze("private after write", private_page) && ok;
    private_page[1] = 55;
    char exe[MAX_PATH]{}, command[MAX_PATH + 16]{};
    if (!GetModuleFileNameA(nullptr, exe, MAX_PATH)) return 4;
    std::snprintf(command, sizeof command, "\"%s\" child", exe);
    STARTUPINFOA si2{}; si2.cb = sizeof si2;
    PROCESS_INFORMATION pi{};
    std::fflush(stdout);
    if (!CreateProcessA(nullptr, command, nullptr, nullptr, TRUE, 0, nullptr, nullptr, &si2, &pi)) {
        std::printf("child create failed %lu\n", GetLastError());
        return 5;
    }
    DWORD wait = WaitForSingleObject(pi.hProcess, 15000), child = 99;
    GetExitCodeProcess(pi.hProcess, &child);
    CloseHandle(pi.hThread); CloseHandle(pi.hProcess);
    std::printf("child wait=%lu exit=%lu parent private=%u shared=%u\n", wait, child,
                unsigned(private_page[0]), unsigned(shared_page[0]));
    return ok && wait == WAIT_OBJECT_0 && child == 0 && private_page[0] == 37 && private_page[1] == 55 ? 0 : 1;
}
