/* Optional observation of the known decoder's private DeviceIoControl import. */
typedef struct{DWORD code,inbytes,outbytes,result,error,before[16],after[16];} DEC_RECORD;
static DEC_RECORD decoder_records[96];static volatile LONG decoder_calls,decoder_failures;static DWORD decoder_last_code,decoder_last_error;
static DIO_FN original_decoder_dio;static DWORD*decoder_iat;
static void snapshot_request(DWORD*dst,const void*input,DWORD bytes){DWORD i,n=bytes<64?bytes:64;BYTE*d=(BYTE*)dst;const BYTE*s=(const BYTE*)input;for(i=0;i<64;i++)d[i]=input&&i<n?s[i]:0;}
#ifdef IX35_FOURTH_SERIES
static volatile LONG bsa_calls,mpe_calls;
#endif
#ifdef IX35_FIFTH_SERIES
#ifdef IX35_EIGHTH_SERIES
#define DEC_SAMPLE_LIMIT 512
#else
#define DEC_SAMPLE_LIMIT 128
#endif
/* bsa_hw_submit passes context+0x38. Status is at context+0xa0,
   three mailboxes at +0xb0..b8 and bitcounter at +0xbc. */
#ifdef IX35_SIXTH_SERIES
/* Set at Receive. Queued work can lag behind this source index. */
static volatile DWORD video_source_au;
typedef struct {DWORD call,source_au;} MPE_SAMPLE;
static MPE_SAMPLE mpe_samples[DEC_SAMPLE_LIMIT];
#endif
typedef struct {
 DWORD call,before,status,mail[3],bits,first,last;
#ifdef IX35_SIXTH_SERIES
 DWORD source_au;
#endif
} BSA_SAMPLE;
static BSA_SAMPLE samples[DEC_SAMPLE_LIMIT];
#ifdef IX35_ELEVENTH_SERIES
#include "bsa_windows.c"
#endif
#ifdef IX35_TENTH_SERIES
#define BSA_REQUEST_SAMPLES 16
#define BSA_REQUEST_DWORDS 36
typedef struct {
 DWORD call,before[BSA_REQUEST_DWORDS],after[BSA_REQUEST_DWORDS];
#ifdef IX35_ELEVENTH_SERIES
 BSA_WINDOW windows[BSA_WINDOW_COUNT];
#endif
} BSA_REQUEST_SAMPLE;
static BSA_REQUEST_SAMPLE bsa_requests[BSA_REQUEST_SAMPLES];
#endif
static volatile DWORD *filter_codes;
#ifdef IX35_TENTH_SERIES
static void report_bsa_request_words(const WCHAR *label,DWORD call,const DWORD *words){
 DWORD i;
 add(label);number(call);
 for(i=0;i<BSA_REQUEST_DWORDS;i++){add(L",");number(words[i]);}
 add(L"\r\n");
 if(used>3500)flush();
}
#endif
static void report_bsa(void){
 DWORD i;
 if(!filter_codes)return;
 field(L"Filter first code at cleanup: ",filter_codes[0]);
 field(L"Filter last code at cleanup: ",filter_codes[1]);flush();
#ifdef IX35_TENTH_SERIES
#ifdef IX35_ELEVENTH_SERIES
 field(L"MAE first pool results: ",mae_pool_results);
 hexfield(L"MAE pool physical: ",mae_seen_physical);
 hexfield(L"MAE pool virtual: ",mae_seen_virtual);
 field(L"MAE pool bytes: ",mae_seen_size);
 field(L"MAE VirtualQuery available: ",query_memory!=0);
#ifdef IX35_TWELFTH_SERIES
 add(L"BSA window result: 1=no_pool_or_query,2=outside_pool,3=bad_span,4=query_rejected,5=read_virtual,6=read_translated\r\n");
#ifdef IX35_THIRTEENTH_SERIES
 add(L"BSA window columns: call,request_offset,address,bytes_hashed,fnv1a32,result,virtual_address,query_bytes,query_error,region_base,region_size,region_state,region_protect,prefix_hex\r\n");
#else
 add(L"BSA window columns: call,request_offset,address,bytes_hashed,fnv1a32,result,prefix_hex\r\n");
#endif
#else
 add(L"BSA window columns: call,request_offset,bus_address,bytes_hashed,fnv1a32,prefix_hex\r\n");
#endif
#endif
 for(i=0;i<BSA_REQUEST_SAMPLES&&bsa_requests[i].call;i++){
  report_bsa_request_words(L"BSA request before ",bsa_requests[i].call,bsa_requests[i].before);
  report_bsa_request_words(L"BSA request after ",bsa_requests[i].call,bsa_requests[i].after);
#ifdef IX35_ELEVENTH_SERIES
  report_bsa_windows(bsa_requests[i].call,bsa_requests[i].windows);
#endif
 }
 flush();
#endif
 for(i=0;i<DEC_SAMPLE_LIMIT;i++){
  BSA_SAMPLE *s=&samples[i];
  if(!s->call)continue;
#ifdef IX35_EIGHTH_SERIES
  if(i==0) add(L"BSA columns: call,source_au,status_before,status,mail1,mail2,mail3,bitcounter,first_code,last_code\r\n");
  {
   DWORD columns[]={s->source_au,s->before,s->status,s->mail[0],s->mail[1],
                    s->mail[2],s->bits,s->first,s->last};
   DWORD j;
   add(L"BSA ");number(s->call);
   for(j=0;j<COUNT(columns);j++){add(L",");number(columns[j]);}
   add(L"\r\n");
   if(used>3500)flush();
  }
#else
  field(L"BSA decoder call: ",s->call);
#ifdef IX35_SEVENTH_SERIES
  field(L"BSA source AU at call: ",s->source_au);
  field(L"BSA mailbox2 low: ",s->mail[1]&0xffffU);
#endif
  hexfield(L"BSA status before: ",s->before);
  hexfield(L"BSA status at return: ",s->status);
  hexfield(L"BSA mailbox1: ",s->mail[0]);
  hexfield(L"BSA mailbox2: ",s->mail[1]);
  hexfield(L"BSA mailbox3: ",s->mail[2]);
  field(L"BSA bitcounter: ",s->bits);
  field(L"Filter first code before BSA: ",s->first);
  field(L"Filter last code before BSA: ",s->last);flush();
#endif
 }
#ifdef IX35_EIGHTH_SERIES
 flush();
#endif
#ifdef IX35_SIXTH_SERIES
 for(i=0;i<DEC_SAMPLE_LIMIT;i++){
  if(!mpe_samples[i].call)break;
#ifdef IX35_EIGHTH_SERIES
  if(i==0) add(L"MPE columns: call,source_au\r\n");
  add(L"MPE ");number(mpe_samples[i].call);add(L",");
  number(mpe_samples[i].source_au);add(L"\r\n");
  if(used>3500)flush();
#else
  field(L"MPE decoder call: ",mpe_samples[i].call);
  field(L"MPE source AU at call: ",mpe_samples[i].source_au);flush();
#endif
 }
#ifdef IX35_EIGHTH_SERIES
 flush();
#endif
#endif
}
#endif
static BOOL decoder_dio(HANDLE h,DWORD code,void*in,DWORD inbytes,void*out,DWORD outbytes,DWORD*returned,void*ov){LONG n;BOOL ok;DWORD error;DEC_RECORD*r=0;
#ifdef IX35_ELEVENTH_SERIES
 DWORD caller=(DWORD)__builtin_return_address(0);
 if(code==0x00220408U&&h==mae_handle)mae_size=0;
#endif
 n=InterlockedIncrement(&decoder_calls);if(n>0&&n<=96){r=&decoder_records[n-1];r->code=code;r->inbytes=inbytes;r->outbytes=outbytes;snapshot_request(r->before,in,inbytes);}
#ifdef IX35_FOURTH_SERIES
#ifdef IX35_FIFTH_SERIES
 BSA_SAMPLE *sample=0;
#ifdef IX35_TENTH_SERIES
 BSA_REQUEST_SAMPLE *request_sample=0;
#endif
 volatile DWORD *req=(volatile DWORD*)in;
 if(code==0x0023200c){
  LONG k=InterlockedIncrement(&bsa_calls);
  if(k>0&&k<=DEC_SAMPLE_LIMIT&&in&&inbytes==144&&!((DWORD)in&3)&&filter_codes){
   sample=&samples[k-1];
#ifdef IX35_SIXTH_SERIES
   sample->source_au=video_source_au;
#endif
#ifdef IX35_TENTH_SERIES
   if(k<=BSA_REQUEST_SAMPLES){
    DWORD i;
    request_sample=&bsa_requests[k-1];
    for(i=0;i<BSA_REQUEST_DWORDS;i++)request_sample->before[i]=req[i];
#ifdef IX35_ELEVENTH_SERIES
    {
     DWORD saved_error=GetLastError();
     sample_bsa_windows(request_sample->windows,req);
     SetLastError(saved_error);
    }
#endif
   }
#endif
   sample->before=req[26];
   sample->first=filter_codes[0];
   sample->last=filter_codes[1];
  }
 }
#else
 if(code==0x0023200c)InterlockedIncrement(&bsa_calls);
#endif
 if(code==0x00232010){
#ifdef IX35_SIXTH_SERIES
  LONG k=InterlockedIncrement(&mpe_calls);
  if(k>0&&k<=DEC_SAMPLE_LIMIT){
   mpe_samples[k-1].source_au=video_source_au;
   mpe_samples[k-1].call=n;
  }
#else
  InterlockedIncrement(&mpe_calls);
#endif
 }
#endif
 ok=original_decoder_dio(h,code,in,inbytes,out,outbytes,returned,ov);error=GetLastError();
#ifdef IX35_ELEVENTH_SERIES
 if(ok&&code==0x00220404U&&mae_base&&caller==mae_base+0x3bc0U&&
    in&&inbytes==32&&!((DWORD)in&3))remember_mae_pool(h,(const volatile DWORD*)in);
#endif
#ifdef IX35_FIFTH_SERIES
 if(sample){
  sample->status=req[26];
  sample->mail[0]=req[30];sample->mail[1]=req[31];sample->mail[2]=req[32];
  sample->bits=req[33];sample->call=n;
#ifdef IX35_TENTH_SERIES
  if(request_sample){
   DWORD i;
   for(i=0;i<BSA_REQUEST_DWORDS;i++)request_sample->after[i]=req[i];
   request_sample->call=n;
  }
#endif
 }
#endif
 if(r){r->result=ok;r->error=error;snapshot_request(r->after,in,inbytes);}if(!ok){decoder_last_code=code;decoder_last_error=error;InterlockedIncrement(&decoder_failures);}SetLastError(error);return ok;}
