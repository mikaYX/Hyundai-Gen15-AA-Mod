/* Passive queries only. Do not send names, handles or USB payloads to the PC. */
DWORD waveOutGetNumDevs(void);
DWORD waveInGetNumDevs(void);
DWORD waveOutGetDevCaps(DWORD,void*,DWORD);
DWORD waveInGetDevCaps(DWORD,void*,DWORD);
typedef struct {
 WORD manufacturer,product;
 DWORD version;
 WCHAR name[32];
 DWORD formats;
 WORD channels,reserved;
 DWORD support;
} IX_WAVE_CAPS;
_Static_assert(sizeof(IX_WAVE_CAPS)==84,"wave ABI");

static const WCHAR *const classes4[]={
 L"Mass_Storage_Class",L"Serial_Class",L"USBSER_Class",L"RNDIS_Class",
 L"Ethernet_Class",L"NCM_Class",L"CDC_NCM",L"CDC_ECM",L"CompositeFn"
};
static const WCHAR *const active4[]={
 L"Drivers\\BuiltIn\\UWD",L"Drivers\\BuiltIn\\IPOD",L"Drivers\\BuiltIn\\OTG",
 L"Drivers\\BuiltIn\\USBFN",L"Drivers\\BuiltIn\\WaveDev",L"Drivers\\BuiltIn\\WaveDev2",
 L"Drivers\\BuiltIn\\MALI",L"Drivers\\BuiltIn\\NDIS",L"Drivers\\BuiltIn\\MPE"
};
static DWORD mask4(const WCHAR *s,const WCHAR *const *names,DWORD count){
 if(*s==L'\\')s++;
 for(DWORD j=0;j<count;j++)if(same(s,names[j]))return 1UL<<j;
 return 0;
}
static DWORD string4(HKEY k,const WCHAR *name,WCHAR *buf,DWORD bytes){
 DWORD type=0,n=bytes;
 DWORD rc=RegQueryValueExW(k,name,0,&type,(BYTE*)buf,&n);
 if(rc)return rc;
 if(type!=REG_SZ||n<2||n>bytes||(n&1)||buf[n/2-1])return 13;
 return 0;
}
static void registry4(DWORD op,DWORD *v){
 static const WCHAR *const roots[]={L"Drivers\\USB\\FunctionDrivers",L"Drivers\\USB\\ClientDrivers",L"Drivers\\Active"};
 HKEY root;
 v[0]=RegOpenKeyExW(HKEY_LOCAL_MACHINE,roots[op-17],0,KEY_READ,&root);
 if(v[0])return;
 WCHAR name[128],value[128];
 for(DWORD i=0;i<128;i++){
  DWORD len=COUNT(name);
  LONG rc=RegEnumKeyExW(root,i,name,&len,0,0,0,0);
  if(rc==ERROR_NO_MORE_ITEMS)break;
  if(rc||len>=COUNT(name)){v[0]=rc?rc:234;break;}
  name[len]=0;v[1]++;
  if(op==19){
   HKEY k;
   if(RegOpenKeyExW(root,name,0,KEY_READ,&k)){v[3]++;continue;}
   if(string4(k,L"Key",value,sizeof(value)))v[3]++;
   else v[2]|=mask4(value,active4,COUNT(active4));
   RegCloseKey(k);
  }else v[2]|=mask4(name,classes4,COUNT(classes4));
 }
 if(v[1]==128)v[0]=234;
 if(op==17){
  DWORD rc=string4(root,L"DefaultClientDriver",value,sizeof(value));
  v[3]=rc?0xffffffffUL:mask4(value,classes4,COUNT(classes4));
 }
 RegCloseKey(root);
}
static BOOL caps4(DWORD op,BYTE *out){
 DWORD v[4];v[0]=v[1]=v[2]=v[3]=0;
 if(op<=19)registry4(op,v);
 else if(op==20){
  if(!car_fetch(CAP_INFO)||packet.acc.state!=ACC_BOUND)return FALSE;
  const CAP_ACC_REPORT *r=&packet.acc;
  v[0]=aoa_version;
  v[1]=r->ifdesc[5]|((DWORD)r->ifdesc[6]<<8)|((DWORD)r->ifdesc[7]<<16);
  for(DWORD i=0;i<2;i++){
   const BYTE *e=r->epdesc+8*i;
   if(e[0]==7&&e[1]==5)v[(e[2]&128)?2:3]=e[2]|((DWORD)(e[3]&3)<<8);
  }
 }else if(op==21){
  HDC dc=GetDC(0);
  if(dc){
   v[0]=GetDeviceCaps(dc,8);v[1]=GetDeviceCaps(dc,10);
   v[2]=GetDeviceCaps(dc,12);v[3]=GetDeviceCaps(dc,14);
   ReleaseDC(0,dc);
  }
 }else if(op==22){
  v[0]=waveOutGetNumDevs();v[1]=waveInGetNumDevs();
 }else{
  IX_WAVE_CAPS caps;
  caps.formats=caps.channels=caps.support=0;
  DWORD id=(op-23)&1;
  BOOL input=op>=25;
  DWORD count=input?waveInGetNumDevs():waveOutGetNumDevs();
  if(id>=count)v[0]=0xffffffffUL;
  else{
   v[0]=input?waveInGetDevCaps(id,&caps,80):waveOutGetDevCaps(id,&caps,sizeof(caps));
   if(!v[0]){v[1]=caps.formats;v[2]=caps.channels;if(!input)v[3]=caps.support;}
  }
 }
 for(DWORD j=0;j<4;j++)hl_p32(out+j*4,v[j]);
 return TRUE;
}
