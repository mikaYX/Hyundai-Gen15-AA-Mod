/* Only aggregate IPv4 classifications are logged. No network traffic. */
static TableFn get_addresses;
static DWORD ipv4[1+6*64];
#define SKIPPED 0xffffffffUL
#ifdef IX35_V7
#include "ix35_status7.h"
#endif
static DWORD check_layout6(DWORD bytes,DWORD *rows){
 *rows=0;
 if(bytes<4||bytes>sizeof(table))return 3;
 *rows=table[0];
 if(*rows>32)return 4;
#ifdef IX35_V7
 if(bytes<4+860*(*rows))return 5;
#else
 if(bytes!=4+860*(*rows))return 5;
#endif
 return 0;
}
static void network6(Sample *s){
 s->ip_size=sizeof(ipv4);
 s->ip_rows=s->loopback=s->other=s->ip_valid=0;
 s->ip_rc=get_addresses?get_addresses(ipv4,&s->ip_size,FALSE):127;
 if(!s->ip_rc){
  s->ip_rows=ipv4[0];
  if(s->ip_rows<=64&&s->ip_size<=sizeof(ipv4)&&s->ip_size>=4+24*s->ip_rows){
   s->ip_valid=1;
   for(DWORD i=0;i<s->ip_rows;i++){
    DWORD addr=ipv4[1+6*i];
    if((addr&255)==127)s->loopback++;
    else if(addr)s->other++;
   }
  }
 }
 for(DWORD i=0;i<COUNT(ipv4);i++)ipv4[i]=0;
 s->needed=s->returned=s->unsorted_size=s->announced=s->local=0;
 s->tableerr=s->unsorted_rc=SKIPPED;
 s->sorted_layout=SKIPPED;s->sorted_rows=0;
 s->probe_rc=get_table?get_table(0,&s->needed,TRUE):127;
 if(!get_table){s->local=1;return;}
 if((!s->probe_rc||s->probe_rc==122)&&s->needed>=4&&s->needed<=sizeof(table)){
  s->returned=s->needed;
  s->tableerr=get_table(table,&s->returned,TRUE);
 }
 if(!s->tableerr)s->sorted_layout=check_layout6(s->returned,&s->sorted_rows);
 if(s->tableerr||s->sorted_layout){
  s->unsorted_size=sizeof(table);
  s->unsorted_rc=get_table(table,&s->unsorted_size,FALSE);
  if(s->unsorted_rc){s->local=2;return;}
  s->local=check_layout6(s->unsorted_size,&s->announced);
  if(s->local)return;
 }else s->announced=s->sorted_rows;
 s->rows=s->announced;
}
static void network_report6(const Sample *s){
 field(L" probe_rc=",s->probe_rc);field(L" needed=",s->needed);
 field(L" returned=",s->returned);field(L" announced=",s->announced);
 field(L" sorted_layout=",s->sorted_layout);field(L" sorted_rows=",s->sorted_rows);
 field(L" unsorted_rc=",s->unsorted_rc);field(L" unsorted_size=",s->unsorted_size);
 field(L" layout=",s->local);
 field(L" ipv4_rc=",s->ip_rc);field(L" ipv4_size=",s->ip_size);
 field(L" ipv4_rows=",s->ip_rows);field(L" ipv4_valid=",s->ip_valid);
 if(s->ip_valid){field(L" loopback=",s->loopback);field(L" other_ipv4=",s->other);}
}

static void driver_report6(void){
 static const WCHAR *const keys[]={L"Drivers\\BuiltIn\\UWD",L"Drivers\\BuiltIn\\IPOD",
  L"Drivers\\BuiltIn\\OTG",L"Drivers\\BuiltIn\\USBFN",L"Drivers\\BuiltIn\\USBOTG",
  L"Drivers\\BuiltIn\\EHCI",L"Drivers\\BuiltIn\\OHCI",L"Drivers\\BuiltIn\\UDC",
  L"Drivers\\USB\\FunctionDrivers"};
 static const WCHAR *const fields[]={L"Index",L"Port",L"PortNumber",L"OTG",L"DualRole",
  L"RoleSwitch",L"HostMode",L"DeviceMode",L"OTGPort",L"EnableOTG",L"USBMode",
  L"IsHost",L"EnableUsbFn",L"ControllerType",L"PortMask",L"BusNumber",L"InterfaceType"};
 add(L"Controller registry\r\n");
 for(DWORD i=0;i<COUNT(keys);i++){
  HKEY k;
  LONG rc=RegOpenKeyExW(HKEY_LOCAL_MACHINE,keys[i],0,KEY_READ,&k);
  add(keys[i]);field(L" rc=",rc);
  if(!rc){
   for(DWORD j=0;j<COUNT(fields);j++){
    DWORD v=0,t=0,n=4;
    if(RegQueryValueExW(k,fields[j],0,&t,(BYTE*)&v,&n)||n!=4||t!=REG_DWORD)continue;
    add(L" ");add(fields[j]);field(L"=",v);
   }
   RegCloseKey(k);
  }
  add(L"\r\n");
 }
 live_file(L"\\Windows\\IPOD.dll","Installed IPOD.dll");
 live_file(L"\\Windows\\USBware.dll","Installed USBware.dll");
 live_file(L"\\Storage Card\\System\\Lisa.exe","Installed Lisa.exe");
#ifdef IX35_V7
 live_file(L"\\Storage Card\\System\\Mona.exe","Installed Mona.exe");
 live_file(L"\\Storage Card\\System\\Snowball.exe","Installed Snowball.exe");
#endif
 DWORD b=0;
 for(DWORD i=0;i<32;i++){
  lz_extra[i]=(BYTE)b;lz_base[i]=i?lz_base[i-1]+(1UL<<lz_extra[i-1]):0;
  if(i>1&&(i&1))b++;
 }
 if(rom_open(L"\\Storage Card\\NK_ActiveSync\\NK.bin")){
  inventory();CloseHandle(rom_f);
 }else put("NK unavailable\r\n");
 for(DWORD i=0;i<pos&&used<65535;i++)logbuf[used++]=(BYTE)report[i];
 if(pos==sizeof(report))add(L"\r\nSCAN TRUNCATED\r\n");
}
