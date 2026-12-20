/* USB103 v7: live Android Auto picture and touch.
 * One named shared memory block between HyundaiDiag103.exe (the AA session:
 * writes H.264 access units, reads touches) and HyundaiPlay103.exe "live N"
 * (the Stage27 DirectShow path: reads access units, writes touches).
 * Single producer / single consumer per direction; positions are free-running
 * DWORDs, the ring size divides 2^32. Built by MSVC (Diag) and clang (Play). */
#ifndef LIVE103_H
#define LIVE103_H
#ifndef LIVE_MAP_NAME
#define LIVE_MAP_NAME L"Hyundai103LiveRing"
#endif
#define LIVE_MAGIC 0x4556494CUL            /* 'LIVE' */
#define LIVE_VERSION 1
#define LIVE_VIDEO_BYTES 0x200000UL         /* 2 MiB */
#define LIVE_TOUCHES 64
#define LIVE_WRAP 0xFFFFFFFFUL              /* record length marker: continue at offset 0 */
/* touch actions = AA TouchAction: 0 press, 1 release, 2 drag */
typedef struct {DWORD action,x,y,tick;} LIVE_TOUCH;
typedef struct {
 DWORD magic,version,geometry,size;
 volatile DWORD vw,vr;                    /* video ring write/read positions (bytes) */
 volatile DWORD au_written,au_dropped,au_fed,au_fail,au_bytes_max,fill_max;
 volatile DWORD tw,tr,touch_lost;         /* touch ring */
 volatile DWORD play_state;               /* 0 start, 1 graph running, 2 user closed, 3 failed */
 volatile DWORD diag_state;               /* 1 session running, 2 session over */
 volatile DWORD play_beat,diag_beat;      /* GetTickCount of the last loop of each side */
 volatile DWORD first_feed_tick,last_feed_tick,feed_gap_max;
 volatile DWORD closed_by,closed_ms;      /* why the player closed itself (raw_live.c), ms since diag_beat then */
 DWORD reserved[6];
 LIVE_TOUCH touch[LIVE_TOUCHES];
 BYTE video[LIVE_VIDEO_BYTES];
} LIVE;

#ifdef HY_CE_H   /* Play103 (clang, minimal windows.h): declarations it lacks */
HANDLE CreateFileMappingW(HANDLE,void*,DWORD,DWORD,DWORD,const WCHAR*);
void*MapViewOfFile(HANDLE,DWORD,DWORD,DWORD,DWORD);
BOOL UnmapViewOfFile(const void*);
#endif
#define LIVE_PAGE_READWRITE 4
#define LIVE_FILE_MAP_WRITE 2

/* Is the other program silent for longer than limit ms? Its beat may be NEWER than our reading of the clock: it can run
 * between our two instructions (radio v26: 1 ms ahead became 49 days, the picture closed every half minute). */
static int live_silent(DWORD now,DWORD beat,long limit){return (long)(now-beat)>limit;}
static DWORD live_pad(DWORD n){return 8+((n+7)&~7UL);}
/* Producer: one access unit (flags 1 = IDR). FALSE when the ring is full. */
static int live_put(LIVE*L,const BYTE*p,DWORD n,DWORD flags){
 DWORD need=live_pad(n),pos=L->vw%LIVE_VIDEO_BYTES,tail=LIVE_VIDEO_BYTES-pos,used=L->vw-L->vr,i;BYTE*d;
 if(need>LIVE_VIDEO_BYTES/2)return 0;
 if(tail<need){
  if(used+tail+need>LIVE_VIDEO_BYTES)return 0;
  *(volatile DWORD*)(L->video+pos)=LIVE_WRAP;L->vw+=tail;pos=0;used+=tail;
 }else if(used+need>LIVE_VIDEO_BYTES)return 0;
 d=L->video+pos;((DWORD*)d)[0]=n;((DWORD*)d)[1]=flags;d+=8;for(i=0;i<n;i++)d[i]=p[i];
 if(used+need>L->fill_max)L->fill_max=used+need;
 if(n>L->au_bytes_max)L->au_bytes_max=n;
 L->vw+=need;L->au_written++;return 1;   /* position published after the data */
}
/* Consumer: next access unit in place (valid until live_next). 0 = none. */
static DWORD live_peek(LIVE*L,const BYTE**p,DWORD*flags){
 DWORD pos,n;
 for(;;){
  if(L->vr==L->vw)return 0;
  pos=L->vr%LIVE_VIDEO_BYTES;n=*(volatile DWORD*)(L->video+pos);
  if(n==LIVE_WRAP){L->vr+=LIVE_VIDEO_BYTES-pos;continue;}
  *flags=*(volatile DWORD*)(L->video+pos+4);*p=L->video+pos+8;return n;
 }
}
static void live_next(LIVE*L,DWORD n){L->vr+=live_pad(n);}
/* Touch: Play produces, Diag consumes; the oldest are dropped when full. */
static void live_touch_put(LIVE*L,DWORD action,DWORD x,DWORD y,DWORD tick){
 LIVE_TOUCH*t;
 if(L->tw-L->tr>=LIVE_TOUCHES){L->touch_lost++;return;}
 t=&L->touch[L->tw%LIVE_TOUCHES];t->action=action;t->x=x;t->y=y;t->tick=tick;L->tw++;
}
static int live_touch_get(LIVE*L,LIVE_TOUCH*out){
 if(L->tr==L->tw)return 0;
 *out=L->touch[L->tr%LIVE_TOUCHES];L->tr++;return 1;
}
#endif
