/* CE/MIPS, passive inventory. Report only known names and feature counters. */
#define IX35_V4
#include "ix35_scan.h"

static void live_file(const WCHAR *path,const char *label){
 put(label);
 HANDLE f=CreateFileW(path,GENERIC_READ,FILE_SHARE_READ,0,OPEN_EXISTING,0,0);
 if(f==INVALID_HANDLE_VALUE){
  DWORD err=GetLastError();
  put(" open-error=");num(err);put("\r\n");return;
 }
 DWORD size=GetFileSize(f,0),got=0;
 put(" size=");num(size);
 BYTE *data=size&&size<=0x200000?LocalAlloc(0,size):0;
 BOOL ok=data&&ReadFile(f,data,size,&got,0)&&got==size;
 if(ok)scan(data,size);
 if(data)LocalFree(data);
 CloseHandle(f);
 finish_scan(ok);
}

static void live(void){
 put("USB4 - installed files\r\n");
 live_file(L"\\Windows\\IPOD.dll","IPOD.dll");
 live_file(L"\\Windows\\USBware.dll","USBware.dll");
 live_file(L"\\Windows\\serialusbfn.dll","serialusbfn.dll");
 live_file(L"\\Windows\\usbmsfn.dll","usbmsfn.dll");
 live_file(L"\\Storage Card\\Hyundai147\\DecodeFilter.dll","DecodeFilter.dll");
 live_file(L"\\Storage Card\\Hyundai147\\VideoRenderer.dll","VideoRenderer.dll");
 static const WCHAR *const keys[]={L"Drivers\\BuiltIn\\UWD",L"Drivers\\BuiltIn\\IPOD",
  L"Drivers\\USB\\FunctionDrivers",L"Drivers\\BuiltIn\\OTG",L"Drivers\\BuiltIn\\USBFN"};
 static const char *const labels[]={"UWD","IPOD","FunctionDrivers","OTG","USBFN"};
 static const WCHAR *const fields[]={L"Index",L"Port",L"PortNumber",L"InterfaceType",
  L"BusNumber",L"OTG",L"DualRole",L"RoleSwitch",L"DefaultClientDriver"};
 static const char *const tags[]={"Index","Port","PortNumber","InterfaceType","BusNumber",
  "OTG","DualRole","RoleSwitch","DefaultClientDriver"};
 put("Registry (selected fields only)\r\n");
 for(DWORD i=0;i<COUNT(keys);i++){
  HKEY k;
  put(labels[i]);
  LONG err=RegOpenKeyExW(HKEY_LOCAL_MACHINE,keys[i],0,KEY_READ,&k);
  if(err){put(" open-error=");num(err);put("\r\n");continue;}
  put(" present");
  for(DWORD j=0;j<COUNT(fields);j++){
   DWORD type=0,buf[64],len=sizeof(buf);
   if(RegQueryValueExW(k,fields[j],0,&type,(BYTE*)buf,&len))continue;
   put(" ");put(tags[j]);put("=");
   if(type==REG_DWORD&&len==4)num(buf[0]);
   else if(type==REG_SZ&&len<=sizeof(buf)&&j==COUNT(fields)-1){
    for(DWORD n=0;n+1<len;n+=2){
     DWORD ch=g16((BYTE*)buf+n);if(!ch)break;
     char token[2]={(ch>=32&&ch<127)?(char)ch:'?',0};put(token);
    }
   }else put("other");
  }
  RegCloseKey(k);put("\r\n");
 }
}

static void file_entry(DWORD entry){
 DWORD size=rom_u32(entry+12),stored=rom_u32(entry+16),addr=rom_u32(entry+24);
 put(" size=");num(size);put(" stored=");num(stored);
 if(rom_bad||!size||size>0x200000||stored>size||!stored){finish_scan(FALSE);return;}
 BYTE *buf=LocalAlloc(0x40,size);
 if(!buf){finish_scan(FALSE);return;}
 if(stored==size)rom_rd(addr,buf,size);
 else{
  BYTE prefix[3]={0};
  rom_rd(addr,prefix,3);
  if(!rom_bad&&stored>=6&&g24(prefix)==size)rom_unpack(addr,stored,buf,size);
  else rom_bad=TRUE;
 }
 if(!rom_bad)scan(buf,size);
 LocalFree(buf);finish_scan(!rom_bad);
}

