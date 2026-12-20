/* A manifest supplies fixed relative sources and dedicated CE destinations.
 * The USB process starts the local program, which prompts to remove the key. */
#include "ui.h"

BOOL CopyFileW(const WCHAR*,const WCHAR*,BOOL);
BOOL CreateDirectoryW(const WCHAR*,void*);
BOOL MoveFileW(const WCHAR*,const WCHAR*);
BOOL DeleteFileW(const WCHAR*);

typedef struct {
    const WCHAR *source;
    const WCHAR *target;
    DWORD size, crc;
} TestFile;

static BOOL test_path(WCHAR *out, const WCHAR *first, const WCHAR *second)
{
    DWORD count = 0;
    while (*first && count+1 < MAX_PATH)
        out[count++] = *first++;
    while (*second && count+1 < MAX_PATH)
        out[count++] = *second++;
    out[count] = 0;
    return !*first && !*second;
}

static BOOL test_file_matches(const WCHAR *path, DWORD expected_size, DWORD expected_crc)
{
    BYTE data[1024];
    DWORD read, count = 0, crc = 0xffffffffUL;
    HANDLE file = CreateFileW(path,GENERIC_READ,FILE_SHARE_READ,0,OPEN_EXISTING,0,0);
    BOOL valid = FALSE;
    if (file == INVALID_HANDLE_VALUE)
        return FALSE;
    while (ReadFile(file,data,sizeof(data),&read,0)) {
        DWORD i, bit;
        if (!read) {
            valid = count == expected_size && (crc^0xffffffffUL) == expected_crc;
            break;
        }
        if (read > expected_size-count)
            break;
        count += read;
        for (i=0;i<read;i++) {
            crc ^= data[i];
            for (bit=0;bit<8;bit++)
                crc = (crc>>1) ^ (crc&1 ? 0xedb88320UL : 0);
        }
    }
    CloseHandle(file);
    return valid;
}

static BOOL test_copy(const WCHAR *base, const TestFile *file)
{
    WCHAR source[MAX_PATH], stage[MAX_PATH], backup[MAX_PATH];
    BOOL previous;
    DWORD attributes;
    if (!test_path(source,base,file->source) ||
        !test_path(stage,file->target,L".new") || !test_path(backup,file->target,L".bak"))
        return FALSE;
    if (test_file_matches(file->target,file->size,file->crc))
        return TRUE;

    /* Preserve the previous file until the staged replacement is validated. */
    if (!CopyFileW(source,stage,FALSE) || !test_file_matches(stage,file->size,file->crc)) {
        DeleteFileW(stage);
        return FALSE;
    }
    attributes = GetFileAttributesW(file->target);
    previous = attributes != 0xffffffffUL;
    if (previous && (attributes&0x10)) {
        DeleteFileW(stage);
        return FALSE;
    }
    if (previous) {
        DeleteFileW(backup);
        if (!MoveFileW(file->target,backup)) {
            DeleteFileW(stage);
            return FALSE;
        }
    }
    if (!MoveFileW(stage,file->target)) {
        if (previous)
            MoveFileW(backup,file->target);
        DeleteFileW(stage);
        return FALSE;
    }
    if (!test_file_matches(file->target,file->size,file->crc)) {
        DeleteFileW(file->target);
        MoveFileW(backup,file->target);
        return FALSE;
    }
    DeleteFileW(backup);
    return TRUE;
}

static BOOL test_install_and_launch(const WCHAR *directory, const TestFile *files,
                                    DWORD count, const WCHAR *program, const WCHAR *title)
{
    WCHAR base[MAX_PATH], source[MAX_PATH];
    PROCESS_INFORMATION process;
    DWORD n = GetModuleFileNameW(0,base,MAX_PATH), i;
    if (!n || n >= MAX_PATH)
        return FALSE;
    while (n && base[n-1]!=L'\\')
        n--;
    if (!n)
        return FALSE;
    base[n]=0;
    /* Reject incomplete kits before copying anything. */
    for (i=0;i<count;i++) {
        if (!test_path(source,base,files[i].source) ||
            !test_file_matches(source,files[i].size,files[i].crc)) {
            MessageBoxW(0,files[i].source,L"Fichier absent ou incorrect sur la cle",0);
            return FALSE;
        }
    }
    if (directory && !CreateDirectoryW(directory,0)) {
        DWORD attributes = GetFileAttributesW(directory);
        if (attributes == 0xffffffffUL || !(attributes&0x10)) {
            MessageBoxW(0,directory,L"Impossible de creer le dossier",0);
            return FALSE;
        }
    }
    for (i=0;i<count;i++) {
        if (!test_copy(base,&files[i])) {
            MessageBoxW(0,files[i].target,L"Copie ou verification impossible",0);
            return FALSE;
        }
    }
    if (!CreateProcessW(program,0,0,0,FALSE,0,0,0,0,&process)) {
        MessageBoxW(0,L"Les fichiers sont copies. Le test ne demarre pas.",title,0);
        return FALSE;
    }
    CloseHandle(process.thread);
    CloseHandle(process.process);
    return TRUE;
}
