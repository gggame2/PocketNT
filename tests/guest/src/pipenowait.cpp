// A synchronous pipe can still be nonblocking. Bound the wait even on a kernel that ignores PIPE_NOWAIT.
#include <windows.h>
#include <cstdio>

static DWORD WINAPI check(void*) {
    char name[80];
    sprintf(name, "\\\\.\\pipe\\pnt-nowait-%lu", GetCurrentProcessId());
    HANDLE p = CreateNamedPipeA(name, PIPE_ACCESS_OUTBOUND, PIPE_TYPE_MESSAGE | PIPE_NOWAIT,
                                PIPE_UNLIMITED_INSTANCES, 40960, 1024, 0, nullptr);
    if (p == INVALID_HANDLE_VALUE) return 1;
    if (ConnectNamedPipe(p, nullptr) || GetLastError() != ERROR_PIPE_LISTENING) return 2;
    HANDLE client = CreateFileA(name, GENERIC_READ, 0, nullptr, OPEN_EXISTING, 0, nullptr);
    if (client == INVALID_HANDLE_VALUE) return 3;
    if (ConnectNamedPipe(p, nullptr) || GetLastError() != ERROR_PIPE_CONNECTED) return 4;
    if (!DisconnectNamedPipe(p)) return 5;
    CloseHandle(client);
    if (ConnectNamedPipe(p, nullptr) || GetLastError() != ERROR_PIPE_LISTENING) return 6;
    if (ConnectNamedPipe(p, nullptr) || GetLastError() != ERROR_PIPE_LISTENING) return 7;
    CloseHandle(p);

    p = CreateNamedPipeA(name, PIPE_ACCESS_DUPLEX, PIPE_WAIT, 1, 1024, 1024, 0, nullptr);
    DWORD mode = PIPE_NOWAIT, state = 0;
    if (!SetNamedPipeHandleState(p, &mode, nullptr, nullptr)) return 8;
    if (!GetNamedPipeHandleStateA(p, &state, nullptr, nullptr, nullptr, nullptr, 0) || state != mode) return 9;
    if (ConnectNamedPipe(p, nullptr) || GetLastError() != ERROR_PIPE_LISTENING) return 10;
    CloseHandle(p);
    return 0;
}

int main() {
    HANDLE thread = CreateThread(nullptr, 0, check, nullptr, 0, nullptr);
    DWORD result = 99;
    if (WaitForSingleObject(thread, 5000) == WAIT_OBJECT_0) GetExitCodeThread(thread, &result);
    printf("nonblocking listen: %lu\n", result);
    return result != 0;
}
