// Diagnostic: compare image page protection on native Windows and PocketNT.
// No proprietary app or DLL is required. Run as a 32-bit program.
#include <windows.h>
#include <cstdio>
#include <cstring>

alignas(4096) static volatile unsigned char private_page[9 * 4096] __attribute__((section(".pntrw"))) = {17};
alignas(4096) static volatile unsigned char shared_page[4096] __attribute__((section(".pntshr"))) = {19};
alignas(4096) static const unsigned char readonly_page[4096] __attribute__((section(".pntro"))) = {23};

alignas(4096) static volatile unsigned char* volatile relocated_pointer __attribute__((section(".pntrel"))) = private_page;

static bool query(const char* label, const void* address, DWORD expect = 0) {
    MEMORY_BASIC_INFORMATION mbi{};
    if (!VirtualQuery(address, &mbi, sizeof(mbi))) {
        std::printf("%s query failed %lu\n", label, GetLastError());
        return false;
    }
    std::printf("%s Protect=0x%lx AllocationProtect=0x%lx Type=0x%lx State=0x%lx\n",
                label, mbi.Protect, mbi.AllocationProtect, mbi.Type, mbi.State);
    if (expect && mbi.Protect != expect) { std::printf("MISMATCH %s expected=0x%lx\n", label, expect); return false; }
    return true;
}

static bool freeze(const char* label, volatile unsigned char* page, DWORD expect) {
    auto address = const_cast<unsigned char*>(page);
    DWORD old = 0, was_readonly = 0;
    if (!VirtualProtect(address, 4096, PAGE_READONLY, &old)) {
        std::printf("%s freeze failed %lu\n", label, GetLastError());
        return false;
    }
    std::printf("%s freeze old=0x%lx\n", label, old);
    bool ok = query("frozen", address, PAGE_READONLY);
    if (old != expect) { std::printf("MISMATCH %s expected old=0x%lx\n", label, expect); ok = false; }
    if (!VirtualProtect(address, 4096, old, &was_readonly)) {
        std::printf("%s restore failed %lu\n", label, GetLastError());
        return false;
    }
    std::printf("%s restore old=0x%lx\n", label, was_readonly);
    return query("restored", address, expect) && ok;
}

