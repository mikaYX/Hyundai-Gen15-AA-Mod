/* Run from CE Temp so the only USB socket can be unplugged safely.
 * Inventory only. Never read device IDs, serials or arbitrary registry values. */
#include "ui.h"
static WCHAR logbuf[65536], path[MAX_PATH], field[256], child[256];
static DWORD used;
static const WCHAR title[]=L"ix35 USB V2";
static void add(const WCHAR *s){
 while(*s && used<65535)logbuf[used++]=*s++;
}
static void value(HKEY k,const WCHAR *label){
 DWORD type=0,size=sizeof(field)-sizeof(WCHAR);
 if(RegQueryValueExW(k,label,0,&type,(BYTE*)field,&size)||type!=REG_SZ||size>=sizeof(field))return;
 field[size/2]=0;
 add(L" ");add(label);add(L"=");add(field);
}
static void inventory(const WCHAR *branch,BOOL active){
 HKEY root,k;
 add(L"\r\n[");add(branch);add(L"]\r\n");
 LONG rc=RegOpenKeyExW(HKEY_LOCAL_MACHINE,branch,0,KEY_READ,&root);
 if(rc){add(rc==ERROR_FILE_NOT_FOUND?L"absent\r\n":L"inaccessible\r\n");return;}
 for(DWORD i=0;i<512;i++){
  DWORD len=255;
  rc=RegEnumKeyExW(root,i,child,&len,0,0,0,0);
  if(rc==ERROR_NO_MORE_ITEMS)break;
  if(rc){add(L"enumeration incomplete\r\n");break;}
  child[255]=0;
  add(child);
  if(!RegOpenKeyExW(root,child,0,KEY_READ,&k)){
   if(active){value(k,L"Name");value(k,L"Key");}
   else{value(k,L"Dll");value(k,L"Prefix");}
   RegCloseKey(k);
  }
  add(L"\r\n");
  if(i==511)add(L"limite atteinte\r\n");
 }
 RegCloseKey(root);
}
static void files(const WCHAR *pattern){
 WIN32_FIND_DATAW f;
 HANDLE h=FindFirstFileW(pattern,&f);
 if(h==INVALID_HANDLE_VALUE)return;
 add(pattern);add(L"\r\n");
 do{add(f.cFileName);add(L"\r\n");}while(FindNextFileW(h,&f));
 FindClose(h);
}
#include "ix35_save.h"
void WINAPI DiagEntry(void){
 DWORD len=GetModuleFileNameW(0,path,MAX_PATH);
 if(len<7||len>=MAX_PATH||path[0]!='\\'||(path[1]|32)!='t'||(path[2]|32)!='e'||
    (path[3]|32)!='m'||(path[4]|32)!='p'||path[5]!='\\'){
  MessageBoxW(0,L"Copiez IX35USB2.exe dans My Device > Temp.\r\nLancez la copie depuis Temp.",title,0);
  ExitProcess(0);return;
 }
 if(MessageBoxW(0,L"1. Retirez la cle USB. Laissez le port vide.\r\nAttendez 10 secondes puis appuyez sur OK.",title,1)!=1){ExitProcess(0);return;}
 add(L"\uFEFFIX35 USB V2\r\nPORT VIDE\r\n");
 inventory(L"Drivers\\Active",TRUE);
 inventory(L"Drivers\\BuiltIn",FALSE);
 inventory(L"Drivers\\USB\\FunctionDrivers",FALSE);
 inventory(L"Drivers\\USB\\ClientDrivers",FALSE);
 files(L"\\Windows\\*usb*");
 files(L"\\Windows\\*ipod*");
 files(L"\\Windows\\*ncm*");
 files(L"\\Storage Card\\System\\*ipod*");
 if(MessageBoxW(0,L"2. Branchez l'iPhone deverrouille.\r\nAttendez 15 secondes puis appuyez sur OK.",title,1)!=1){ExitProcess(0);return;}
 add(L"\r\nIPHONE\r\n");
 inventory(L"Drivers\\Active",TRUE);
 if(used==65535){MessageBoxW(0,L"Inventaire trop long, resultat incomplet.",title,0);ExitProcess(1);return;}
 MessageBoxW(0,L"3. Debranchez l'iPhone et remettez la cle USB.\r\nAttendez 10 secondes puis appuyez sur OK.",title,0);
 while(!save_usb_report(L"IX35USB2.exe",L"USB-report-00.txt")){
  if(MessageBoxW(0,L"Ecriture impossible. Verifiez la cle.\r\nOK pour reessayer ou Annuler pour quitter.",title,1)!=1){ExitProcess(1);return;}
 }
 MessageBoxW(0,path,L"Rapport enregistre",0);
 ExitProcess(0);
}
