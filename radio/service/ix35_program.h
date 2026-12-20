/* Bounded linear diagnostic programs. No host paths, branches or file writes.
 * 48 bytes: IX3P, nonce, count, 32 opcodes (zero padded), IEEE CRC32.
 * Result: echo, four LE words per instruction, CRC32 over echo+words. */
static const WCHAR *const files3[]={
 L"\\Windows\\IPOD.dll",L"\\Windows\\USBware.dll",L"\\Windows\\serialusbfn.dll",
 L"\\Windows\\usbmsfn.dll",L"\\Storage Card\\Hyundai147\\DecodeFilter.dll",
 L"\\Storage Card\\Hyundai147\\VideoRenderer.dll"
};
static const WCHAR *const keys3[]={
 L"Drivers\\BuiltIn\\UWD",L"Drivers\\BuiltIn\\IPOD",L"Drivers\\BuiltIn\\OTG",
 L"Drivers\\BuiltIn\\USBFN",L"Drivers\\USB\\FunctionDrivers"
};
static void inventory3(DWORD op,BYTE *out){
 DWORD rc=0,a=0,b=0,c=0;
 if(op<=10){
  const WCHAR *path=files3[op-5];
  b=GetFileAttributesW(path);
  HANDLE f=CreateFileW(path,GENERIC_READ,FILE_SHARE_READ,0,OPEN_EXISTING,0,0);
  if(f==INVALID_HANDLE_VALUE)rc=GetLastError();
  else{
   a=GetFileSize(f,0);
   if(a==0xffffffffUL)rc=GetLastError();
   CloseHandle(f);
  }
 }else{
  HKEY k;
  rc=RegOpenKeyExW(HKEY_LOCAL_MACHINE,keys3[op-11],0,KEY_READ,&k);
  if(!rc){
   static const WCHAR *const names[]={L"Index",L"OTG",L"DualRole",L"RoleSwitch",L"DefaultClientDriver"};
   for(DWORD j=0;j<COUNT(names);j++){
    DWORD data[64],len=sizeof(data),type=0;
    if(RegQueryValueExW(k,names[j],0,&type,(BYTE*)data,&len))continue;
    if(j==0&&(type!=REG_DWORD||len!=4))continue;
    a|=1UL<<j;
    if(type==REG_DWORD&&len==4){
     if(j==0)c=data[0];
     if(data[0])b|=1UL<<j;
    }
   }
   RegCloseKey(k);
  }
 }
 hl_p32(out,rc);hl_p32(out+4,a);hl_p32(out+8,b);hl_p32(out+12,c);
}
#ifdef IX35_V4
#include "ix35_caps.h"
#define IX_VERSION 4
#define IX_LIMIT 26
#define IX_MAGIC 0x50345849UL
#else
#define IX_VERSION 3
#define IX_LIMIT 16
#define IX_MAGIC 0x50335849UL
#endif
static BOOL run_program(const BYTE *p){
 static BYTE result[48+32*16+4];
 DWORD n=hl_g32(p+8);
 if(hl_g32(p)!=IX_MAGIC||!n||n>32||hl_crc(p,44)!=hl_g32(p+44))return FALSE;
 for(DWORD i=0;i<32;i++){
  BYTE op=p[12+i];
  if(i<n?(!op||op>IX_LIMIT):op!=0)return FALSE;
 }
 memcpy(result,p,48);
 for(DWORD i=0;i<n;i++){
  DWORD op=p[12+i];BYTE *out=result+48+16*i;
  if(op<=4){
   BYTE req[12],reply[28];
   hl_p32(req,0x35335849UL);hl_p32(req+4,i);hl_p32(req+8,op);
   if(!answer(req,reply))return FALSE;
   memcpy(out,reply+12,16);
   if(op==1)hl_p32(out,IX_VERSION);
#ifdef IX35_V4
  }else if(op>16){
   if(!caps4(op,out))return FALSE;
#endif
  }else if(op==16){
   DWORD t=GetTickCount();
   while(GetTickCount()-t<250){
    if(hl_pump()==0xffffffffUL||hl_detached||!hl_up)return FALSE;
    Sleep(5);
   }
   hl_p32(out,GetTickCount()-t);hl_p32(out+4,0);hl_p32(out+8,0);hl_p32(out+12,0);
  }else inventory3(op,out);
 }
 DWORD len=48+16*n;
 hl_p32(result+len,hl_crc(result,len));
 return hl_tx(result,len+4);
}
