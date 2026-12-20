/* What OpenH264 expects from a C++ runtime, libc and threads, on top of COREDLL only.
 * The decoder is used with no threads, so locks and events have nothing to do.
 * WelsLog is silenced by the trace level; its formatting is stubbed here. */
#include <stddef.h>
#include <stdint.h>

void *malloc(size_t);
void free(void *);
unsigned long GetTickCount(void);

/* operator new / delete (mangled names for mipsel). */
void *_Znwj(size_t n) { return malloc(n ? n : 1); }
void *_Znaj(size_t n) { return malloc(n ? n : 1); }
void *_ZnwjRKSt9nothrow_t(size_t n, const void *t) { (void)t; return malloc(n ? n : 1); }
void *_ZnajRKSt9nothrow_t(size_t n, const void *t) { (void)t; return malloc(n ? n : 1); }
void _ZdlPv(void *p) { if (p) free(p); }
void _ZdaPv(void *p) { if (p) free(p); }
void _ZdlPvj(void *p, size_t n) { (void)n; if (p) free(p); }
void _ZdaPvj(void *p, size_t n) { (void)n; if (p) free(p); }
const char _ZSt7nothrow = 0;
void __cxa_pure_virtual(void) { for (;;) {} }

/* 64-bit division, restoring shift and subtract (only timing statistics use it). */
static uint64_t divide(uint64_t a, uint64_t b, uint64_t *rest)
{
    uint64_t q = 0, r = 0;
    int i;
    for (i = 63; i >= 0; i--) {
        r = (r << 1) | ((a >> i) & 1);
        if (r >= b) { r -= b; q |= (uint64_t)1 << i; }
    }
    if (rest) *rest = r;
    return q;
}
uint64_t __udivdi3(uint64_t a, uint64_t b) { return divide(a, b, 0); }
uint64_t __umoddi3(uint64_t a, uint64_t b) { uint64_t r; divide(a, b, &r); return r; }
int64_t __divdi3(int64_t a, int64_t b)
{
    uint64_t q = divide(a < 0 ? -(uint64_t)a : (uint64_t)a, b < 0 ? -(uint64_t)b : (uint64_t)b, 0);
    return (a < 0) != (b < 0) ? -(int64_t)q : (int64_t)q;
}
int64_t __moddi3(int64_t a, int64_t b)
{
    uint64_t r;
    divide(a < 0 ? -(uint64_t)a : (uint64_t)a, b < 0 ? -(uint64_t)b : (uint64_t)b, &r);
    return a < 0 ? -(int64_t)r : (int64_t)r;
}

/* Floating point (decoder statistics only): GCC names to the COREDLL soft-float helpers. */
double __dpadd(double, double);
double __dpmul(double, double);
double __dpdiv(double, double);
float __fpdiv(float, float);
double __fptodp(float);
float __dptofp(double);
long __dptoli(double);
double __litodp(long);
double __ultodp(unsigned long);
float __ultofp(unsigned long);
double __ull_to_d(unsigned long long);
double __dpsub(double, double);
double __adddf3(double a, double b) { return __dpadd(a, b); }
double __muldf3(double a, double b) { return __dpmul(a, b); }
double __divdf3(double a, double b) { return __dpdiv(a, b); }
float __divsf3(float a, float b) { return __fpdiv(a, b); }
double __extendsfdf2(float a) { return __fptodp(a); }
float __truncdfsf2(double a) { return __dptofp(a); }
int __fixdfsi(double a) { return (int)__dptoli(a); }
double __floatsidf(int a) { return __litodp(a); }
double __floatunsidf(unsigned a) { return __ultodp(a); }
float __floatunsisf(unsigned a) { return __ultofp(a); }
double __floatdidf(long long a) { return a < 0 ? __dpsub(0.0, __ull_to_d(-(unsigned long long)a)) : __ull_to_d((unsigned long long)a); }

/* Threads: none are started, locks have no one to exclude. */
int WelsMutexInit(void *m) { (void)m; return 0; }
int WelsMutexDestroy(void *m) { (void)m; return 0; }
int WelsEventOpen(void *e, const char *name) { (void)e; (void)name; return 0; }
int WelsEventClose(void *e, const char *name) { (void)e; (void)name; return 0; }
int WelsThreadCreate(void *t, void *f, void *arg, int attr) { (void)t; (void)f; (void)arg; (void)attr; return 1; }
int WelsThreadJoin(long t) { (void)t; return 0; }
int WelsQueryLogicalProcessInfo(int *info) { *info = 1; return 0; }
int pthread_mutex_init(void *m, const void *a) { (void)m; (void)a; return 0; }
int pthread_mutex_destroy(void *m) { (void)m; return 0; }
int pthread_mutex_lock(void *m) { (void)m; return 0; }
int pthread_mutex_unlock(void *m) { (void)m; return 0; }
int pthread_cond_init(void *c, const void *a) { (void)c; (void)a; return 0; }
int pthread_cond_destroy(void *c) { (void)c; return 0; }
int pthread_cond_wait(void *c, void *m) { (void)c; (void)m; return 0; }
int pthread_cond_broadcast(void *c) { (void)c; return 0; }
int __pthread_cond_timedwait_time64(void *c, void *m, const void *t) { (void)c; (void)m; (void)t; return 0; }
int sem_post(void *s) { (void)s; return 0; }
int sem_wait(void *s) { (void)s; return 0; }
int __sem_timedwait_time64(void *s, const void *t) { (void)s; (void)t; return 0; }

/* Trace output is off; time only feeds statistics. */
static int error_number;
int *__errno_location(void) { return &error_number; }
void *const stderr = 0;
int vsnprintf(char *out, size_t size, const char *format, __builtin_va_list args)
{
    (void)format; (void)args;
    if (size) *out = 0;
    return 0;
}
size_t strftime(char *out, size_t size, const char *format, const void *time)
{
    (void)format; (void)time;
    if (size) *out = 0;
    return 0;
}
int __gettimeofday_time64(int64_t *value, void *zone)
{
    unsigned long now = GetTickCount();
    (void)zone;
    value[0] = now / 1000;
    value[1] = (now % 1000) * 1000;
    return 0;
}
void *__localtime64(const int64_t *time)
{
    static int64_t tm[8];
    (void)time;
    return tm;
}
void __assert_fail(const char *a, const char *b, int c, const char *d) { (void)a; (void)b; (void)c; (void)d; for (;;) {} }
