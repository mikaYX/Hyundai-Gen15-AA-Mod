/* Plays a recorded H.264 stream with the OpenH264 software decoder and GDI, and times it.
 *
 * Next to the program: IX35Diag\OpenH264\capture.h264 (Annex B) and capture.crc (one CRC-32
 * of the Y, U and V planes per picture, computed on PC).
 * Step 1 decodes the clip once without display and compares the CRCs.
 * Step 2 decodes, converts and shows it in a loop; a touch ends it.
 * The report IX35Diag\OpenH264\OpenH264-report-NN.txt is flushed line by line.
 * No DirectShow, no overlay, no USB device, nothing installed. */
#include "ui.h"
#include "codec_api.h"

void *malloc(size_t);
void free(void *);
void *memset(void *, int, size_t);
DWORD GetFileSize(HANDLE, DWORD *);
BOOL PeekMessageW(MSG *, HWND, UINT, UINT, UINT);
BOOL SetForegroundWindow(HWND);
int GetDeviceCaps(HDC, int);

typedef struct { DWORD size; LONG width, height; WORD planes, bits; DWORD compression, image; LONG x, y; DWORD used, important; DWORD colors[256]; } Bitmap;
int SetDIBitsToDevice(HDC, int, int, DWORD, DWORD, int, int, UINT, UINT, const void *, const Bitmap *, UINT);

#define SCREEN_W 800
#define SCREEN_H 480
#define MAX_UNITS 512
#define MAX_PICTURES 256
#define PLAY_MS 30000
#define PLAY_LOOPS 40

static HANDLE report;
static HWND window;
static volatile BOOL stop;

static BYTE *stream;
static DWORD stream_size;
static DWORD unit_start[MAX_UNITS + 1], unit_count;
static DWORD expected[MAX_PICTURES], expected_count;

static _Alignas(16) WORD rgb[SCREEN_W * SCREEN_H];
static _Alignas(16) BYTE gray[SCREEN_W * SCREEN_H];
static Bitmap bitmap;
static BOOL use_gray;

/* ---- report ---------------------------------------------------------- */
static void text(const char *s)
{
    DWORD n = 0, written;
    while (s[n]) n++;
    if (report != INVALID_HANDLE_VALUE) WriteFile(report, s, n, &written, 0);
}
static void number(DWORD value)
{
    char digits[11];
    int i = 10;
    digits[10] = 0;
    do { digits[--i] = (char)('0' + value % 10); value /= 10; } while (value);
    text(digits + i);
}
static void line(const char *label, DWORD value)
{
    text(label); number(value); text("\r\n");
    FlushFileBuffers(report);
}
static void note(const char *s)
{
    text(s); text("\r\n");
    FlushFileBuffers(report);
}
static void memory(const char *label)
{
    MEMORYSTATUS status;
    status.dwLength = sizeof(status);
    GlobalMemoryStatus(&status);
    text(label); text(" free physical KiB "); number(status.dwAvailPhys / 1024);
    text(", free virtual KiB "); number(status.dwAvailVirtual / 1024); text("\r\n");
    FlushFileBuffers(report);
}

/* ---- files ----------------------------------------------------------- */
static void join(WCHAR *out, const WCHAR *first, const WCHAR *second)
{
    DWORD n = 0;
    while (*first && n + 1 < MAX_PATH) out[n++] = *first++;
    while (*second && n + 1 < MAX_PATH) out[n++] = *second++;
    out[n] = 0;
}
static BYTE *load(const WCHAR *path, DWORD *size, DWORD limit)
{
    HANDLE file = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, 0, OPEN_EXISTING, 0, 0);
    BYTE *data = 0;
    DWORD length, read = 0;
    if (file == INVALID_HANDLE_VALUE) return 0;
    length = GetFileSize(file, 0);
    if (length && length <= limit && (data = malloc(length + 16))) {
        if (!ReadFile(file, data, length, &read, 0) || read != length) { free(data); data = 0; }
        else { memset(data + length, 0, 16); *size = length; }
    }
    CloseHandle(file);
    return data;
}
static HANDLE new_report(const WCHAR *folder)
{
    WCHAR path[MAX_PATH], name[] = L"OpenH264-report-00.txt";
    int i;
    for (i = 0; i < 100; i++) {
        HANDLE file;
        name[16] = (WCHAR)('0' + i / 10);
        name[17] = (WCHAR)('0' + i % 10);
        join(path, folder, name);
        file = CreateFileW(path, GENERIC_WRITE, FILE_SHARE_READ, 0, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, 0);
        if (file != INVALID_HANDLE_VALUE) return file;
    }
    return INVALID_HANDLE_VALUE;
}

