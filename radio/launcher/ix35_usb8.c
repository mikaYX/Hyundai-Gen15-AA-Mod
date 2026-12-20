/* Run from the USB stick. Read model hints from CE, then installed software.
 * Reuse the read-only CE image parser; no driver activation or role change. */
#define IX35_V8
#define IX35_V6
#include "ix35_usb4.c"
BOOL SystemParametersInfoW(UINT,UINT,void*,UINT);
static WCHAR value8[512],path8[MAX_PATH];
static const WCHAR title8[]=L"ix35 - Identification V8";
typedef struct {const WCHAR *name;const char *label;} Label8;
#define ITEM8(s) {L##s,s}

static void platform8(void){
 put("[CE platform]\r\n");
 for(DWORD id=257;id<=258;id++){
  put(id==257?"PlatformType":"OEMInfo");
  for(DWORD i=0;i<COUNT(value8);i++)value8[i]=0;
  if(SystemParametersInfoW(id,COUNT(value8)-1,value8,0)){
   scan((BYTE*)value8,sizeof(value8));finish_scan(TRUE);
  }else{DWORD rc=GetLastError();put(" error=");num(rc);put("\r\n");}
 }
}

static void registry8(void){
 static const Label8 roots[]={
  ITEM8("Ident"),ITEM8("System\\Platform"),ITEM8("System\\Versions"),
  ITEM8("Hardware\\Description\\System"),ITEM8("Platform"),ITEM8("OEM"),
  ITEM8("Software\\OEM"),ITEM8("Software\\LGE"),ITEM8("Software\\LG"),
  ITEM8("Software\\Hyundai"),ITEM8("Software\\LGE\\AVN"),ITEM8("Software\\AVN"),
  ITEM8("Drivers\\BuiltIn\\MGR"),ITEM8("Drivers\\BuiltIn\\IPOD"),ITEM8("Drivers\\BuiltIn\\UWD")
 };
 static const Label8 fields[]={
  ITEM8("Model"),ITEM8("ModelName"),ITEM8("ModelNo"),ITEM8("ModelNumber"),
  ITEM8("Product"),ITEM8("ProductName"),ITEM8("ProductModel"),ITEM8("PartNumber"),
  ITEM8("PartNo"),ITEM8("Platform"),ITEM8("PlatformType"),ITEM8("OEMInfo"),
  ITEM8("BoardName"),ITEM8("BoardType"),ITEM8("HardwareVersion"),ITEM8("HWVersion"),
  ITEM8("CarModel"),ITEM8("VehicleModel"),ITEM8("ProjectName"),ITEM8("SystemModel")
 };
 put("[HKLM model fields]\r\n");
 for(DWORD i=0;i<COUNT(roots);i++){
  HKEY k;LONG rc=RegOpenKeyExW(HKEY_LOCAL_MACHINE,roots[i].name,0,KEY_READ,&k);
  put(roots[i].label);put(" rc=");num(rc);put("\r\n");
  if(rc)continue;
  for(DWORD j=0;j<COUNT(fields);j++){
   DWORD type=0,n=sizeof(value8);
   rc=RegQueryValueExW(k,fields[j].name,0,&type,(BYTE*)value8,&n);
   if(rc==ERROR_FILE_NOT_FOUND)continue;
   put("  ");put(fields[j].label);
   if(rc||n>sizeof(value8)||(n&1)||(type!=REG_SZ&&type!=REG_MULTI_SZ)){
    put(" skipped rc=");num(rc);put(" type=");num(type);put("\r\n");continue;
   }
   scan((BYTE*)value8,n);finish_scan(TRUE);
  }
  RegCloseKey(k);
 }
}

static void firmware8(void){
 put("[Software hints only]\r\n");
 live_file(L"\\Storage Card\\System\\Lisa.exe","Lisa.exe");
 live_file(L"\\Storage Card\\System\\Mona.exe","Mona.exe");
 live_file(L"\\Storage Card\\System\\Snowball.exe","Snowball.exe");
 live_file(L"\\Windows\\IPOD.dll","IPOD.dll");
 live_file(L"\\Storage Card\\System\\Version.txt","Version.txt");
 live_file(L"\\Storage Card\\System\\Model.ini","Model.ini");
 live_file(L"\\Storage Card\\System\\System.ini","System.ini");
 live_file(L"\\Windows\\platform.reg","platform.reg");
 put("[NK_ActiveSync image hints only]\r\n");
 DWORD b=0;
 for(DWORD i=0;i<32;i++){
  lz_extra[i]=(BYTE)b;lz_base[i]=i?lz_base[i-1]+(1UL<<lz_extra[i-1]):0;
  if(i>1&&(i&1))b++;
 }
 if(rom_open(L"\\Storage Card\\NK_ActiveSync\\NK.bin")){
  inventory();CloseHandle(rom_f);
 }else put("NK unavailable\r\n");
}

static BOOL output8(void){
 DWORD n=GetModuleFileNameW(0,path8,MAX_PATH);
 if(!n||n>=MAX_PATH||path8[0]!='\\')return FALSE;
 DWORD root=1;
 while(root<n&&path8[root]!='\\')root++;
 const WCHAR *tail=L"\\IX35Diag\\IX35USB8.exe";
 DWORD i=0;
 while(root+i<n&&tail[i]&&path8[root+i]<128&&
       lower((BYTE)path8[root+i])==lower((BYTE)tail[i]))i++;
 if(root+i!=n||tail[i]||root+36>=MAX_PATH)return FALSE;
 const WCHAR *suffix=L"\\IX35Diag\\USB8-report-00.txt";
 n=root;while(*suffix)path8[n++]=*suffix++;path8[n]=0;
 for(DWORD j=0;j<100;j++){
  path8[n-6]='0'+j/10;path8[n-5]='0'+j%10;
  HANDLE out=CreateFileW(path8,GENERIC_WRITE,0,0,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,0);
  if(out==INVALID_HANDLE_VALUE){
   DWORD e=GetLastError();if(e==80||e==183)continue;
   return FALSE;
  }
  DWORD bytes=0;
  BOOL ok=WriteFile(out,report,pos,&bytes,0)&&bytes==pos&&FlushFileBuffers(out);
  CloseHandle(out);return ok;
 }
 return FALSE;
}
void WINAPI DiagEntry(void){
 if(MessageBoxW(0,L"Vehicule a l'arret. Laissez la cle branchee jusqu'au message final. Lancer l'identification ?",title8,1)!=1){
  ExitProcess(0);return;
 }
 put("IX35 USB8\r\n");platform8();registry8();firmware8();
 if(pos>=sizeof(report)-32){pos=sizeof(report)-32;put("TRUNCATED\r\n");}
 put("END USB8\r\n");
 BOOL ok=output8();
 MessageBoxW(0,ok?path8:L"Echec. Lancez IX35USB8.exe depuis IX35Diag sur la cle et verifiez l'espace libre.",
             ok?L"Rapport V8 enregistre":title8,0);
 ExitProcess(!ok);
}
