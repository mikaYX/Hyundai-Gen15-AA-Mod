/* PCM playback on the media device or the temporary navigation channel. */
#define CP_PCM_MAX 4096UL
#define CP_AUDIO_SLOTS 16
#define CP_WAVE_DONE 1UL
typedef struct {
 WORD format,channels;
 DWORD rate,bytes_per_second;
 WORD block,bits,extra;
} CP_WAVE_FORMAT;
typedef struct {
 char *data;
 DWORD length,recorded,user,flags,loops;
 void *next;
 DWORD reserved;
} CP_WAVE_HEADER;
UINT waveOutOpen(HANDLE*,UINT,const CP_WAVE_FORMAT*,DWORD,DWORD,DWORD);
UINT waveOutPrepareHeader(HANDLE,CP_WAVE_HEADER*,UINT);
UINT waveOutUnprepareHeader(HANDLE,CP_WAVE_HEADER*,UINT);
UINT waveOutWrite(HANDLE,CP_WAVE_HEADER*,UINT);
UINT waveOutReset(HANDLE);
UINT waveOutClose(HANDLE);
HWND FindWindowW(const WCHAR*,const WCHAR*);
BOOL PostMessageW(HWND,UINT,WPARAM,LPARAM);

static HANDLE cp_wave;
static DWORD cp_wave_rate,cp_wave_slot,cp_wave_last_open;
static DWORD cp_audio_received,cp_audio_played,cp_audio_dropped,cp_audio_errors;
static DWORD cp_audio_open_rc=0xffffffffUL;
static BOOL cp_audio_nav;
static HWND cp_nav_window;
static DWORD cp_audio_source_first=0xffffffffUL,cp_audio_source_last=0xffffffffUL,cp_nav_requested;
static DWORD cp_mix_rate,cp_mix_phase,cp_mix_count;
static LONG cp_mix_sum;
/* DWORD alignment for PCM passed into the wave driver. */
static DWORD cp_pcm[CP_AUDIO_SLOTS][CP_PCM_MAX/4];
static CP_WAVE_HEADER cp_wave_hdr[CP_AUDIO_SLOTS];

static DWORD cp_audio_source(void){
 DWORD source=0xffffffffUL;
 HANDLE mapping=CreateFileMappingW(INVALID_HANDLE_VALUE,0,4,0,0,L"StatusBarSharedMemory");
 if(mapping){
  const volatile BYTE *view=(const volatile BYTE*)MapViewOfFile(mapping,4,0,0,0);
  if(view){source=*view;UnmapViewOfFile((void*)view);}
  CloseHandle(mapping);
 }
 return source;
}

static __attribute__((noinline)) void cp_release_nav(void){
 if(cp_nav_requested)PostMessageW(cp_nav_window,0x8321,0x22,0);
}

/* Preserve the decimator phase across packets. Average the samples that
 * contribute to each mono output sample. Input is PCM stereo, little-endian. */
static DWORD cp_mix_mono(short *out,const BYTE *data,DWORD size,DWORD rate){
 DWORD i,count=0;
 if(cp_mix_rate!=rate){
  cp_mix_rate=rate;cp_mix_phase=cp_mix_count=0;cp_mix_sum=0;
 }
 for(i=0;i<size;i+=4){
  LONG left=(short)(data[i]|(data[i+1]<<8));
  LONG right=(short)(data[i+2]|(data[i+3]<<8));
  cp_mix_sum+=left+right;cp_mix_count+=2;
  cp_mix_phase+=16000;
  if(cp_mix_phase>=rate){
   out[count++]=(short)(cp_mix_sum/(LONG)cp_mix_count);
   cp_mix_phase-=rate;cp_mix_count=0;cp_mix_sum=0;
  }
 }
 return count*2;
}

static void cp_audio_close(void){
 DWORD i;
 if(!cp_wave)return;
 waveOutReset(cp_wave);
 for(i=0;i<CP_AUDIO_SLOTS;i++){
  if(cp_wave_hdr[i].flags)waveOutUnprepareHeader(cp_wave,&cp_wave_hdr[i],sizeof(CP_WAVE_HEADER));
  cp_wave_hdr[i].flags=0;
 }
 waveOutClose(cp_wave);
 cp_wave=0;
}

static BOOL cp_audio_busy(void){
 DWORD i;
 for(i=0;i<CP_AUDIO_SLOTS;i++){
  DWORD flags=((volatile CP_WAVE_HEADER*)&cp_wave_hdr[i])->flags;
  if(flags&&!(flags&CP_WAVE_DONE))return TRUE;
 }
 return FALSE;
}

static void cp_audio_submit(const BYTE *data,DWORD size,DWORD rate){
 CP_WAVE_HEADER *header;
 DWORD now=GetTickCount(),flags,output_rate=cp_audio_nav?16000:rate;
 WORD channels=cp_audio_nav?1:2;
 UINT error;
 cp_audio_received++;
 if(cp_wave&&cp_wave_rate!=output_rate)cp_audio_close();
 if(!cp_wave){
  CP_WAVE_FORMAT format={1,channels,output_rate,output_rate*channels*2,(WORD)(channels*2),16,0};
  if(cp_audio_open_rc!=0xffffffffUL&&now-cp_wave_last_open<1000){cp_audio_dropped++;return;}
  cp_wave_last_open=now;
  cp_audio_open_rc=waveOutOpen(&cp_wave,cp_audio_nav?1:0,&format,0,0,0);
  if(cp_audio_open_rc||!cp_wave){cp_wave=0;cp_audio_dropped++;return;}
  cp_wave_rate=output_rate;
  cp_wave_slot=0;
 }
 if(cp_audio_nav&&!cp_nav_requested){
  cp_nav_window=FindWindowW(L"LISA",0);
  if(cp_nav_window)cp_nav_requested=PostMessageW(cp_nav_window,0x8321,0x21,0);
 }
 header=&cp_wave_hdr[cp_wave_slot];
 flags=((volatile CP_WAVE_HEADER*)header)->flags;
 if(flags&&!(flags&CP_WAVE_DONE)){cp_audio_dropped++;return;}
 if(flags&&waveOutUnprepareHeader(cp_wave,header,sizeof(*header))){cp_audio_errors++;return;}
 header->data=(char*)cp_pcm[cp_wave_slot];
 if(cp_audio_nav)size=cp_mix_mono((short*)header->data,data,size,rate);
 else memcpy(header->data,data,size);
 if(!size){cp_audio_dropped++;return;}
 header->length=size;
 header->recorded=header->user=header->flags=header->loops=header->reserved=0;
 header->next=0;
 error=waveOutPrepareHeader(cp_wave,header,sizeof(*header));
 if(!error){
  error=waveOutWrite(cp_wave,header,sizeof(*header));
  if(error&&!waveOutUnprepareHeader(cp_wave,header,sizeof(*header)))header->flags=0;
 }
 cp_wave_slot=(cp_wave_slot+1)%CP_AUDIO_SLOTS;
 if(error){cp_audio_errors++;return;}
 cp_audio_played++;
}