int main(int argc, char** argv) {
    auto priv = const_cast<unsigned char*>(private_page);
    auto shared = const_cast<unsigned char*>(shared_page);
    if (argc == 2 && std::strcmp(argv[1], "remote") == 0) {
        std::printf("remote child byte=%u\n", unsigned(private_page[6 * 4096]));
        query("remote child after write", priv + 6 * 4096);
        return private_page[6 * 4096] == 91 ? 0 : 7;
    }
    if (argc == 2 && std::strcmp(argv[1], "child") == 0) {
        std::printf("child initial private=%u shared=%u\n", unsigned(private_page[0]), unsigned(shared_page[0]));
        if (private_page[0] != 17) return 2;
        private_page[0] = 41; shared_page[0] = 43;
        return 0;
    }
    SYSTEM_INFO si{}; GetSystemInfo(&si);
    std::printf("pointer_bits=%u page_size=%lu\n", unsigned(sizeof(void*) * 8), si.dwPageSize);
    if (sizeof(void*) != 4 || si.dwPageSize != 4096) return 3;
    bool ok = query("private before write", priv, PAGE_WRITECOPY);
    std::printf("module=%p relocated_pointer=%p expected=%p\n", GetModuleHandleA(nullptr), (void*)relocated_pointer, priv);
    query("relocated pointer page", const_cast<const void*>(static_cast<volatile void*>(&relocated_pointer)));
    ok = query("shared before write", shared) && ok;
    ok = query("read-only", readonly_page, PAGE_READONLY) && ok;
    ok = query("code", reinterpret_cast<const void*>(&main), PAGE_EXECUTE_READ) && ok;
    ok = freeze("private before write", private_page, PAGE_WRITECOPY) && ok;
    private_page[0] = 37; shared_page[0] = 39;
    ok = query("private after write", priv, PAGE_READWRITE) && ok;
    ok = query("untouched neighbor", priv + 4096, PAGE_WRITECOPY) && ok;
    ok = query("shared after write", shared) && ok;
    ok = freeze("private after write", private_page, PAGE_READWRITE) && ok;
    // A write of the existing value still counts as a write.
    private_page[4096] = private_page[4096];
    ok = query("same-value write", priv + 4096, PAGE_READWRITE) && ok;
    ok = query("untouched file buffer", priv + 8192, PAGE_WRITECOPY) && ok;
    char temp[MAX_PATH]{}, testfile[MAX_PATH]{};
    if (!GetTempPathA(MAX_PATH, temp) || !GetTempFileNameA(temp, "pnt", 0, testfile)) return 6;
    HANDLE f = CreateFileA(testfile, GENERIC_READ | GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_TEMPORARY | FILE_FLAG_DELETE_ON_CLOSE, nullptr);
    if (f != INVALID_HANDLE_VALUE) {
        char ch = 73; DWORD count = 0;
        bool io = WriteFile(f, &ch, 1, &count, nullptr) && count == 1;
        SetFilePointer(f, 0, nullptr, FILE_BEGIN);
        io = io && ReadFile(f, priv + 8192, 1, &count, nullptr) && count == 1 && private_page[8192] == 73;
        SetFilePointer(f, 0, nullptr, FILE_BEGIN);
        count = 0;
        bool short_read = ReadFile(f, priv + 3 * 4096, 8192, &count, nullptr);
        std::printf("short read status=%d count=%lu\n", short_read, count);
        query("short read first page", priv + 3 * 4096);
        query("short read untouched second page", priv + 4 * 4096);
        count = 0;
        bool eof = ReadFile(f, priv + 5 * 4096, 1, &count, nullptr);
        std::printf("EOF read status=%d count=%lu\n", eof, count);
        query("EOF read destination", priv + 5 * 4096);
        CloseHandle(f);
        std::printf("ReadFile into COW image page: %s\n", io ? "ok" : "FAILED");
        ok = query("after file read", priv + 8192, PAGE_READWRITE) && io && ok;
    } else { std::printf("test file create failed %lu\n", GetLastError()); ok = false; }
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
    // Same executable: verify that the child's image address is accessible before attempting the write.
    std::snprintf(command, sizeof command, "\"%s\" remote", exe);
    pi = {};
    if (CreateProcessA(nullptr, command, nullptr, nullptr, TRUE, CREATE_SUSPENDED, nullptr, nullptr, &si2, &pi)) {
        unsigned char value = 255, new_value = 91; SIZE_T bytes = 0;
        BOOL read = ReadProcessMemory(pi.hProcess, priv + 6 * 4096, &value, 1, &bytes);
        std::printf("remote initial read=%d bytes=%zu value=%u\n", read, bytes, unsigned(value));
        if (read && bytes == 1 && value == 0) {
            MEMORY_BASIC_INFORMATION mbi{};
            if (VirtualQueryEx(pi.hProcess, priv + 6 * 4096, &mbi, sizeof mbi))
                std::printf("remote before write Protect=0x%lx\n", mbi.Protect);
            bytes = 0;
            BOOL wrote = WriteProcessMemory(pi.hProcess, priv + 6 * 4096, &new_value, 1, &bytes);
            DWORD error = wrote ? 0 : GetLastError();
            std::printf("remote write=%d bytes=%zu error=%lu\n", wrote, bytes, error);
            ok = wrote && bytes == 1 && ok;
        } else std::printf("remote write not attempted (address unavailable)\n");
        ResumeThread(pi.hThread);
        DWORD remote_wait = WaitForSingleObject(pi.hProcess, 15000), remote_exit = 99;
        GetExitCodeProcess(pi.hProcess, &remote_exit);
        std::printf("remote wait=%lu exit=%lu\n", remote_wait, remote_exit);
        ok = remote_wait == WAIT_OBJECT_0 && remote_exit == 0 && ok;
        CloseHandle(pi.hThread); CloseHandle(pi.hProcess);
    } else std::printf("remote child could not start error=%lu\n", GetLastError());
    DWORD old = 0;
    BOOL changed = VirtualProtect(priv, 4096, PAGE_WRITECOPY, &old);
    std::printf("explicit WRITECOPY on dirty page status=%d old=0x%lx\n", changed, old);
    ok = query("dirty page explicitly reprotected", priv, PAGE_READWRITE) && changed && old == PAGE_READWRITE && ok;
    private_page[0] = 37;
    ok = query("dirty page same-value write again", priv, PAGE_READWRITE) && ok;
    // Does an explicit READWRITE request copy an otherwise untouched page?
    DWORD tmp = 0;
    BOOL rw = VirtualProtect(priv + 7 * 4096, 4096, PAGE_READWRITE, &tmp);
    std::printf("clean page explicit READWRITE status=%d old=0x%lx\n", rw, tmp);
    ok = query("clean page explicit READWRITE", priv + 7 * 4096, PAGE_WRITECOPY) && rw && ok;
    BOOL wc = VirtualProtect(priv + 7 * 4096, 4096, PAGE_WRITECOPY, &tmp);
    std::printf("clean page restoring WRITECOPY status=%d old=0x%lx\n", wc, tmp);
    ok = query("clean page restored WRITECOPY", priv + 7 * 4096, PAGE_WRITECOPY) && wc && ok;
    // Mixed range of written and untouched pages must keep distinct protections.
    private_page[7 * 4096] = 56;
    wc = VirtualProtect(priv + 7 * 4096, 2 * 4096, PAGE_WRITECOPY, &tmp);
    std::printf("mixed range WRITECOPY status=%d old=0x%lx\n", wc, tmp);
    ok = query("mixed first dirty page", priv + 7 * 4096, PAGE_READWRITE) && ok;
    ok = query("mixed untouched page", priv + 8 * 4096, PAGE_WRITECOPY) && wc && ok;
    return ok && wait == WAIT_OBJECT_0 && child == 0 && private_page[0] == 37 && private_page[1] == 55 ? 0 : 1;
}