/* One entry per NAL unit, start code included. */
static void split(void)
{
    DWORD i;
    for (i = 0; i + 3 < stream_size && unit_count < MAX_UNITS; i++) {
        if (!stream[i] && !stream[i + 1] && stream[i + 2] == 1) {
            unit_start[unit_count++] = i && !stream[i - 1] ? i - 1 : i;
            i += 2;
        }
    }
    unit_start[unit_count] = stream_size;
}

/* ---- picture --------------------------------------------------------- */
static DWORD crc_table[256];
static DWORD crc_add(DWORD crc, const BYTE *data, int width, int height, int stride)
{
    int x, y;
    for (y = 0; y < height; y++, data += stride)
        for (x = 0; x < width; x++)
            crc = (crc >> 8) ^ crc_table[(crc ^ data[x]) & 255];
    return crc;
}
static void crc_init(void)
{
    DWORD i, k, c;
    for (i = 0; i < 256; i++) {
        for (c = i, k = 0; k < 8; k++) c = c & 1 ? 0xedb88320UL ^ (c >> 1) : c >> 1;
        crc_table[i] = c;
    }
}

/* BT.601, limited range, fixed point 8 bits. */
static int y_part[256], rv_part[256], gu_part[256], gv_part[256], bu_part[256];
static BYTE clip[1024];
static void colour_init(void)
{
    int i;
    for (i = 0; i < 256; i++) {
        y_part[i] = 298 * (i - 16) + 128;
        rv_part[i] = 409 * (i - 128);
        gu_part[i] = -100 * (i - 128);
        gv_part[i] = -208 * (i - 128);
        bu_part[i] = 516 * (i - 128);
    }
    for (i = 0; i < 1024; i++) clip[i] = (BYTE)(i < 384 ? 0 : i > 639 ? 255 : i - 384);
}
static WORD pixel(int y, int r, int g, int b)
{
    return (WORD)(((clip[((y + r) >> 8) + 384] & 0xf8) << 8) |
                  ((clip[((y + g) >> 8) + 384] & 0xfc) << 3) |
                  (clip[((y + b) >> 8) + 384] >> 3));
}
static void convert(BYTE *const *plane, const int *stride, int width, int height)
{
    int x, y;
    for (y = 0; y + 1 < height; y += 2) {
        const BYTE *a = plane[0] + y * stride[0], *c = a + stride[0];
        const BYTE *u = plane[1] + (y / 2) * stride[1], *v = plane[2] + (y / 2) * stride[1];
        WORD *top = rgb + (SCREEN_H - 1 - y) * SCREEN_W, *bottom = top - SCREEN_W;
        for (x = 0; x + 1 < width; x += 2) {
            int cb = u[x / 2], cr = v[x / 2];
            int r = rv_part[cr], g = gu_part[cb] + gv_part[cr], b = bu_part[cb];
            top[x] = pixel(y_part[a[x]], r, g, b);
            top[x + 1] = pixel(y_part[a[x + 1]], r, g, b);
            bottom[x] = pixel(y_part[c[x]], r, g, b);
            bottom[x + 1] = pixel(y_part[c[x + 1]], r, g, b);
        }
    }
}
static void convert_gray(const BYTE *luma, int stride, int width, int height)
{
    int x, y;
    for (y = 0; y < height; y++, luma += stride)
        for (x = 0; x < width; x++)
            gray[(SCREEN_H - 1 - y) * SCREEN_W + x] = luma[x];
}
/* Bottom-up DIB: RGB565, or the 8-bit palette the launcher already shows if 16 bits are refused. */
static void bitmap_init(BOOL grey)
{
    DWORD i;
    memset(&bitmap, 0, sizeof(bitmap));
    bitmap.size = 40;
    bitmap.width = SCREEN_W;
    bitmap.height = SCREEN_H;
    bitmap.planes = 1;
    bitmap.bits = grey ? 8 : 16;
    if (grey) {
        bitmap.used = 256;
        for (i = 0; i < 256; i++) bitmap.colors[i] = i * 0x010101UL;
    } else {
        bitmap.compression = 3;
        bitmap.colors[0] = 0xf800;
        bitmap.colors[1] = 0x07e0;
        bitmap.colors[2] = 0x001f;
    }
}
static int show(void)
{
    HDC dc = GetDC(window);
    int lines = SetDIBitsToDevice(dc, 0, 0, SCREEN_W, SCREEN_H, 0, 0, 0, SCREEN_H,
                                  use_gray ? (const void *)gray : (const void *)rgb, &bitmap, 0);
    ReleaseDC(window, dc);
    return lines;
}