static __attribute__((noinline)) BOOL install_decoder_trace(HMODULE h){DWORD base;DWORD*gc=(DWORD*)GetProcAddressW(h,L"DllGetClassObject");HMODULE core=GetModuleHandleW(L"coredll.dll");FARPROC dio;if(!gc||!core)return FALSE;
 if(gc[0]!=0x27bdffd8U||gc[1]!=0xafbf0024U||gc[2]!=0xafb40010U||gc[3]!=0xafb30014U)return FALSE;
 base=(DWORD)gc-0x99ec8U;decoder_iat=(DWORD*)(base+0xa913cU);dio=GetProcAddressW(core,L"DeviceIoControl");if(!dio||*decoder_iat!=(DWORD)dio){decoder_iat=0;return FALSE;}
#ifdef IX35_FIFTH_SERIES
 if(*(DWORD*)(base+0x7e190)!=0x240b0064U||
    *(DWORD*)(base+0x1268)!=0xad700040U||*(DWORD*)(base+0x126c)!=0xad700044U){
  decoder_iat=0;return FALSE;
 }
 filter_codes=(volatile DWORD*)(base+0x103520);
#endif
#ifdef IX35_ELEVENTH_SERIES
 if(*(DWORD*)(base+0x3bb8)==0x0100f809U&&*(DWORD*)(base+0x3bc0)==0x24060001U){
  mae_base=base;
  query_memory=(QUERY_MEMORY_FN)GetProcAddressW(core,L"VirtualQuery");
 }
#endif
 original_decoder_dio=(DIO_FN)dio;*decoder_iat=(DWORD)decoder_dio;return TRUE;}
