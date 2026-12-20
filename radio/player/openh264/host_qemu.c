/* PC check only: the COREDLL calls of IX35Decode.c on MIPS Linux system calls, to run the very
 * same objects under qemu-mipsel. The window is simulated; the last picture goes to screen.raw. */
#include <stdint.h>
#include <stddef.h>
#include "ui.h"

static long syscall3(long number, long a, long b, long c)
{
    register long v0 __asm__("$2") = number;
    register long a0 __asm__("$4") = a;
    register long a1 __asm__("$5") = b;
    register long a2 __asm__("$6") = c;
    register long a3 __asm__("$7") = 0;
    __asm__ volatile("syscall" : "+r"(v0), "+r"(a3) : "r"(a0), "r"(a1), "r"(a2)
                     : "$1", "$3", "$8", "$9", "$10", "$11", "$12", "$13", "$14", "$15", "$24", "$25", "hi", "lo", "memory");
    return a3 ? -1 : v0;
}
__asm__(".globl __start\n.set noreorder\n__start:\n addiu $sp,$sp,-32\n jal DiagEntry\n nop\n");

void *memset(void *d, int c, size_t n) { BYTE *p = d; while (n--) *p++ = (BYTE)c; return d; }
void *memmove(void *d, const void *s, size_t n)
{
    BYTE *p = d; const BYTE *q = s;
    if (p < q) while (n--) *p++ = *q++; else while (n--) p[n] = q[n];
    return d;
}
void *memcpy(void *d, const void *s, size_t n) { return memmove(d, s, n); }
int memcmp(const void *a, const void *b, size_t n)
{
    const BYTE *p = a, *q = b;
    for (; n--; p++, q++) if (*p != *q) return *p - *q;
    return 0;
}
static _Alignas(16) BYTE heap[96 << 20];
static size_t used;
void *malloc(size_t n)
{
    void *p;
    n = (n + 31) & ~15u;
    if (n > sizeof(heap) - used) return 0;
    p = heap + used; used += n;
    memset(p, 0xa5, n);
    return p;
}
void free(void *p) { (void)p; }
int abs(int v) { return v < 0 ? -v : v; }
size_t strlen(const char *s) { size_t n = 0; while (s[n]) n++; return n; }
char *strncpy(char *d, const char *s, size_t n)
{
    size_t i = 0;
    for (; i < n && s[i]; i++) d[i] = s[i];
    for (; i < n; i++) d[i] = 0;
    return d;
}
/* Statistics only: their values are not checked here. */
double __dpadd(double a, double b) { (void)b; return a; }
double __dpsub(double a, double b) { (void)b; return a; }
double __dpmul(double a, double b) { (void)b; return a; }
double __dpdiv(double a, double b) { (void)b; return a; }
float __fpdiv(float a, float b) { (void)b; return a; }
double __fptodp(float a) { (void)a; return 0; }
float __dptofp(double a) { (void)a; return 0; }
long __dptoli(double a) { (void)a; return 0; }
double __litodp(long a) { (void)a; return 0; }
double __ultodp(unsigned long a) { (void)a; return 0; }
float __ultofp(unsigned long a) { (void)a; return 0; }
double __ull_to_d(unsigned long long a) { (void)a; return 0; }
double ceil(double a) { return a; }
double log(double a) { return a; }
void *fopen(const char *a, const char *b) { (void)a; (void)b; return 0; }
int fclose(void *f) { (void)f; return 0; }
int fflush(void *f) { (void)f; return 0; }
int fseek(void *f, long a, int b) { (void)f; (void)a; (void)b; return -1; }
size_t fwrite(const void *p, size_t a, size_t b, void *f) { (void)p; (void)a; (void)b; (void)f; return 0; }
int fprintf(void *f, const char *format, ...) { (void)f; (void)format; return 0; }

