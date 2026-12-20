#define IX35_VIDEO_DIAG
#define DiagEntry RegularPlayerEntry
#include "HyundaiPlayLive.c"
#undef DiagEntry

void WINAPI DiagEntry(void){
 DWORD written;
 const WCHAR bom=0xfeff;
 cp(base,L"\\Storage Card\\CarlinkUSB\\");
 cp(reportpath,L"\\Storage Card\\CarlinkUSB\\CarlinkReference-view.txt");
 logh=CreateFileW(reportpath,GENERIC_WRITE,FILE_SHARE_READ,0,2,FILE_ATTRIBUTE_NORMAL,0);
 if(logh==INVALID_HANDLE_VALUE){ExitProcess(2);return;}
 if(!WriteFile(logh,&bom,2,&written,0)||written!=2){CloseHandle(logh);ExitProcess(2);return;}
 clips[10]=L"CarlinkReference.haa";
 case_names[10]=L"CarPlay - extrait converti sur PC";
 add(L"CarPlay - extrait converti Main par le PC\r\n");flush();
 media_main(10);
 add(L"END\r\n");flush();
 CloseHandle(logh);
 ExitProcess(logok?0:3);
}
