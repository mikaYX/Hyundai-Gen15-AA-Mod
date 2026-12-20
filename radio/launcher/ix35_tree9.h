/* Windows CE DEVMGR_DEVICE_INFORMATION. Search only, never open a port.
 * Handles live within a single snapshot. Only numeric categories are saved. */
typedef struct {
 DWORD size; HANDLE self,parent;
 WCHAR legacy[6],key[MAX_PATH],device[MAX_PATH],bus[MAX_PATH];
} Device9;
_Static_assert(sizeof(Device9)==1584,"CE device information layout");
HANDLE FindFirstDevice(DWORD,const WCHAR*,Device9*);
BOOL FindNextDevice(HANDLE,Device9*);
typedef struct {
 HANDLE self,parent;
 DWORD categories,bus_categories,port,conflict;
} Node9;
static Device9 info9;
static Node9 nodes9[128];
static DWORD count9;
static const WCHAR *const tags9[]={L"UWD",L"IPD1",L"IPOD",L"USB",L"DSK",L"STORAGE",
 L"EHCI",L"OHCI",L"OTG",L"UDC",L"HUB",L"NCM",L"RNDIS",L"SDCARD",L"MMC",L"HOST"};
static BOOL begins9(const WCHAR *s,const WCHAR *tag){
 while(*tag){
  WCHAR ch=*s++;
  if(ch>='a'&&ch<='z')ch-=32;
  if(ch!=*tag++)return FALSE;
 }
 return TRUE;
}
static DWORD mark9(Node9 *node,const WCHAR *s){
 const WCHAR *start=s;
 DWORD mask=0;
 for(;*s;s++){
  for(DWORD j=0;j<COUNT(tags9);j++)if(begins9(s,tags9[j]))mask|=1UL<<j;
  if(!begins9(s,L"PORT"))continue;
  if(s>start&&(s[-1]=='p'||s[-1]=='P'))continue; /* e.g. Support2 */
  const WCHAR *p=s+4;
  while(*p==' '||*p=='_'||*p=='-'||*p=='='||*p=='#')p++;
  if(*p<'0'||*p>'9')continue;
  DWORD v=*p++-'0';
  if(*p>='0'&&*p<='9')v=10*v+(*p++-'0');
  if(v>31||(*p&&*p!='\\'&&*p!=':'&&*p!='_'&&*p!=' '&&*p!='#'&&*p!='-'))continue;
  if(node->port&&node->port!=v+1)node->conflict=1;
  node->port=v+1;
 }
 return mask;
}
static DWORD lookup9(HANDLE self){
 if(valid(self))for(DWORD i=0;i<count9;i++)if(nodes9[i].self==self)return i;
 return count9;
}
static void collect9(DWORD kind,const WCHAR *pattern){
 info9.size=sizeof(info9);
 HANDLE h=FindFirstDevice(kind,pattern,&info9);
 field(L" search=",kind);add(*pattern?L":wild":L":empty");
 if(!valid(h)){DWORD e=GetLastError();field(L" error=",e);return;}
 DWORD seen=0;
 for(;seen<128;){
  if(info9.size!=sizeof(info9)){field(L" unexpected_size=",info9.size);break;}
  seen++;
  info9.legacy[5]=0;info9.key[259]=info9.device[259]=info9.bus[259]=0;
  DWORD at=lookup9(info9.self);
  if(at==COUNT(nodes9)){add(L" node_limit");break;}
  if(at==count9){
   Node9 *n=&nodes9[count9++];
   n->self=info9.self;n->parent=info9.parent;n->port=n->conflict=0;
   n->bus_categories=mark9(n,info9.bus);
   n->categories=n->bus_categories;
   n->categories|=mark9(n,info9.device);
   n->categories|=mark9(n,info9.key);
   n->categories|=mark9(n,info9.legacy);
  }
  info9.size=sizeof(info9);
  if(!FindNextDevice(h,&info9)){
   DWORD rc=GetLastError();
   if(rc&&rc!=ERROR_NO_MORE_ITEMS&&rc!=ERROR_NO_MORE_FILES)field(L" end_rc=",rc);
   break;
  }
 }
 FindClose(h);field(L" seen=",seen);
 if(seen==128)add(L" search_limit");
}
static void tags_out9(DWORD mask){
 if(!mask)add(L"other");
 for(DWORD i=0;i<COUNT(tags9);i++)if(mask&(1UL<<i)){add(tags9[i]);add(L",");}
}
static void tree9(const WCHAR *phase_name){
 stamp();add(L" tree=");add(phase_name);count9=0;
 collect9(1,L"*");collect9(1,L"");collect9(0,L"*");collect9(2,L"*");
 field(L" nodes=",count9);
 for(DWORD i=0;i<count9;i++){
  if(!nodes9[i].categories&&!nodes9[i].port)continue;
  field(L"\r\nnode=",i);add(L" tags=");tags_out9(nodes9[i].categories);
  add(L" bus_tags=");tags_out9(nodes9[i].bus_categories);
  DWORD j=i;
  for(DWORD depth=0;depth<5;depth++){
   Node9 *n=&nodes9[j];
   if(n->conflict)add(L" ambiguous_port");
   else if(n->port)field(L" port_hint=",n->port-1);
   if(!valid(n->parent)){add(L" no_parent");break;}
   j=lookup9(n->parent);
   if(j==count9){add(L" unknown_parent");break;}
   if(j==i){add(L" cycle");break;}
   field(L" parent=",j);add(L"/");tags_out9(nodes9[j].categories);
  }
 }
 count9=0;
}
