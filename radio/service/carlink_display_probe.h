#define LIVE_MAP_NAME L"IX35CarlinkDisplayRing"
#include "live103.h"

static HANDLE display_map;
static LIVE *display_live;
static PROCESS_INFORMATION display_player;
static BOOL display_attempted;
static BOOL display_was_started;
static BYTE display_unit[CARLINK_VIDEO_LIMIT];
static HANDLE display_capture=INVALID_HANDLE_VALUE;
static DWORD display_capture_bytes;
static BOOL display_capture_failed;
BOOL DeleteFileW(const WCHAR*);

static BOOL display_start(void){
 DWORD error,i;
 BYTE *bytes;
 display_attempted=TRUE;
 if(GetFileAttributesW(L"\\Storage Card\\CarlinkUSB\\CarlinkDisplay-view.txt")!=0xffffffffUL&&
    !DeleteFileW(L"\\Storage Card\\CarlinkUSB\\CarlinkDisplay-view.txt"))return FALSE;
 display_map=CreateFileMappingW(INVALID_HANDLE_VALUE,0,LIVE_PAGE_READWRITE,0,sizeof(LIVE),LIVE_MAP_NAME);
 error=GetLastError();
 if(!display_map)return FALSE;
 if(error==ERROR_ALREADY_EXISTS){CloseHandle(display_map);display_map=0;return FALSE;}
 display_live=MapViewOfFile(display_map,LIVE_FILE_MAP_WRITE,0,0,0);
 if(!display_live){CloseHandle(display_map);display_map=0;return FALSE;}
 bytes=(BYTE*)display_live;
 for(i=0;i<sizeof(LIVE)-LIVE_VIDEO_BYTES;i++)bytes[i]=0;
 display_live->size=sizeof(LIVE);display_live->version=LIVE_VERSION;
 display_live->diag_state=1;display_live->diag_beat=GetTickCount();display_live->magic=LIVE_MAGIC;
 if(!CreateProcessW(L"\\Temp\\IX35CarlinkView.exe",0,0,0,FALSE,0,0,0,0,&display_player)){
  UnmapViewOfFile(display_live);CloseHandle(display_map);display_live=0;display_map=0;
  return FALSE;
 }
 CloseHandle(display_player.thread);
 display_was_started=TRUE;
 return TRUE;
}

static void display_heartbeat(void){
 if(display_live)display_live->diag_beat=GetTickCount();
}

static void display_submit(DWORD length){
 DWORD i,mask=0,nal;
 const BYTE *data=display_unit+20;
 if(length<=20||carlink_word(display_unit)!=800||carlink_word(display_unit+4)!=480)return;
 length-=20;
 if(!display_capture_failed){
  DWORD written=0;
  if(display_capture==INVALID_HANDLE_VALUE)
   display_capture=CreateFileW(L"\\Storage Card\\CarlinkUSB\\CarlinkDisplay.h264",GENERIC_WRITE,0,0,2,FILE_ATTRIBUTE_NORMAL,0);
  if(display_capture==INVALID_HANDLE_VALUE||
     !WriteFile(display_capture,data,length,&written,0)||written!=length)
   display_capture_failed=TRUE;
  else display_capture_bytes+=written;
 }
 for(i=0;i+3<length;i++){
  if(data[i]||data[i+1]||data[i+2]!=1)continue;
  nal=data[i+3]&31;
  mask|=1UL<<nal;
  if(nal==7&&i+6<length){
   field(L"SPS profile=",data[i+4]);field(L"SPS level=",data[i+6]);
  }
 }
 if(!(mask&((1UL<<1)|(1UL<<5))))return;
 if(!display_attempted&&(mask&0x1a0)==0x1a0)
  field(L"Viewer started=",display_start());
 if(display_live&&WaitForSingleObject(display_player.process,0)!=0){
  if(!live_put(display_live,data,length,(mask&(1UL<<5))!=0))display_live->au_dropped++;
  display_heartbeat();
 }
}

static void display_finish(void){
 DWORD start=GetTickCount(),exit_code;
 if(display_capture!=INVALID_HANDLE_VALUE){
  if(!FlushFileBuffers(display_capture))display_capture_failed=TRUE;
  if(!CloseHandle(display_capture))display_capture_failed=TRUE;
  display_capture=INVALID_HANDLE_VALUE;
 }
 field(L"Captured H264 bytes=",display_capture_bytes);
 field(L"Capture write error=",display_capture_failed);
 if(!display_live)return;
 while(GetTickCount()-start<20000&&WaitForSingleObject(display_player.process,0)!=0){
  display_heartbeat();Sleep(50);
 }
 field(L"Video units queued=",display_live->au_written);
 field(L"Video units fed to decoder=",display_live->au_fed);
 field(L"Video units rejected=",display_live->au_fail);
 field(L"Video units dropped=",display_live->au_dropped);
 display_live->diag_state=2;
 field(L"Viewer stopped=",WaitForSingleObject(display_player.process,5000)==0);
 if(GetExitCodeProcess(display_player.process,&exit_code))field(L"Viewer exit=",exit_code);
 CloseHandle(display_player.process);
 UnmapViewOfFile(display_live);CloseHandle(display_map);display_live=0;display_map=0;
}
