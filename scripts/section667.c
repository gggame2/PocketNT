#include <windows.h>
unsigned long _tls_index;
typedef LONG (NTAPI *Map)(HANDLE,HANDLE,PVOID*,ULONG_PTR,SIZE_T,PLARGE_INTEGER,PSIZE_T,ULONG,ULONG,ULONG);
typedef LONG (NTAPI *Extend)(HANDLE,PLARGE_INTEGER);
static void report(char* fmt,...){
    char buf[512];DWORD written;va_list ap;va_start(ap,fmt);
    int n=wvsprintfA(buf,fmt,ap);va_end(ap);WriteFile(GetStdHandle(STD_OUTPUT_HANDLE),buf,n,&written,0);
}
static void query(char *p){
    MEMORY_BASIC_INFORMATION m={0};
    VirtualQuery(p,&m,sizeof(m));
    report("state=%x prot=%x type=%x size=%x allocprot=%x\n",m.State,m.Protect,m.Type,(DWORD)m.RegionSize,m.AllocationProtect);
}
void mainCRTStartup(void){
 HMODULE nt=GetModuleHandleA("ntdll.dll");
 Map map=(Map)GetProcAddress(nt,"NtMapViewOfSection");
 Extend extend=(Extend)GetProcAddress(nt,"NtExtendSection");
 HANDLE f=CreateFileA("local667.tmp",GENERIC_READ|GENERIC_WRITE,0,0,CREATE_NEW,FILE_FLAG_DELETE_ON_CLOSE,0);
 if(f==INVALID_HANDLE_VALUE)ExitProcess(1);
 SetFilePointer(f,0x3000,0,0);SetEndOfFile(f);
 typedef LONG (NTAPI *Create)(PHANDLE,ACCESS_MASK,PVOID,PLARGE_INTEGER,ULONG,ULONG,HANDLE); HANDLE s=0; Create create=(Create)GetProcAddress(nt,"NtCreateSection"); report("create %x\n",create(&s,SECTION_ALL_ACCESS,0,0,PAGE_READWRITE,SEC_COMMIT,f));
 SIZE_T size=0x2000000;char* p=0;
 LONG status=map(s,GetCurrentProcess(),(PVOID*)&p,0,0,0,&size,2,MEM_RESERVE,PAGE_READWRITE);
 report("map %x\n",status);if(status<0)ExitProcess(2);
 query(p);query(p+0x3010);
 LARGE_INTEGER n;n.QuadPart=0x4000;
 status=extend(s,&n);
 report("extend %x file %x\n",status,GetFileSize(f,0));query(p+0x3010);query(p+0x4010);
 MEMORY_BASIC_INFORMATION m;VirtualQuery(p+0x3010,&m,sizeof(m));if(status>=0 && m.State==MEM_COMMIT){p[0x3010]=42;report("read %d\n",*(volatile char*)(p+0x3010));}
 ExitProcess(0);
}
void wWinMainCRTStartup(void){mainCRTStartup();}


