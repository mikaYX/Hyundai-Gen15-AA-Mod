/* Only expose fields corroborated by GetIfEntry, never adapter names or addresses.
 * The CE implementation observed in V6 leaves the caller's capacity in size. */
typedef DWORD (*EntryFn7)(void *);
static EntryFn7 get_entry7;
static DWORD entry7[512];
DWORD GetDevicePower(const WCHAR*,DWORD,DWORD*);

static void status7(Sample *s){
 static const WCHAR *const devices[]={L"UWD1:",L"IPD1:"};
 for(DWORD j=0;j<2;j++){
  s->power[j]=SKIPPED;
  s->power_rc[j]=GetDevicePower(devices[j],1,&s->power[j]);
  if(s->power_rc[j]||s->power[j]>4)s->power[j]=SKIPPED;
 }
 s->entry_rc=SKIPPED;s->verified=0;
 if(s->local)return;
 if(!get_entry7){s->entry_rc=127;s->rows=0;return;}
 if(!s->neterr&&s->count!=s->rows){s->local=6;s->rows=0;return;}
 for(DWORD i=0;i<s->rows&&i<8;i++){
  const DWORD *r=table+1+215*i;
  if(!r[128]||!r[129]||r[129]>65535||r[132]>8||r[135]>3||r[136]>5){
   s->local=7;s->rows=0;return;
  }
  for(DWORD j=0;j<COUNT(entry7);j++)entry7[j]=0;
  entry7[128]=r[128];
  s->entry_rc=get_entry7(entry7);
  if(s->entry_rc){s->rows=0;return;}
  if(entry7[128]!=r[128]||entry7[129]!=r[129]||entry7[130]!=r[130]||
     entry7[135]!=r[135]||entry7[136]!=r[136]){
   s->local=8;s->rows=0;return;
  }
  s->verified++;
 }
}

/* Restrict registry queries to named ports and storage devices. */
static void ports7(void){
 HKEY root;
 LONG err=RegOpenKeyExW(HKEY_LOCAL_MACHINE,L"Drivers\\Active",0,KEY_READ,&root);
 field(L"\r\nports_rc=",err);
 if(err)return;
 static const WCHAR *const labels[]={L"Port",L"PortNumber",L"HubPort",L"RootPort",
  L"USBPort",L"BusNumber",L"InterfaceType",L"OTG",L"DualRole",L"RoleSwitch"};
 for(DWORD i=0;i<128;i++){
  WCHAR key[128],name[16];
  DWORD len=COUNT(key);
  LONG rc=RegEnumKeyExW(root,i,key,&len,0,0,0,0);
  if(rc==ERROR_NO_MORE_ITEMS)break;
  if(rc||len>=COUNT(key)){field(L" enum_error=",rc);break;}
  key[len]=0;
  HKEY k;
  if(RegOpenKeyExW(root,key,0,KEY_READ,&k))continue;
  DWORD t=0,n=sizeof(name);
  if(!RegQueryValueExW(k,L"Name",0,&t,(BYTE*)name,&n)&&t==REG_SZ&&n>=10&&n<=sizeof(name)
    &&name[3]>='0'&&name[3]<='9'&&name[4]==':'){
   const WCHAR *tag=0;
   if(name[0]=='U'&&name[1]=='W'&&name[2]=='D')tag=L"UWD";
   if(name[0]=='I'&&name[1]=='P'&&name[2]=='D'&&name[3]=='1')tag=L"IPD";
   if(name[0]=='D'&&name[1]=='S'&&name[2]=='K')tag=L"DSK";
   if(tag){
    add(L"\r\nport_device=");add(tag);num(name[3]-'0');
    for(DWORD j=0;j<COUNT(labels);j++){
     DWORD val=0; n=4;t=0;
     if(!RegQueryValueExW(k,labels[j],0,&t,(BYTE*)&val,&n)&&n==4&&t==REG_DWORD){
      add(L" ");add(labels[j]);field(L"=",val);
     }
    }
   }
  }
  RegCloseKey(k);
 }
 RegCloseKey(root);
}
static void status_report7(const Sample *s){
 field(L" entry_rc=",s->entry_rc);field(L" verified=",s->verified);
 field(L" uwd_rc=",s->power_rc[0]);field(L" uwd_dx=",s->power[0]);
 field(L" ipd_rc=",s->power_rc[1]);field(L" ipd_dx=",s->power[1]);
}