static const char *ascii(const WCHAR *w)
{
    static char path[MAX_PATH];
    int i = 0;
    for (; w[i] && i < MAX_PATH - 1; i++) path[i] = w[i] == L'\\' ? '/' : (char)w[i];
    path[i] = 0;
    return path;
}
HANDLE CreateFileW(const WCHAR *name, DWORD access, DWORD share, void *security, DWORD creation, DWORD flags, HANDLE other)
{
    long file;
    (void)access; (void)share; (void)security; (void)flags; (void)other;
    file = syscall3(4005, (long)ascii(name), creation == CREATE_NEW ? 0x501 : 0, 0644);
    return file < 0 ? INVALID_HANDLE_VALUE : (HANDLE)file;
}
BOOL ReadFile(HANDLE f, void *p, DWORD n, DWORD *done, void *o)
{
    long r = syscall3(4003, (long)f, (long)p, n);
    (void)o; *done = r < 0 ? 0 : (DWORD)r;
    return r >= 0;
}
BOOL WriteFile(HANDLE f, const void *p, DWORD n, DWORD *done, void *o)
{
    long r = syscall3(4004, (long)f, (long)p, n);
    (void)o; *done = r < 0 ? 0 : (DWORD)r;
    return r >= 0;
}
DWORD GetFileSize(HANDLE f, DWORD *high)
{
    long size = syscall3(4019, (long)f, 0, 2);
    (void)high; syscall3(4019, (long)f, 0, 0);
    return (DWORD)size;
}
BOOL CloseHandle(HANDLE f) { syscall3(4006, (long)f, 0, 0); return TRUE; }
BOOL FlushFileBuffers(HANDLE f) { (void)f; return TRUE; }
DWORD GetModuleFileNameW(HMODULE m, WCHAR *out, DWORD n)
{
    static const WCHAR name[] = L".\\player";
    DWORD i = 0;
    (void)m;
    for (; i < n - 1 && name[i]; i++) out[i] = name[i];
    out[i] = 0;
    return i;
}
BOOL TerminateProcess(HANDLE p, unsigned code) { (void)p; syscall3(4001, code, 0, 0); return TRUE; }
DWORD GetTickCount(void) { static DWORD now; return now += 7; }
void GlobalMemoryStatus(MEMORYSTATUS *s) { memset(s, 0, sizeof(*s)); }
int MessageBoxW(void *w, const WCHAR *text, const WCHAR *title, unsigned type)
{
    (void)w; (void)title; (void)type;
    for (; *text; text++) { char c = (char)*text; syscall3(4004, 1, (long)&c, 1); }
    syscall3(4004, 1, (long)"\n", 1);
    return 1;
}
typedef struct { DWORD size; LONG width, height; WORD planes, bits; } Head;
int SetDIBitsToDevice(HDC dc, int x, int y, DWORD w, DWORD h, int sx, int sy, UINT start, UINT lines, const void *bits, const void *info, UINT use)
{
    long file = syscall3(4005, (long)"screen.raw", 0x301, 0644);
    (void)dc; (void)x; (void)y; (void)sx; (void)sy; (void)start; (void)use;
    if (file >= 0) {
        syscall3(4004, file, (long)bits, w * h * ((const Head *)info)->bits / 8);
        syscall3(4006, file, 0, 0);
    }
    return (int)lines;
}
WORD RegisterClassW(const WNDCLASS *c) { (void)c; return 1; }
HWND CreateWindowExW(DWORD a, const WCHAR *b, const WCHAR *c, DWORD d, int e, int f, int g, int h, HWND i, HANDLE j, HMODULE k, void *l)
{
    (void)a; (void)b; (void)c; (void)d; (void)e; (void)f; (void)g; (void)h; (void)i; (void)j; (void)k; (void)l;
    return (HWND)1;
}
BOOL ShowWindow(HWND w, int s) { (void)w; (void)s; return TRUE; }
BOOL UpdateWindow(HWND w) { (void)w; return TRUE; }
BOOL SetForegroundWindow(HWND w) { (void)w; return TRUE; }
BOOL DestroyWindow(HWND w) { (void)w; return TRUE; }
int GetDeviceCaps(HDC d, int i) { (void)d; (void)i; return 16; }
HDC GetDC(void *w) { (void)w; return (HDC)1; }
int ReleaseDC(void *w, HDC d) { (void)w; (void)d; return 1; }
HMODULE GetModuleHandleW(const WCHAR *n) { (void)n; return 0; }
BOOL PeekMessageW(MSG *m, HWND w, UINT a, UINT b, UINT c) { (void)m; (void)w; (void)a; (void)b; (void)c; return FALSE; }
BOOL TranslateMessage(const MSG *m) { (void)m; return FALSE; }
LRESULT DispatchMessageW(const MSG *m) { (void)m; return 0; }
LRESULT DefWindowProcW(HWND w, UINT m, WPARAM a, LPARAM b) { (void)w; (void)m; (void)a; (void)b; return 0; }
HDC BeginPaint(HWND w, PAINTSTRUCT *p) { (void)w; (void)p; return (HDC)1; }
BOOL EndPaint(HWND w, const PAINTSTRUCT *p) { (void)w; (void)p; return TRUE; }