static __attribute__((noinline)) void remove_decoder_trace(void){if(decoder_iat&&*decoder_iat==(DWORD)decoder_dio)*decoder_iat=(DWORD)original_decoder_dio;decoder_iat=0;}
static void report_decoder_trace(void){DWORD i,j,n=decoder_calls>96?96:(DWORD)decoder_calls;field(L"Decoder DeviceIoControl calls: ",(DWORD)decoder_calls);field(L"Decoder BOOL failures (may include feature probes): ",(DWORD)decoder_failures);hexfield(L"Last failed decoder IOCTL: ",decoder_last_code);field(L"Last failed decoder error: ",decoder_last_error);flush();
#ifdef IX35_FOURTH_SERIES
 field(L"BSA submissions total: ",bsa_calls);
 field(L"MPE submissions total: ",mpe_calls);flush();
#endif
#ifdef IX35_FIFTH_SERIES
 report_bsa();
#endif
 for(i=0;i<n;i++){field(L"Decoder record: ",i);hexfield(L"Decoder IOCTL: ",decoder_records[i].code);field(L"Decoder input bytes: ",decoder_records[i].inbytes);field(L"Decoder output bytes: ",decoder_records[i].outbytes);field(L"Decoder BOOL: ",decoder_records[i].result);field(L"Decoder last error (not authoritative on success): ",decoder_records[i].error);for(j=0;j<16&&j*4<decoder_records[i].inbytes;j++){hexfield(L"Request before DWORD: ",decoder_records[i].before[j]);hexfield(L"Request after DWORD: ",decoder_records[i].after[j]);}flush();}}
static DWORD progress_tick;
static void report_progress(void){DWORD now=GetTickCount();if(now-progress_tick<1000)return;progress_tick=now;field(L"Progress tick: ",now);field(L"Progress decoder calls: ",(DWORD)decoder_calls);field(L"Progress decoder BOOL failures: ",(DWORD)decoder_failures);field(L"Progress ITE submits: ",(DWORD)ite_count);field(L"Progress ITE failures: ",(DWORD)ite_failures);field(L"Progress frame addresses: ",(DWORD)present_count);flush();}
