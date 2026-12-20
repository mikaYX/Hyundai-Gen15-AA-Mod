/* Standalone CE/MIPS observer. No USB ownership, payloads, names or addresses. */
#include "ui.h"
typedef struct {DWORD size,flags,limit,bytes,reader;} QueueOptions;
HANDLE CreateMsgQueue(const WCHAR*,QueueOptions*);
BOOL ReadMsgQueue(HANDLE,void*,DWORD,DWORD*,DWORD,DWORD*);
BOOL CloseMsgQueue(HANDLE);
HANDLE RequestDeviceNotifications(const void*,HANDLE,BOOL);
BOOL StopDeviceNotifications(HANDLE);
HANDLE CreateThread(void*,DWORD,DWORD (*)(void*),void*,DWORD,DWORD*);
void Sleep(DWORD);
typedef DWORD (*TableFn)(void*,DWORD*,BOOL);
typedef DWORD (*CountFn)(DWORD*);
static TableFn get_table;
static CountFn get_count;
static WCHAR logbuf[65536],path[MAX_PATH];
static DWORD used,start;
static HANDLE queue,subscription;
static volatile DWORD stop;
#if defined(IX35_CARLINK_USB)
static const WCHAR title[]=L"ix35 - Carlinkit USB";
#define EXE_NAME L"IX35CarlinkUSB.exe"
#define REPORT_NAME L"CarlinkUSB-report-00.txt"
#define VERSION L" Carlinkit"
#elif defined(IX35_V9)
static const WCHAR title[]=L"ix35 - Diagnostic USB V9";
#define EXE_NAME L"IX35USB9.exe"
#define REPORT_NAME L"USB9-report-00.txt"
#define VERSION L"9"
#elif defined(IX35_V7)
static const WCHAR title[]=L"ix35 - iPhone V7";
#define EXE_NAME L"IX35USB7.exe"
#define REPORT_NAME L"USB7-report-00.txt"
#define VERSION L"7"
#elif defined(IX35_V6)
static const WCHAR title[]=L"ix35 - iPhone V6";
#define EXE_NAME L"IX35USB6.exe"
#define REPORT_NAME L"USB6-report-00.txt"
#define VERSION L"6"
#else
static const WCHAR title[]=L"ix35 - iPhone V5";
#define EXE_NAME L"IX35USB5.exe"
#define REPORT_NAME L"USB5-report-00.txt"
#define VERSION L"5"
#endif
#include "ix35_save.h"

static void add(const WCHAR *s){
 while(*s&&used<65535)logbuf[used++]=*s++;
}
static void num(DWORD v){
 WCHAR buf[12];DWORD i=11;buf[i]=0;
 do{buf[--i]='0'+v%10;v/=10;}while(v);
 add(buf+i);
}
static void field(const WCHAR *s,DWORD v){add(s);num(v);}
static void stamp(void){field(L"\r\nt=",GetTickCount()-start);}
static BOOL valid(HANDLE h){return h&&h!=INVALID_HANDLE_VALUE;}
static void events(void){
 if(!valid(subscription))return;
 static DWORD msg[256];
 for(DWORD i=0;i<64;i++){
  DWORD got=0,flags=0;
  if(!ReadMsgQueue(queue,msg,sizeof(msg),&got,0,&flags)){
   DWORD err=GetLastError();
   if(err!=1460&&err!=258){stamp();field(L" queue_error=",err);}
   return;
  }
  stamp();
  if(got<28||msg[6]>got-28){add(L" event_invalid");continue;}
  add(msg[5]?L" attach class=":L" detach class=");
  /* Only the 16-byte interface class, never the device name. */
  WCHAR hex[33];const WCHAR *digits=L"0123456789ABCDEF";
  for(DWORD j=0;j<16;j++){
   BYTE x=((BYTE*)msg)[j];
   hex[2*j]=digits[x>>4];hex[2*j+1]=digits[x&15];
  }
  hex[32]=0;add(hex);
 }
 stamp();add(L" queue_limit");
}

