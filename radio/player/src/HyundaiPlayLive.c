/* Dialog-only supervisor. No fullscreen/topmost window, video or GDI loop. */
#include "ui.h"
#define COUNT(a) (sizeof(a)/sizeof((a)[0]))
static WCHAR buffer[4096],reportpath[MAX_PATH];static DWORD used,runid,childmode=99;static BOOL logok=TRUE;
static HANDLE logh=INVALID_HANDLE_VALUE;static BOOL movie_was_launched;static WCHAR base[MAX_PATH];
static void cp(WCHAR*d,const WCHAR*s){while((*d++=*s++)!=0){}}
static DWORD len(const WCHAR*s){DWORD n=0;while(s[n])n++;return n;}
static void zero(void*p,DWORD n){BYTE*b=p;while(n--)*b++=0;}
static void add(const WCHAR*s){while(*s){if(used>=COUNT(buffer)-1){logok=FALSE;return;}buffer[used++]=*s++;}buffer[used]=0;}
static void number(DWORD n){WCHAR rev[12],out[12];DWORD i=0,j=0;do{rev[i++]=(WCHAR)(L'0'+n%10);n/=10;}while(n);while(i)out[j++]=rev[--i];out[j]=0;add(out);}
static void field(const WCHAR*s,DWORD n){add(s);number(n);add(L"\r\n");}
static void hexfield(const WCHAR*s,DWORD v){int i;WCHAR a[11];static const WCHAR d[]=L"0123456789ABCDEF";a[0]=L'0';a[1]=L'x';for(i=0;i<8;i++)a[i+2]=d[(v>>(28-4*i))&15];a[10]=0;add(s);add(a);add(L"\r\n");}
static BOOL flush(void){DWORD n=0;if(!logok)return FALSE;if(used&&(!WriteFile(logh,buffer,used*2,&n,0)||n!=used*2))logok=FALSE;if(!FlushFileBuffers(logh))logok=FALSE;used=0;return logok;}
static void path(WCHAR*out,const WCHAR*suffix){DWORD n;cp(out,L"\\MD\\HyundaiDiag27-00-");out[18]=(WCHAR)(L'0'+runid/10);out[19]=(WCHAR)(L'0'+runid%10);n=len(out);cp(out+n,suffix);}
static void codec_suffix(WCHAR*out,DWORD i){cp(out,L"codec00.txt");out[5]=(WCHAR)(L'0'+i/10);out[6]=(WCHAR)(L'0'+i%10);}
static __attribute__((noinline)) BOOL openlog(BOOL child){DWORD n,e;WCHAR suffix[24];static const WCHAR bom=0xfeff;
 if(child){codec_suffix(suffix,childmode);path(reportpath,suffix);logh=CreateFileW(reportpath,GENERIC_WRITE,FILE_SHARE_READ,0,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,0);}
 else for(runid=1;runid<=99;runid++){path(reportpath,L"report.txt");logh=CreateFileW(reportpath,GENERIC_WRITE,FILE_SHARE_READ,0,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,0);if(logh!=INVALID_HANDLE_VALUE)break;e=GetLastError();if(e!=ERROR_FILE_EXISTS&&e!=ERROR_ALREADY_EXISTS)return FALSE;}
 if(logh==INVALID_HANDLE_VALUE)return FALSE;
 return WriteFile(logh,&bom,2,&n,0)&&n==2&&FlushFileBuffers(logh);
}
typedef struct {DWORD a;WORD b,c;BYTE d[8];} GUID;
typedef struct {const WCHAR*dll;GUID id;} CLASS;
static const GUID iid_factory={1,0,0,{0xc0,0,0,0,0,0,0,0x46}};
static const CLASS classes[]={
 {L"DecodeFilter.dll",{0x692100f0,0x01c4,0x4af0,{0xbd,0xc2,0xc8,0xba,0x5c,0x5d,0xed,0x01}}},
 {L"VideoRenderer.dll",{0x0ba13ea1,0x70e5,0x11db,{0x96,0x90,0,0xe0,0x81,0x61,0x16,0x5f}}},
 {L"avidmx.dll",{0xd24c840c,0xc469,0x4368,{0xa3,0x63,0x09,0x13,0xb4,0x4a,0xef,0x5c}}},
 {L"mp4demux.dll",{0x025be2e4,0x1787,0x4da4,{0xa5,0x85,0xc5,0xb2,0xb9,0xee,0xb5,0x7c}}}
};
static BOOL same(const WCHAR*a,const WCHAR*b){while(*a&&*b){WCHAR x=*a++,y=*b++;if(x>=L'A'&&x<=L'Z')x+=32;if(y>=L'A'&&y<=L'Z')y+=32;if(x!=y)return FALSE;}return !*a&&!*b;}
static void fullpath(WCHAR*p,DWORD i){
#ifdef IX35_THIRD_SERIES
 if(i==0){cp(p,base);cp(p+len(p),L"IX35Dec3.dll");return;}
#endif
#ifdef IX35_VIDEO_DIAG
 cp(p,L"\\Storage Card\\Hyundai147\\");
#else
 cp(p,base);
#endif
 cp(p+len(p),classes[i].dll);
}
static void child_test(void){WCHAR p[MAX_PATH],actual[MAX_PATH];HMODULE h;DWORD start,n,hr=0xffffffffU;void*factory=0;void**v;
 typedef LONG(*GETCLASS)(const GUID*,const GUID*,void**);typedef LONG(*CANUNLOAD)(void);typedef DWORD(*RELEASE)(void*);
 GETCLASS getclass;CANUNLOAD canunload;LONG unload;
 fullpath(p,childmode);add(L"Candidate: ");add(p);add(L"\r\n");hexfield(L"Attributes: ",GetFileAttributesW(p));add(L"Before LoadLibrary; fixed-base experimental reconstructed ROM DLL.\r\n");flush();
 start=GetTickCount();h=LoadLibraryW(p);field(L"Load succeeded: ",h!=0);field(L"Load error: ",h?0:GetLastError());field(L"Load elapsed ms: ",GetTickCount()-start);flush();if(!h)return;
 n=GetModuleFileNameW(h,actual,MAX_PATH);if(n&&n<MAX_PATH){add(L"Loaded path: ");add(actual);add(L"\r\n");}flush();
 getclass=(GETCLASS)GetProcAddressW(h,L"DllGetClassObject");canunload=(CANUNLOAD)GetProcAddressW(h,L"DllCanUnloadNow");field(L"GetClass export: ",getclass!=0);field(L"CanUnload export: ",canunload!=0);flush();
 if(!canunload){add(L"Missing unload check. Retaining until child exit.\r\n");flush();return;}
 if(getclass){add(L"Before class factory only; NO CreateInstance or playback.\r\n");flush();hr=(DWORD)getclass(&classes[childmode].id,&iid_factory,&factory);hexfield(L"Factory HRESULT: ",hr);hexfield(L"Factory pointer: ",(DWORD)factory);flush();
  if((LONG)hr>=0&&factory){v=*(void***)factory;field(L"Factory final Release: ",((RELEASE)v[2])(factory));factory=0;flush();}
 }
 unload=canunload();hexfield(L"DllCanUnloadNow HRESULT: ",(DWORD)unload);flush();
 if(!unload&&!factory){field(L"FreeLibrary result: ",FreeLibrary(h));flush();}else{add(L"Not safe to explicitly unload; retaining until child exit.\r\n");flush();}
}
static void merge(DWORD i){WCHAR suffix[24],p[MAX_PATH],data[512];HANDLE h;DWORD n,j;codec_suffix(suffix,i);path(p,suffix);h=CreateFileW(p,GENERIC_READ,FILE_SHARE_READ,0,OPEN_EXISTING,0,0);if(h==INVALID_HANDLE_VALUE){field(L"Child report open error: ",GetLastError());flush();return;}add(L"--- CHILD REPORT ---\r\n");flush();do{n=0;if(!ReadFile(h,data,sizeof(data),&n,0)||n>sizeof(data)||(n&1)){add(L"Child report read failed\r\n");flush();break;}for(j=0;j<n/2;j++)if(data[j]!=0xfeff){WCHAR a[2]={data[j],0};add(a);if(used>3500)flush();}}while(n&&logok);CloseHandle(h);add(L"\r\n--- END CHILD ---\r\n");flush();}
#include "live103.h"
#include "navctl.h"
static DWORD live_geom,live_car;static LIVE*live;static NAVCTL*ctl;
#include "media_live.c"
#include "touch27.c"
static BOOL supervise(DWORD i){WCHAR cmd[32],p[MAX_PATH],suffix[24];PROCESS_INFORMATION pi;DWORD rc,code;BOOL ok;movie_was_launched=FALSE;
 if(i==14)cp(p,L"\\MD\\HyundaiDiag27.exe");else if(i<4)fullpath(p,i);else{cp(p,L"\\MD\\HyundaiCodec22\\");cp(p+len(p),clips[i-4]);}add(L"\r\nCandidate: ");add(p);add(L"\r\n");if(GetFileAttributesW(p)==0xffffffffU){add(L"Missing candidate - skipped\r\n");flush();return TRUE;}
 codec_suffix(suffix,i);path(p,suffix);if(GetFileAttributesW(p)!=0xffffffffU){add(L"Stale child log - skipped\r\n");flush();return TRUE;}
 zero(&pi,sizeof(pi));cp(cmd,L"/codec 00 00");cmd[7]=(WCHAR)(L'0'+runid/10);cmd[8]=(WCHAR)(L'0'+runid%10);cmd[10]=(WCHAR)(L'0'+i/10);cmd[11]=(WCHAR)(L'0'+i%10);flush();
 ok=CreateProcessW(L"\\MD\\HyundaiDiag27.exe",cmd,0,0,FALSE,0,0,0,0,&pi);field(L"Child created: ",ok);if(!ok){field(L"Create error: ",GetLastError());flush();return TRUE;}movie_was_launched=i>=4&&i<14;CloseHandle(pi.thread);flush();rc=WaitForSingleObject(pi.process,i<4?20000:30000);field(L"Child wait: ",rc);
 if(rc){field(L"Terminate owned child: ",TerminateProcess(pi.process,22));CloseHandle(pi.process);add(L"Timed out - remaining tests skipped.\r\n");flush();return FALSE;}
 code=0;ok=GetExitCodeProcess(pi.process,&code);field(L"Exit code read: ",ok);hexfield(L"Child exit code: ",code);CloseHandle(pi.process);merge(i);return ok&&!code&&logok;
}
/* Play103: plays the stream captured from the phone, from this folder. */
void WINAPI DiagEntry(void){DWORD k,b;WCHAR own[MAX_PATH];static const WCHAR bom=0xfeff;
 k=GetModuleFileNameW(0,own,MAX_PATH);b=k;while(b&&own[b-1]!=L'\\')b--;
 if(!k||k>=MAX_PATH||!b||!same(own+b,L"HyundaiPlay103.exe")){MessageBoxW(0,L"HyundaiPlay103.exe: invalid path",L"Play103",MB_OK);ExitProcess(1);return;}
 for(k=0;k<b;k++)base[k]=own[k];base[b]=0;cp(reportpath,base);cp(reportpath+b,L"HyundaiPlay103-report.txt");
 logh=CreateFileW(reportpath,GENERIC_WRITE,FILE_SHARE_READ,0,2/*CREATE_ALWAYS*/,FILE_ATTRIBUTE_NORMAL,0);
 if(logh==INVALID_HANDLE_VALUE||!WriteFile(logh,&bom,2,&k,0)){ExitProcess(2);return;}
 add(L"HyundaiPlay103 - Android Auto stream captured from the phone, Stage27 raw H264 path\r\n");flush();
 {const WCHAR*c=GetCommandLineW();DWORD i;BOOL lv=FALSE;
  for(i=0;c&&i<200&&c[i];i++)if(c[i]==L'l'&&c[i+1]==L'i'&&c[i+2]==L'v'&&c[i+3]==L'e'){lv=TRUE;if(c[i+4]==L' '&&c[i+5]==L'1')live_geom=1;if(c[i+5]&&c[i+6]==L' '&&c[i+7]==L'c')live_car=1;break;}
  if(lv){add(L"Mode: LIVE picture from the AA session, geometry ");number(live_geom);add(L"\r\n");flush();media_main(11);}
  else media_main(10);}
 add(L"[PLAY END]\r\n");flush();CloseHandle(logh);ExitProcess(logok?0:3);
}
void WINAPI Stage27Entry(void){const WCHAR*cmd=GetCommandLineW();DWORD n=0,i,j;BOOL completed=TRUE;WCHAR own[MAX_PATH];
 while(cmd&&n<1024&&cmd[n])n++;
 for(j=0;cmd&&j+12<=n;j++){const WCHAR*q=cmd+j;if(n-j==12&&q[0]==L'/'&&q[1]==L'c'&&q[2]==L'o'&&q[3]==L'd'&&q[4]==L'e'&&q[5]==L'c'&&q[6]==L' '&&q[7]>=L'0'&&q[7]<=L'9'&&q[8]>=L'0'&&q[8]<=L'9'&&q[9]==L' '&&q[10]>=L'0'&&q[10]<=L'9'&&q[11]>=L'0'&&q[11]<=L'9'&&((q[10]-L'0')*10+q[11]-L'0')<=14){runid=(q[7]-L'0')*10+q[8]-L'0';childmode=(q[10]-L'0')*10+q[11]-L'0';}}
 n=GetModuleFileNameW(0,own,MAX_PATH);if(!n||n>=MAX_PATH||!same(own,L"\\MD\\HyundaiDiag27.exe")){MessageBoxW(0,L"Uruchom \\MD\\HyundaiDiag27.exe",L"Diag27",MB_OK);ExitProcess(1);return;}
 if(!openlog(childmode<15)){if(logh!=INVALID_HANDLE_VALUE)CloseHandle(logh);if(childmode==99)MessageBoxW(0,L"Blad zapisu raportu do \\MD.",L"Diag27",MB_OK);ExitProcess(2);return;}
 add(L"HyundaiDiag27 - exact SPS level pairs and local AA video/input path\r\nNo USB/AOA registration, phone connection, memory-region remap or global clock writes. Seven MP4 cases; three raw H264 source cases; local touch coordinates. HAA is local test framing, not AA wire protocol.\r\n");flush();
 if(childmode<15){if(childmode<4)child_test();else if(childmode==14)touch_main();else media_main(childmode-4);add(L"[CHILD END]\r\n");flush();CloseHandle(logh);ExitProcess(logok?0:3);return;}
 if(MessageBoxW(0,L"Diag27: 7 prob naglowka H264, 3 proby strumienia obrazu dla AA i test dotyku. To jeszcze NIE laczy telefonu z Android Auto. Test na postoju, bez wstecznego. Uruchomic?",L"HyundaiDiag27",MB_YESNO)==IDYES){for(i=4;i<15&&logok;i++){if(!supervise(i)){completed=FALSE;break;}if(i>=4&&movie_was_launched){field(L"Movie sample index: ",i-4);{DWORD answer=(DWORD)MessageBoxW(0,L"Czy przed chwila byl widoczny PORUSZAJACY SIE obraz filmu?",case_names[i-4],MB_YESNO);field(L"User saw moving video (6=yes,7=no): ",answer);if(answer==7)field(L"User saw static image of current case (6=yes,7=no): ",(DWORD)MessageBoxW(0,L"Czy byl widoczny NIERUCHOMY obraz z oznaczeniem TEJ proby?",case_names[i-4],MB_YESNO));}flush();}}}
 field(L"Supervisor completed: ",completed);add(L"[END OF REPORT]\r\n");flush();CloseHandle(logh);MessageBoxW(0,!completed?L"Zachowaj raporty. Test przerwany; zrestartuj radio przed kolejna proba.":logok?reportpath:L"Blad zapisu raportu.",L"HyundaiDiag27 - koniec",MB_OK);ExitProcess(logok&&completed?0:3);
}
