/* Passive feature inventory. Only fixed labels and match counts leave the unit. */
#include "ix35_scan.h"
static void lisa(void){
 put("Lisa.exe");
 HANDLE f=CreateFileW(L"\\Storage Card\\System\\Lisa.exe",GENERIC_READ,FILE_SHARE_READ,0,OPEN_EXISTING,0,0);
 if(f==INVALID_HANDLE_VALUE){finish_scan(FALSE);return;}
 DWORD n=GetFileSize(f,0),got=0;
 BYTE *buf=n==723456?LocalAlloc(0,n):0;
 BOOL ok=buf&&ReadFile(f,buf,n,&got,0)&&got==n;
 if(ok){DWORD hash=0;for(DWORD i=0;i<n;i+=4)hash=((hash<<5)|(hash>>27))^g32(buf+i);
  ok=hash==0x915d6db1UL;if(ok)scan(buf,n);}
 if(buf)LocalFree(buf);
 CloseHandle(f);finish_scan(ok);
}
static void inventory(void){
 const char *names[]={"ipod.dll","usbware.dll","usbfn.dll","ncm.dll","usb8023.dll","decodefilter.dll"};
 DWORD base=0xffffffffUL;
 for(DWORD i=0;i<rom_n;i++)if(rom_rec[i].addr<base)base=rom_rec[i].addr;
 if(!rom_n||rom_u32(base+64)!=0x43454345UL){put("Invalid ROM\r\n");return;}
 DWORD hdr=rom_u32(base+68),count=rom_u32(hdr+16);
 if(rom_bad||!count||count>2000){put("Invalid table\r\n");return;}
 DWORD entries[COUNT(names)]={0};
 for(DWORD i=0;i<count&&!rom_bad;i++){
  DWORD entry=hdr+84+32*i,addr=rom_u32(entry+16);
  for(DWORD j=0;j<COUNT(names);j++)if(same_name(addr,names[j]))entries[j]=entry;
 }
 if(rom_bad){put("Incomplete table\r\n");return;}
 put("NK modules=");num(count);put("\r\n");
 for(DWORD j=0;j<COUNT(names);j++){
  put(names[j]);rom_bad=FALSE;
  if(entries[j])module(entries[j]);else put(" not in table\r\n");
 }
}
void WINAPI DiagEntry(void){
 static WCHAR path[MAX_PATH];
 DWORD n=GetModuleFileNameW(0,path,MAX_PATH);
 if(n>=MAX_PATH)n=0;
 while(n&&path[n-1]!='\\')n--;
 if(!n||n+24>=MAX_PATH){ExitProcess(1);return;}
 const WCHAR *suffix=L"USB3-report-00.txt";
 while(*suffix)path[n++]=*suffix++;
 path[n]=0;
 HANDLE out=INVALID_HANDLE_VALUE;
 for(int i=0;i<100;i++){
  path[n-6]='0'+i/10;path[n-5]='0'+i%10;
  out=CreateFileW(path,GENERIC_WRITE,0,0,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,0);
  if(out!=INVALID_HANDLE_VALUE)break;
  DWORD err=GetLastError();if(err!=80&&err!=183)break;
 }
 if(out==INVALID_HANDLE_VALUE){MessageBoxW(0,L"Ecriture impossible",L"ix35 USB V3",0);ExitProcess(1);return;}
 lisa();
 DWORD b=0;
 for(DWORD i=0;i<32;i++){lz_extra[i]=(BYTE)b;lz_base[i]=i?lz_base[i-1]+(1UL<<lz_extra[i-1]):0;if(i>1&&(i&1))b++;}
 if(rom_open(L"\\Storage Card\\NK_ActiveSync\\NK.bin")){inventory();CloseHandle(rom_f);}
 else put("NK unavailable\r\n");
 DWORD bytes=0;
 BOOL ok=WriteFile(out,report,pos,&bytes,0)&&bytes==pos&&FlushFileBuffers(out);
 CloseHandle(out);
 MessageBoxW(0,ok?path:L"Echec de l'ecriture",L"ix35 USB V3",0);
 ExitProcess(!ok);
}