/* MIB_IFROW (32-bit CE). Reject any table with an unexpected stride. */
typedef struct {DWORD type,mtu,admin,oper;} Row;
typedef struct {
 DWORD active,regerr,neterr,count,tableerr,rows;
#ifdef IX35_V6
 DWORD probe_rc,needed,returned,announced,local,unsorted_rc,unsorted_size,sorted_layout,sorted_rows;
 DWORD ip_rc,ip_size,ip_rows,loopback,other,ip_valid;
#ifdef IX35_V7
 DWORD entry_rc,verified,power_rc[2],power[2];
#endif
#endif
 Row row[8];
} Sample;
static Sample current,previous;
static DWORD table[1+215*32];
#ifdef IX35_V6
#include "ix35_network6.h"
#endif
static void measure(void){
 Sample *s=&current;
 s->active=s->neterr=s->count=s->tableerr=s->rows=0;
 HKEY root;
 s->regerr=RegOpenKeyExW(HKEY_LOCAL_MACHINE,L"Drivers\\Active",0,KEY_READ,&root);
 if(!s->regerr){
  WCHAR key[128];
  for(;s->active<128;s->active++){
   DWORD n=128;
   LONG rc=RegEnumKeyExW(root,s->active,key,&n,0,0,0,0);
   if(rc==ERROR_NO_MORE_ITEMS)break;
   if(rc){s->regerr=rc;break;}
  }
  if(s->active==128)s->regerr=234;
  RegCloseKey(root);
 }
 s->neterr=get_count?get_count(&s->count):127;
#ifdef IX35_V6
 network6(s);
#ifdef IX35_V7
 status7(s);
#endif
#else
 DWORD size=0;
 s->tableerr=get_table?get_table(0,&size,TRUE):127;
 if(s->tableerr!=122&&s->tableerr!=0)return;
 if(size<4||size>sizeof(table)){s->tableerr=234;return;}
 s->tableerr=get_table(table,&size,TRUE);
 if(s->tableerr)return;
 if(table[0]>32||size!=4+860*table[0]){s->tableerr=13;return;}
 s->rows=table[0];
#endif
 for(DWORD i=0;i<s->rows&&i<8;i++){
  DWORD *r=table+1+215*i;
  s->row[i].type=r[129];s->row[i].mtu=r[130];
  s->row[i].admin=r[135];s->row[i].oper=r[136];
 }
}
static void sample(BOOL force){
 measure();
 BYTE *src=(BYTE*)&current,*dst=(BYTE*)&previous;
 for(DWORD i=0;i<offsetof(Sample,row)+sizeof(Row)*(current.rows<8?current.rows:8);i++){
  if(src[i]!=dst[i])force=TRUE;
  dst[i]=src[i];
 }
 if(!force)return;
 stamp();field(L" active=",current.active);field(L" reg_rc=",current.regerr);
 field(L" interfaces=",current.count);field(L" count_rc=",current.neterr);
 field(L" rows=",current.rows);field(L" table_rc=",current.tableerr);
#ifdef IX35_V6
 network_report6(&current);
#ifdef IX35_V7
 status_report7(&current);
#endif
#endif
 for(DWORD i=0;i<current.rows&&i<8;i++){
  Row *r=&current.row[i];field(L" type=",r->type);field(L" mtu=",r->mtu);
  field(L" admin=",r->admin);field(L" oper=",r->oper);
 }
#ifdef IX35_V7
 ports7();
#endif
}
static DWORD monitor(void *unused){
 DWORD n=0;
 while(!stop&&n<240){
  events();sample(!n);n++;Sleep(500);
 }
 stamp();field(L" samples=",n);
 if(n==240)add(L" time_limit");
 return 0;
}
#ifdef IX35_V9
#include "ix35_tree9.h"
#endif
static BOOL phase(const WCHAR *name,const WCHAR *prompt){
 stamp();add(L" phase=");add(name);
 stop=0;
 HANDLE worker=CreateThread(0,0,monitor,0,0,0);
 if(!valid(worker)){field(L" thread_error=",GetLastError());sample(TRUE);}
 int response=MessageBoxW(0,prompt,title,1);
 stop=1;
 if(valid(worker)){
  if(WaitForSingleObject(worker,10000)!=0){
   MessageBoxW(0,L"Mesure bloquee. Aucun rapport enregistre.",title,0);
   ExitProcess(1);return FALSE;
  }
  CloseHandle(worker);
 }
 events();sample(TRUE);
#ifdef IX35_V9
 if(response==1)tree9(name);
#endif
 return response==1;
}
void WINAPI DiagEntry(void){
 DWORD len=GetModuleFileNameW(0,path,MAX_PATH);
 const WCHAR *expected=L"\\Temp\\" EXE_NAME;
 DWORD i=0;
 if(len&&len<MAX_PATH)while(i<len&&expected[i]){
  WCHAR x=path[i],y=expected[i];
  if(x>='A'&&x<='Z')x+=32;
  if(y>='A'&&y<='Z')y+=32;
  if(x!=y)break;
  i++;
 }
 if(!len||i!=len||expected[i]){
  MessageBoxW(0,L"Copiez " EXE_NAME L" dans My Device > Temp et lancez la copie.",title,0);
  ExitProcess(1);return;
 }
 if(MessageBoxW(0,L"Vehicule a l'arret. Retirez la cle. Laissez le port vide 10 secondes puis OK.",title,1)!=1){
  ExitProcess(0);return;
 }
 start=GetTickCount();add(L"\uFEFFIX35 USB" VERSION L"\r\n");
#if defined(IX35_V6) && !defined(IX35_CARLINK_USB)
 driver_report6();
 start=GetTickCount();
#endif
 HMODULE ip=LoadLibraryW(L"\\Windows\\iphlpapi.dll");
 if(ip){
  get_table=(TableFn)GetProcAddressW(ip,L"GetIfTable");
  get_count=(CountFn)GetProcAddressW(ip,L"GetNumberOfInterfaces");
#ifdef IX35_V6
  get_addresses=(TableFn)GetProcAddressW(ip,L"GetIpAddrTable");
#ifdef IX35_V7
  get_entry7=(EntryFn7)GetProcAddressW(ip,L"GetIfEntry");
#endif
#endif
 }else field(L"iphelper_error=",GetLastError());
 QueueOptions opt={sizeof(opt),0,64,1024,TRUE};
 queue=CreateMsgQueue(0,&opt);
 if(valid(queue))subscription=RequestDeviceNotifications(0,queue,FALSE);
 if(!valid(subscription))field(L" notification_error=",GetLastError());
 else add(L" notifications=on");
 stamp();add(L" phase=EMPTY");sample(TRUE);Sleep(1000);events();sample(TRUE);
#ifdef IX35_V9
 tree9(L"EMPTY");
#endif
#ifdef IX35_CARLINK_USB
 BOOL ok=phase(L"CARLINK",L"Branchez seulement le Carlinkit. Attendez 20 secondes puis OK.")
  &&phase(L"CONTROL",L"Retirez le Carlinkit et remettez la cle USB. Attendez 10 secondes puis OK.");
#else
 BOOL ok=phase(L"IPHONE",L"1. Branchez l'iPhone deverrouille maintenant. Laissez-le branche 20 secondes puis OK.")
  &&phase(L"REMOVE",L"2. Debranchez l'iPhone maintenant. Port vide 10 secondes puis OK.")
  &&phase(L"CONTROL",L"3. Remettez la cle USB maintenant. Attendez 10 secondes puis OK pour enregistrer.");
#endif
 if(valid(subscription))StopDeviceNotifications(subscription);
 if(valid(queue))CloseMsgQueue(queue);
 if(ip)FreeLibrary(ip);
 if(!ok){ExitProcess(0);return;}
 if(used>65500){used=65500;add(L"\r\nTRUNCATED");}
 add(L"\r\nEND USB" VERSION L"\r\n");
 while(!save_usb_report(EXE_NAME,REPORT_NAME)){
  if(MessageBoxW(0,L"Cle non trouvee ou ecriture impossible. Verifiez la cle puis OK pour reessayer.",title,1)!=1){
   ExitProcess(1);return;
  }
 }
 MessageBoxW(0,path,L"Rapport V" VERSION L" enregistre",0);
 ExitProcess(0);
}
