/* Absolute paths in a dedicated Hyundai147 folder (FOLDER.txt). No relative components. */
#define CAP_ROUND 0x00222030UL  /* USB103 v3: next attempt without a radio reset */
#define CAP_CACHE 0x00222034UL  /* USB103 v8: accessory buffer cache maintenance and checksums */
#ifdef IX35_CARLINK_PIPE_TEST
#define HY_FOLDER L"CarlinkUSB"
#define HY_CAPTURE_DLL L"IX35CarlinkHost.dll"
#else
#define HY_FOLDER L"Hyundai147"
#define HY_CAPTURE_DLL L"HyundaiCapture103.dll"
#endif
static WCHAR path_lower(WCHAR c){return c>=L'A'&&c<=L'Z'?(WCHAR)(c+32):c;}
static BOOL path_eq(const WCHAR*a,const WCHAR*b){while(*a&&*b&&path_lower(*a)==path_lower(*b)){a++;b++;}return *a==*b;}
static BOOL path_valid(const WCHAR*p,DWORD n,const WCHAR*file){
 DWORD i,start=1,prev=0; if(n<2||n>=220||p[0]!=L'\\'||p[n])return FALSE;
 for(i=1;i<n;i++){
  WCHAR c=p[i];if(c==L'\\'){
   if(i==start||p[start]==L'.'||p[i-1]==L'.'||p[i-1]==L' ')return FALSE;
   prev=start;start=i+1;
  }else if(c<32||c==L'/'||c==L':'||c==L'*'||c==L'?'||c==L'"'||c==L'<'||c==L'>'||c==L'|')return FALSE;
 }
 if(!prev||start==n||!path_eq(p+start,file))return FALSE;
 {static const WCHAR folder[]=HY_FOLDER;DWORD j;for(j=0;folder[j];j++)if(prev+j>=start-1||path_lower(p[prev+j])!=path_lower(folder[j]))return FALSE;if(prev+j!=start-1)return FALSE;}
 /* Require a volume/parent other than USB root MD or Windows. */
 if(prev==1)return FALSE;
 if(path_lower(p[1])==L'm'&&path_lower(p[2])==L'd'&&p[3]==L'\\')return FALSE;
 if(n>9&&path_lower(p[1])==L'w'&&path_lower(p[2])==L'i'&&path_lower(p[3])==L'n'&&path_lower(p[4])==L'd'&&path_lower(p[5])==L'o'&&path_lower(p[6])==L'w'&&path_lower(p[7])==L's'&&p[8]==L'\\')return FALSE;
#ifdef IX35_CARLINK_PIPE_TEST
 return path_eq(p+1,L"Storage Card\\" HY_FOLDER L"\\" HY_CAPTURE_DLL);
#else
 return path_eq(p+1,L"Storage Card\\Hyundai147\\HyundaiDiag103.exe") || path_eq(p+1,L"Storage Card\\Hyundai147\\HyundaiCapture103.dll");
#endif
}