static void inventory(void){
#ifdef IX35_V8
 static const char *const names[]={"nk.exe","oal.exe","oal.dll","device.exe","platform.dll",
  "default.hv","boot.hv","default.fdf","initobj.dat","config.bib","platform.reg","project.reg",
  "ipod.dll","usbware.dll","drvmgr.dll","ioe.dll","micom.dll","bsp.dll","oem.dll",
  "system.ini","version.txt","model.ini","hwinfo.dll","usbfnpdd.dll"};
#elif defined(IX35_V6)
 static const char *const names[]={"ipod.dll","usbware.dll","usbfn.dll","usbfnmdd.dll","usbfnpdd.dll",
  "usbd.dll","otg.dll","usbhost.dll","ncm.dll","usb8023.dll","rndisfn.dll","iap2.dll",
  "usbmsfn.dll","serialusbfn.dll","usbnet.dll","usbotg.dll","iphlpapi.dll"};
#else
 static const char *const names[]={"ipod.dll","usbware.dll","usbfn.dll","ncm.dll","usb8023.dll",
  "usbmsfn.dll","serialusbfn.dll","decodefilter.dll","videorenderer.dll","otg.dll",
  "usbd.dll","rndisfn.dll","usbhost.dll","usbfndrv.dll","ipod.exe","iap2.dll","usbfnmdd.dll"};
#endif
 DWORD base=0xffffffffUL;
 for(DWORD i=0;i<rom_n;i++)if(rom_rec[i].addr<base)base=rom_rec[i].addr;
 if(!rom_n||rom_u32(base+64)!=0x43454345UL){put("Invalid ROM\r\n");return;}
 DWORD hdr=rom_u32(base+68),mods=rom_u32(hdr+16),files=rom_u32(hdr+48);
 put("NK modules=");num(mods);put(" files=");num(files);put("\r\n");
 if(rom_bad||!mods||mods>2000||files>8192){put("Invalid counts\r\n");return;}
 for(DWORD kind=0;kind<2;kind++){
  DWORD start=hdr+84+(kind?32*mods:0),count=kind?files:mods,stride=kind?28:32;
  DWORD checks=0,errors=0;
  put(kind?"FILES\r\n":"MODULES\r\n");
  for(DWORD i=0;i<count;i++){
   rom_bad=FALSE;
   DWORD entry=start+stride*i,addr=rom_u32(entry+(kind?20:16));
   BYTE first=0;
   rom_rd(addr,&first,1);
   if(rom_bad){errors++;continue;}
   for(DWORD j=0;j<COUNT(names);j++){
    if(lower(first)!=names[j][0]||!same_name(addr,names[j]))continue;
    put(names[j]);checks++;
    if(kind)file_entry(entry);else module(entry);
    break;
   }
   if(rom_bad)errors++;
  }
  put("matches=");num(checks);put(" errors=");num(errors);put("\r\n");
 }
}
#ifndef IX35_V6
void WINAPI DiagEntry(void){
 static WCHAR path[MAX_PATH];
 DWORD n=GetModuleFileNameW(0,path,MAX_PATH);
 if(n>=MAX_PATH)n=0;
 while(n&&path[n-1]!='\\')n--;
 if(!n||n+24>=MAX_PATH){ExitProcess(1);return;}
 const WCHAR *suffix=L"USB4-report-00.txt";
 while(*suffix)path[n++]=*suffix++;
 path[n]=0;
 HANDLE out=INVALID_HANDLE_VALUE;
 for(int i=0;i<100;i++){
  path[n-6]='0'+i/10;path[n-5]='0'+i%10;
  out=CreateFileW(path,GENERIC_WRITE,0,0,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,0);
  if(out!=INVALID_HANDLE_VALUE)break;
  DWORD err=GetLastError();if(err!=80&&err!=183)break;
 }
 if(out==INVALID_HANDLE_VALUE){MessageBoxW(0,L"Ecriture impossible",L"ix35 USB V4",0);ExitProcess(1);return;}
 live();
 DWORD b=0;
 for(DWORD i=0;i<32;i++){lz_extra[i]=(BYTE)b;lz_base[i]=i?lz_base[i-1]+(1UL<<lz_extra[i-1]):0;if(i>1&&(i&1))b++;}
 if(rom_open(L"\\Storage Card\\NK_ActiveSync\\NK.bin")){inventory();CloseHandle(rom_f);}
 else put("NK unavailable\r\n");
 if(pos>=sizeof(report)-32){pos=sizeof(report)-32;put("TRUNCATED\r\n");}
 put("END USB4\r\n");
 DWORD bytes=0;
 BOOL ok=WriteFile(out,report,pos,&bytes,0)&&bytes==pos&&FlushFileBuffers(out);
 CloseHandle(out);
 MessageBoxW(0,ok?path:L"Echec de l'ecriture",L"ix35 USB V4",0);
 ExitProcess(!ok);
}
#endif
