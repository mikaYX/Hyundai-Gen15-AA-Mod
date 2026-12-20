/* Dedicated, video-only viewer. Uses the locally installed Main decoder. */
#define IX35_VIDEO_DIAG
#define LIVE_MAP_NAME L"IX35CarPlayLiveRing"
#define DiagEntry RegularPlayerEntry
#include "HyundaiPlayLive.c"
#undef DiagEntry

void WINAPI DiagEntry(void){
 WCHAR own[MAX_PATH];
 DWORD n=GetModuleFileNameW(0,own,MAX_PATH),bytes;
 static const WCHAR bom=0xfeff;
 if(!n||n>=MAX_PATH||!same(own,L"\\Temp\\IX35CarPlayView.exe")){
  ExitProcess(1);return;
 }
 cp(base,L"\\Temp\\");
 cp(reportpath,L"\\Temp\\CarPlayLive-view.txt");
 logh=CreateFileW(reportpath,GENERIC_WRITE,FILE_SHARE_READ,0,2,FILE_ATTRIBUTE_NORMAL,0);
 if(logh==INVALID_HANDLE_VALUE){ExitProcess(2);return;}
 if(!WriteFile(logh,&bom,2,&bytes,0)||bytes!=2){CloseHandle(logh);ExitProcess(2);return;}
 case_names[11]=L"CarPlay direct - video";
 live_geom=0;
 add(L"IX35 CarPlay - direct video\r\n");flush();
 media_main(11);
 add(L"END\r\n");flush();
 CloseHandle(logh);
 ExitProcess(logok?0:3);
}
