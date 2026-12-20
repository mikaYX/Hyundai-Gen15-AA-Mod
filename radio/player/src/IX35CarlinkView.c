#define IX35_VIDEO_DIAG
#define IX35_THIRD_SERIES
#define IX35_CARLINK_VIEW
#define LIVE_MAP_NAME L"IX35CarlinkDisplayRing"
#define DiagEntry RegularPlayerEntry
#include "HyundaiPlayLive.c"
#undef DiagEntry

void WINAPI DiagEntry(void){
 DWORD written;
 const WCHAR bom=0xfeff;
 cp(base,L"\\Storage Card\\CarlinkUSB\\");
 cp(reportpath,L"\\Storage Card\\CarlinkUSB\\CarlinkDisplay-view.txt");
 logh=CreateFileW(reportpath,GENERIC_WRITE,FILE_SHARE_READ,0,2,FILE_ATTRIBUTE_NORMAL,0);
 if(logh==INVALID_HANDLE_VALUE){ExitProcess(2);return;}
 if(!WriteFile(logh,&bom,2,&written,0)||written!=2){CloseHandle(logh);ExitProcess(2);return;}
 case_names[11]=L"CarPlay USB";
 add(L"CarPlay USB - flux H264 original\r\n");flush();
 media_main(11);
 add(L"END\r\n");flush();
 CloseHandle(logh);
 ExitProcess(logok?0:3);
}
