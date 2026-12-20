/* Read-only inventory for wired projection feasibility. No device requests.
 * Registry entries alone cannot establish the capabilities of the dash port. */
#include "windows.h"
static WCHAR result[768],name[256];
static unsigned pos;
static void add(const WCHAR *s){
 while(*s && pos < 767)result[pos++]=*s++;
}
static void drivers(const WCHAR *label,const WCHAR *path){
 HKEY key;
 LONG rc=RegOpenKeyExW(HKEY_LOCAL_MACHINE,path,0,KEY_READ,&key);
 add(label);
 if(rc){add(rc==ERROR_FILE_NOT_FOUND?L"absent\r\n":L"illisible\r\n");return;}
 for(DWORD i=0;i<=4;i++){
  DWORD len=255;
  rc=RegEnumKeyExW(key,i,name,&len,0,0,0,0);
  if(rc==ERROR_NO_MORE_ITEMS){if(!i)add(L"vide");break;}
  if(rc){add(L"lecture incomplete");break;}
  if(i==4){add(L" ...");break;}
  name[20]=0;
  if(i)add(L", ");
  add(name);
 }
 RegCloseKey(key);
 add(L"\r\n");
}
static void module(const WCHAR *file){
 add(file);
 add(GetFileAttributesW(file)==0xffffffffUL?L"  non visible\r\n":L"  present\r\n");
}
void WINAPI DiagEntry(void){
 drivers(L"USB Function  ",L"Drivers\\USB\\FunctionDrivers");
 drivers(L"USB Client  ",L"Drivers\\USB\\ClientDrivers");
 drivers(L"USB OTG  ",L"Drivers\\BuiltIn\\OTG");
 module(L"\\Windows\\usbfn.dll");
 module(L"\\Windows\\rndisfn.dll");
 module(L"\\Windows\\usb8023.dll");
 add(L"Inventaire uniquement. Compatibilite non etablie.");
 MessageBoxW(0,result,L"ix35 - USB - lecture seule",MB_OK);
 ExitProcess(0);
}