static LRESULT window_proc(HWND w, UINT message, WPARAM a, LPARAM b)
{
    if (message == WM_LBUTTONUP || message == WM_CLOSE) { stop = TRUE; return 0; }
    if (message == WM_PAINT) {
        PAINTSTRUCT paint;
        BeginPaint(w, &paint);
        EndPaint(w, &paint);
        return 0;
    }
    return DefWindowProcW(w, message, a, b);
}
static void pump(void)
{
    MSG message;
    while (PeekMessageW(&message, 0, 0, 0, 1)) {
        TranslateMessage(&message);
        DispatchMessageW(&message);
    }
}
static BOOL open_window(void)
{
    WNDCLASS class;
    memset(&class, 0, sizeof(class));
    class.proc = window_proc;
    class.instance = GetModuleHandleW(0);
    class.name = L"IX35Decode";
    if (!RegisterClassW(&class)) return FALSE;
    window = CreateWindowExW(0x00000008, class.name, L"OpenH264", WS_POPUP | WS_VISIBLE,
                             0, 0, SCREEN_W, SCREEN_H, 0, 0, class.instance, 0);
    if (!window) return FALSE;
    ShowWindow(window, 5);
    UpdateWindow(window);
    SetForegroundWindow(window);
    pump();
    return TRUE;
}

/* ---- decoding -------------------------------------------------------- */
typedef struct {
    DWORD pictures, errors, matches, bad_size, last_state;
    DWORD decode_ms, decode_max, convert_ms, convert_max, show_ms, show_max, shown;
} Stats;

static void add_time(DWORD *total, DWORD *max, DWORD value)
{
    *total += value;
    if (value > *max) *max = value;
}

/* Feeds the whole clip once. check: compare CRCs; otherwise display. */
static void run_once(ISVCDecoder *decoder, Stats *stats, BOOL check)
{
    DWORD i, picture = 0, spent = 0;
    /* One extra turn at the end takes out the picture the decoder still holds. */
    for (i = 0; i <= unit_count && !stop; i++) {
        BYTE *plane[3] = {0, 0, 0};
        SBufferInfo info;
        DWORD start;
        DECODING_STATE state;
        int width, height, stride[2], ending;

        memset(&info, 0, sizeof(info));
        start = GetTickCount();
        ending = i == unit_count;
        if (!i || ending) (*decoder)->SetOption(decoder, DECODER_OPTION_END_OF_STREAM, &ending);
        if (ending)
            state = (*decoder)->FlushFrame(decoder, plane, &info);
        else
            state = (*decoder)->DecodeFrameNoDelay(decoder, stream + unit_start[i],
                                                   (int)(unit_start[i + 1] - unit_start[i]), plane, &info);
        spent += GetTickCount() - start;
        if (state) { stats->errors++; stats->last_state = (DWORD)state; }
        if (info.iBufferStatus != 1) continue;

        width = info.UsrData.sSystemBuffer.iWidth;
        height = info.UsrData.sSystemBuffer.iHeight;
        stride[0] = info.UsrData.sSystemBuffer.iStride[0];
        stride[1] = info.UsrData.sSystemBuffer.iStride[1];
        stats->pictures++;
        add_time(&stats->decode_ms, &stats->decode_max, spent);
        if (check) {
            DWORD crc = 0xffffffffUL, value;
            crc = crc_add(crc, plane[0], width, height, stride[0]);
            crc = crc_add(crc, plane[1], width / 2, height / 2, stride[1]);
            crc = crc_add(crc, plane[2], width / 2, height / 2, stride[1]);
            value = crc ^ 0xffffffffUL;
            text("picture "); number(picture + 1); text(": "); number((DWORD)width); text("x"); number((DWORD)height);
            text(", decode ms "); number(spent);
            if (picture < expected_count && value == expected[picture]) { stats->matches++; note(", pixels identical to PC"); }
            else note(", PIXELS DIFFER");
        } else if (width <= SCREEN_W && height <= SCREEN_H) {
            start = GetTickCount();
            if (use_gray) convert_gray(plane[0], stride[0], width, height);
            else convert(plane, stride, width, height);
            add_time(&stats->convert_ms, &stats->convert_max, GetTickCount() - start);
            start = GetTickCount();
            if (show()) stats->shown++;
            add_time(&stats->show_ms, &stats->show_max, GetTickCount() - start);
            pump();
        } else
            stats->bad_size++;
        picture++;
        spent = 0;
    }
}

static ISVCDecoder *open_decoder(void)
{
    ISVCDecoder *decoder = 0;
    SDecodingParam parameters;
    int quiet = 0;
    if (WelsCreateDecoder(&decoder) || !decoder) return 0;
    (*decoder)->SetOption(decoder, DECODER_OPTION_TRACE_LEVEL, &quiet);
    memset(&parameters, 0, sizeof(parameters));
    parameters.uiTargetDqLayer = 0xff;
    parameters.eEcActiveIdc = ERROR_CON_SLICE_COPY;
    parameters.sVideoProperty.eVideoBsType = VIDEO_BITSTREAM_DEFAULT;
    if ((*decoder)->Initialize(decoder, &parameters)) { WelsDestroyDecoder(decoder); return 0; }
    return decoder;
}

