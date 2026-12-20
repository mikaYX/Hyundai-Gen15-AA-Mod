/* Read-only CE/MIPS probe. Photograph the result; no report is written. */
#include "windows.h"
BOOL ReadFile(HANDLE,void*,DWORD,DWORD*,void*);
DWORD GetFileSize(HANDLE,DWORD*);

static WCHAR result[512];
static unsigned pos;
static DWORD words[1024];

static void add(const WCHAR *s){
    while (*s && pos < 511) result[pos++] = *s++;
}
static void number(DWORD n){
    if(n >= 10) number(n / 10);
    if(pos < 511) result[pos++] = L'0' + n % 10;
}
static void error(DWORD code){
    add(L"Erreur CE "); number(code);
}

static void lisa(void){
    HANDLE f = CreateFileW(L"\\Storage Card\\System\\Lisa.exe",
                           0x80000000UL, 1, 0, 3, 0, 0); /* read, share read, open existing */
    if(f == INVALID_HANDLE_VALUE){ error(GetLastError()); return; }
    DWORD size = GetFileSize(f,0), hash = 0;
    if(size == 0xffffffffUL){ error(GetLastError()); goto done; }
    add(L"Lisa.exe  "); number(size); add(L" octets\r\n");
    if(!size || size > 16777216 || size % 4){ add(L"Taille inattendue"); goto done; }
    /* Same 32-bit rotate/XOR as right_radio in HyundaiNav.c. */
    for(DWORD left = size; left; ){
        DWORD want = left > sizeof(words) ? sizeof(words) : left, got = 0;
        if(!ReadFile(f,words,want,&got,0)){ error(GetLastError()); goto done; }
        if(got != want){ add(L"Lecture incomplete"); goto done; }
        for(DWORD i = 0; i < got/4; ++i)
            hash = ((hash << 5) | (hash >> 27)) ^ words[i];
        left -= got;
    }
    add(L"Empreinte  ");
    for(int shift = 28; shift >= 0; shift -= 4)
        result[pos++] = L"0123456789ABCDEF"[(hash >> shift) & 15];
    add(size == 723456 && hash == 0x915d6db1UL ?
        L"\r\nLisa conforme (USB non teste)" : L"\r\nLisa differente - ne pas installer");
done:
    CloseHandle(f);
}

void WINAPI DiagEntry(void){
    static SYSTEM_INFO cpu;
    static OSVERSIONINFO os;
    os.dwOSVersionInfoSize = sizeof(os);
    if(GetVersionExW(&os)){
        add(L"CE "); number(os.dwMajorVersion); add(L"."); number(os.dwMinorVersion);
        add(L" build "); number(os.dwBuildNumber);
    }
    GetSystemInfo(&cpu);
    add(L"\r\nCPU "); number(cpu.dwProcessorType);
    add(L" arch "); number(cpu.wProcessorArchitecture);
    add(L"  "); number(GetSystemMetrics(SM_CXSCREEN));
    add(L"x"); number(GetSystemMetrics(SM_CYSCREEN)); add(L"\r\n");
    lisa();
    MessageBoxW(0,result,L"ix35 - Lecture seule",MB_OK);
    ExitProcess(0);
}
