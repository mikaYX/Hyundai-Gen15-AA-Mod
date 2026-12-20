/* The MAE pool is mapped by the decoder itself. Bus addresses are only
   translated within that allocation; VirtualQuery checks each read span. */
#define BSA_WINDOW_COUNT 6
#define BSA_WINDOW_PREFIX 128
typedef struct {DWORD base,allocation,allocation_protect,size,state,protect,type;} CE_MEMORY_INFO;
typedef DWORD (*QUERY_MEMORY_FN)(const void*,CE_MEMORY_INFO*,DWORD);
typedef struct {
 DWORD offset,address,size,hash;
 BYTE prefix[BSA_WINDOW_PREFIX];
#ifdef IX35_TWELFTH_SERIES
 DWORD result;
#endif
#ifdef IX35_THIRTEENTH_SERIES
 DWORD virtual_address,query_bytes,query_error,region_base,region_size,region_state,region_protect;
#endif
} BSA_WINDOW;
#ifdef IX35_TWELFTH_SERIES
enum { WINDOW_NO_POOL=1, WINDOW_OUTSIDE_POOL, WINDOW_BAD_SPAN,
       WINDOW_QUERY_REJECTED, WINDOW_READ_VIRTUAL, WINDOW_READ_TRANSLATED };
#define WINDOW_RESULT(w,value) ((w)->result=(value))
#else
#define WINDOW_RESULT(w,value) ((void)0)
#endif
static const BYTE bsa_window_offsets[BSA_WINDOW_COUNT]={0x24,0x2c,0x40,0x48,0x54,0x58};
static QUERY_MEMORY_FN query_memory;
static DWORD mae_base,mae_virtual,mae_physical,mae_size,mae_seen_virtual,mae_seen_physical,mae_seen_size;
static HANDLE mae_handle;
static DWORD mae_pool_results;

static void remember_mae_pool(HANDLE h,const volatile DWORD *words){
#ifdef IX35_THIRTEENTH_SERIES
 /* MEM1 returns caller VA, physical address, size after the handle. */
 DWORD va=words[1],pa=words[2],size=words[3];
#else
 DWORD pa=words[1],va=words[2],size=words[3];
#endif
 mae_size=0;
 mae_pool_results++;
 mae_seen_physical=pa;mae_seen_virtual=va;mae_seen_size=size;
 if(!pa||va<0x10000U||va>=0x80000000U||!size||size>0x04000000U||
    size>0x80000000U-va||size>0xffffffffU-pa)return;
 mae_handle=h;mae_physical=pa;mae_virtual=va;mae_size=size;
}

static void sample_bsa_windows(BSA_WINDOW *windows,const volatile DWORD *request){
 DWORD i;
 for(i=0;i<BSA_WINDOW_COUNT;i++){
  BSA_WINDOW *w=&windows[i];
  CE_MEMORY_INFO info;
  DWORD address,offset,pointer,span,n,hash=2166136261U,prot,returned;
  const volatile BYTE *src;
  w->offset=bsa_window_offsets[i];
  w->address=address=request[w->offset/4];
  WINDOW_RESULT(w,WINDOW_NO_POOL);
  if(!query_memory||!mae_size)continue;
  WINDOW_RESULT(w,WINDOW_OUTSIDE_POOL);
#ifdef IX35_TWELFTH_SERIES
  if(address>=mae_virtual&&address-mae_virtual<mae_size){
   offset=address-mae_virtual;
   pointer=address;
  }else
#endif
  {
   if(address<mae_physical)continue;
   offset=address-mae_physical;
   if(offset>=mae_size)continue;
   pointer=mae_virtual+offset;
  }
  WINDOW_RESULT(w,WINDOW_BAD_SPAN);
  span=i<2?request[w->offset/4+1]:BSA_WINDOW_PREFIX;
  if(!span||span>16384U)continue;
  if(span>mae_size-offset)continue;
  WINDOW_RESULT(w,WINDOW_QUERY_REJECTED);
#ifdef IX35_THIRTEENTH_SERIES
  w->virtual_address=pointer;
#endif
  returned=query_memory((const void*)pointer,&info,sizeof(info));
#ifdef IX35_THIRTEENTH_SERIES
  w->query_bytes=returned;
  if(!returned)w->query_error=GetLastError();
  if(returned==sizeof(info)){
   w->region_base=info.base;w->region_size=info.size;
   w->region_state=info.state;w->region_protect=info.protect;
  }
#endif
  if(returned!=sizeof(info)||info.state!=0x1000U||
     (info.protect&0x100U)||pointer<info.base)continue;
  prot=info.protect&0xffU;
  if(prot!=2U&&prot!=4U&&prot!=8U&&prot!=0x20U&&prot!=0x40U&&prot!=0x80U)continue;
  offset=pointer-info.base;
  if(offset>=info.size||span>info.size-offset)continue;
  src=(const volatile BYTE*)pointer;
  for(n=0;n<span;n++){
   BYTE value=src[n];
   if(n<BSA_WINDOW_PREFIX)w->prefix[n]=value;
   hash=(hash^value)*16777619U;
  }
  w->hash=hash;w->size=span;
  WINDOW_RESULT(w,pointer==address?WINDOW_READ_VIRTUAL:WINDOW_READ_TRANSLATED);
 }
}

static void report_bsa_windows(DWORD call,const BSA_WINDOW *windows){
 static const WCHAR hex[]=L"0123456789abcdef";
 DWORD i,j;
 for(i=0;i<BSA_WINDOW_COUNT;i++){
  const BSA_WINDOW *w=&windows[i];
  add(L"BSA window ");number(call);add(L",");number(w->offset);add(L",");
  number(w->address);add(L",");number(w->size);add(L",");number(w->hash);add(L",");
#ifdef IX35_TWELFTH_SERIES
  number(w->result);add(L",");
#endif
#ifdef IX35_THIRTEENTH_SERIES
  {
   const DWORD details[]={w->virtual_address,w->query_bytes,w->query_error,
                          w->region_base,w->region_size,w->region_state,w->region_protect};
   for(j=0;j<COUNT(details);j++){number(details[j]);add(L",");}
  }
#endif
  for(j=0;j<w->size&&j<BSA_WINDOW_PREFIX;j++){
   BYTE b=w->prefix[j];
   WCHAR pair[3]={hex[b>>4],hex[b&15],0};
   add(pair);
  }
  add(L"\r\n");
  if(used>3500)flush();
 }
}