static void test(const WCHAR *folder)
{
    WCHAR path[MAX_PATH];
    BYTE *crcs;
    DWORD crc_size = 0, i, begin, elapsed, loops = 0;
    static Stats check, play;
    ISVCDecoder *decoder;

    join(path, folder, L"capture.h264");
    stream = load(path, &stream_size, 4 * 1024 * 1024);
    join(path, folder, L"capture.crc");
    crcs = load(path, &crc_size, sizeof(expected));
    if (!stream || !crcs) {
        note("capture.h264 or capture.crc missing");
        MessageBoxW(0, L"capture.h264 ou capture.crc absent de la cle", L"Test OpenH264", MB_OK);
        return;
    }
    expected_count = crc_size / 4;
    for (i = 0; i < expected_count; i++)
        expected[i] = (DWORD)crcs[4 * i] | ((DWORD)crcs[4 * i + 1] << 8) |
                      ((DWORD)crcs[4 * i + 2] << 16) | ((DWORD)crcs[4 * i + 3] << 24);
    split();
    line("stream bytes ", stream_size);
    line("NAL units ", unit_count);
    memory("before decoder:");
    decoder = open_decoder();
    if (!decoder) {
        note("decoder creation failed");
        MessageBoxW(0, L"Le decodeur ne demarre pas", L"Test OpenH264", MB_OK);
        return;
    }
    note("decoder ready");
    bitmap_init(FALSE);
    colour_init();
    if (!open_window()) note("window creation failed");
    else {
        HDC dc = GetDC(window);
        line("screen bits per pixel ", (DWORD)GetDeviceCaps(dc, BITSPIXEL));
        ReleaseDC(window, dc);
        if (!show()) {
            note("16-bit bitmap refused, grey 8-bit used");
            use_gray = TRUE;
            bitmap_init(TRUE);
            line("grey lines shown ", (DWORD)show());
        }
    }

    note("-- step 1: decode and compare with PC, black screen is normal");
    run_once(decoder, &check, TRUE);
    line("pictures ", check.pictures);
    line("identical to PC ", check.matches);
    line("decoder errors ", check.errors);
    line("last error state ", check.last_state);
    line("decode total ms ", check.decode_ms);
    line("decode max ms ", check.decode_max);
    memory("after first pass:");

    note("-- step 2: playback");
    /* Touches made while the screen was black must not end the playback. */
    pump();
    stop = FALSE;
    begin = GetTickCount();
    while (window && check.pictures && !stop && loops < PLAY_LOOPS && GetTickCount() - begin < PLAY_MS) {
        run_once(decoder, &play, FALSE);
        loops++;
    }
    elapsed = GetTickCount() - begin;
    line("loops ", loops);
    line("pictures decoded ", play.pictures);
    line("pictures shown ", play.shown);
    line("pictures too large ", play.bad_size);
    line("decoder errors ", play.errors);
    line("elapsed ms ", elapsed);
    line("decode total ms ", play.decode_ms);
    line("decode max ms ", play.decode_max);
    line("convert total ms ", play.convert_ms);
    line("convert max ms ", play.convert_max);
    line("display total ms ", play.show_ms);
    line("display max ms ", play.show_max);
    line("pictures per 100 seconds ", elapsed ? play.shown * 100000UL / elapsed : 0);
    note(stop ? "stopped by touch" : "playback finished");
    memory("end:");

    (*decoder)->Uninitialize(decoder);
    WelsDestroyDecoder(decoder);
    if (window) DestroyWindow(window);

    note("");
    note("=== RESUME ===");
    line("Images identiques au PC (24 attendu) : ", check.matches);
    line("Images affichees : ", play.shown);
    {
        DWORD tenths = elapsed ? play.shown * 10000UL / elapsed : 0;
        text("Images par seconde : "); number(tenths / 10); text(","); number(tenths % 10); text("\r\n");
    }
    FlushFileBuffers(report);
    MessageBoxW(0, L"Resultats enregistres sur la cle. Fermez ce message puis retirez la cle.",
                L"Test OpenH264 termine", MB_OK);
}

void DiagEntry(void)
{
    static WCHAR base[MAX_PATH], folder[MAX_PATH];
    DWORD n = GetModuleFileNameW(0, base, MAX_PATH);
    while (n && base[n - 1] != L'\\') n--;
    base[n] = 0;
    join(folder, base, L"IX35Diag\\OpenH264\\");
    report = new_report(folder);
    if (report == INVALID_HANDLE_VALUE)
        MessageBoxW(0, L"Impossible d'ecrire le rapport (dossier IX35Diag\\OpenH264)", L"Test OpenH264", MB_OK);
    else {
        note("IX35 OpenH264 2.6.0 software decoding test");
        crc_init();
        test(folder);
        note("end");
        CloseHandle(report);
    }
    ExitProcess(0);
}
