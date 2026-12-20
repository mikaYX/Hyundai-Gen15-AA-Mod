/* The picture decoder (DecodeFilter.dll, VideoRenderer.dll) from the radio's own card: the firmware update leaves a
 * second Windows CE image there (NK_ActiveSync\NK.bin) that contains both modules. This reads the image, unpacks the
 * LZX-compressed sections and rebuilds ordinary DLL files. The result
 * must match the tested files (size, CRC-32 and FNV-1a) or it is not used. No CRT, integer code only. */
HANDLE LocalAlloc(UINT,UINT);HANDLE LocalFree(HANDLE);
typedef struct {DWORD addr,len,off;} ROM_REC;
static ROM_REC rom_rec[512];static DWORD rom_n;static HANDLE rom_f;static BOOL rom_bad;
static DWORD g16(const BYTE*p){return p[0]|((DWORD)p[1]<<8);}
static DWORD g24(const BYTE*p){return g16(p)|((DWORD)p[2]<<16);}
static DWORD g32(const BYTE*p){return g16(p)|(g16(p+2)<<16);}
static void p16(BYTE*p,DWORD v){p[0]=(BYTE)v;p[1]=(BYTE)(v>>8);}
static void p32(BYTE*p,DWORD v){p16(p,v);p16(p+2,v>>16);}
static BOOL fread_at(DWORD off,void*b,DWORD n){DWORD k=0;return SetFilePointer(rom_f,(LONG)off,0,0)==off&&ReadFile(rom_f,b,n,&k,0)&&k==n;}
/* n bytes of the image at a virtual address (a range may span records). */
static void rom_rd(DWORD a,void*b,DWORD n){
 BYTE*d=b;DWORD i,k;
 while(n&&!rom_bad){
  for(i=0;i<rom_n&&!(a>=rom_rec[i].addr&&a-rom_rec[i].addr<rom_rec[i].len);i++);
  if(i==rom_n){rom_bad=TRUE;break;}
  k=rom_rec[i].len-(a-rom_rec[i].addr);if(k>n)k=n;
  if(!fread_at(rom_rec[i].off+(a-rom_rec[i].addr),d,k)){rom_bad=TRUE;break;}
  a+=k;d+=k;n-=k;
 }
}
static DWORD rom_u32(DWORD a){BYTE b[4]={0,0,0,0};rom_rd(a,b,4);return g32(b);}
static BOOL rom_open(const WCHAR*p){
 BYTE h[15],q[12];DWORD off=15,a,l;static const BYTE sig[7]={'B','0','0','0','F','F',10};int i;
 rom_n=0;rom_bad=FALSE;rom_f=CreateFileW(p,GENERIC_READ,FILE_SHARE_READ,0,OPEN_EXISTING,0,0);if(rom_f==INVALID_HANDLE_VALUE)return FALSE;
 if(!fread_at(0,h,15))goto no;
 for(i=0;i<7;i++)if(h[i]!=sig[i])goto no;
 for(;;){
  if(!fread_at(off,q,12))goto no;
  a=g32(q);l=g32(q+4);off+=12;if(!a)return TRUE;
  if(rom_n==COUNT(rom_rec)||l>0x4000000UL)goto no;
  rom_rec[rom_n].addr=a;rom_rec[rom_n].len=l;rom_rec[rom_n++].off=off;off+=l;
 }
 no:CloseHandle(rom_f);return FALSE;
}

/* ---- LZX, 64 KiB window, one stream per 4 KiB page ---- */
typedef struct {WORD count[17],sym[512];} LZTREE;
static BYTE lz_in[8192],lz_main[512],lz_len[249];static DWORD lz_p,lz_end,lz_buf,lz_bits;static LZTREE lz_mt,lz_lt,lz_at,lz_pt;
static BYTE lz_extra[32];static DWORD lz_base[32];
static DWORD lz_get(DWORD n){
 DWORD v;if(!n)return 0;
 if(n>16){v=lz_get(n-16);return (v<<16)|lz_get(16);}
 while(lz_bits<n){v=lz_p+1<lz_end?g16(lz_in+lz_p):0;lz_p+=2;lz_buf|=v<<(16-lz_bits);lz_bits+=16;}
 v=lz_buf>>(32-n);lz_buf<<=n;lz_bits-=n;return v;
}
static void lz_tree(LZTREE*t,const BYTE*len,DWORD n){
 DWORD at[18],i;for(i=0;i<17;i++)t->count[i]=0;for(i=0;i<n;i++)t->count[len[i]]++;
 t->count[0]=0;at[1]=0;for(i=1;i<17;i++)at[i+1]=at[i]+t->count[i];
 for(i=0;i<n;i++)if(len[i])t->sym[at[len[i]]++]=(WORD)i;
}
static DWORD lz_sym(const LZTREE*t){
 DWORD code=0,first=0,idx=0,l,c;
 for(l=1;l<=16;l++){code|=lz_get(1);c=t->count[l];if(code<first+c)return t->sym[idx+(code-first)];idx+=c;first=(first+c)<<1;code<<=1;}
 rom_bad=TRUE;return 0;
}
static void lz_lengths(BYTE*len,DWORD i,DWORD to){
 BYTE pre[20];DWORD s,n,v;for(s=0;s<20;s++)pre[s]=(BYTE)lz_get(4);lz_tree(&lz_pt,pre,20);
 while(i<to&&!rom_bad){
  s=lz_sym(&lz_pt);n=1;
  if(s==17){n=lz_get(4)+4;v=0;}else if(s==18){n=lz_get(5)+20;v=0;}
  else{if(s==19){n=lz_get(1)+4;s=lz_sym(&lz_pt);}v=len[i]+17-s;if(v>=17)v-=17;}
  while(n--&&i<to)len[i++]=(BYTE)v;
 }
}
static void lz_page(BYTE*o,DWORD packed,DWORD size){
 DWORD at=0,r0=1,r1=1,r2=1,e8,type,left,s,len,slot,off,x,i;BYTE a[8];
 lz_p=16;lz_end=16+packed;lz_buf=lz_bits=0;for(i=0;i<sizeof(lz_main);i++)lz_main[i]=0;for(i=0;i<sizeof(lz_len);i++)lz_len[i]=0;
 e8=lz_get(1)?lz_get(32):0;
 while(at<size&&!rom_bad){
  type=lz_get(3);left=lz_get(24);
  if(type!=1&&type!=2){rom_bad=TRUE;return;}                        /* uncompressed blocks do not occur in these files */
  if(type==2){for(i=0;i<8;i++)a[i]=(BYTE)lz_get(3);lz_tree(&lz_at,a,8);}
  lz_lengths(lz_main,0,256);lz_lengths(lz_main,256,512);lz_tree(&lz_mt,lz_main,512);lz_lengths(lz_len,0,249);lz_tree(&lz_lt,lz_len,249);
  while(left&&at<size&&!rom_bad){
   s=lz_sym(&lz_mt);if(s<256){o[at++]=(BYTE)s;left--;continue;}
   s-=256;len=s&7;slot=s>>3;if(len==7)len+=lz_sym(&lz_lt);len+=2;
   if(slot==0)off=r0;else if(slot==1){off=r1;r1=r0;r0=off;}else if(slot==2){off=r2;r2=r0;r0=off;}
   else{x=lz_extra[slot];off=lz_base[slot]-2;if(type==2&&x>=3){off+=lz_get(x-3)<<3;off+=lz_sym(&lz_at);}else off+=lz_get(x);r2=r1;r1=r0;r0=off;}
   if(!off||off>at||len>size-at||len>left){rom_bad=TRUE;return;}
   for(i=0;i<len;i++,at++)o[at]=o[at-off];left-=len;
  }
 }
 if(e8&&size>10)for(i=0;i<size-10;){
  LONG v,cur;if(o[i++]!=0xe8)continue;v=(LONG)g32(o+i);cur=(LONG)i-1;
  if(v>=-cur&&v<(LONG)e8)p32(o+i,(DWORD)(v>=0?v-cur:v+(LONG)e8));
  i+=4;}
}
/* u24 size, u24 end offset of every page, pages: u32 16, u32 size, u32 packed size, u32 size, stream. */
static void rom_unpack(DWORD a,DWORD n,BYTE*out,DWORD room){
 static BYTE tab[3+3*512];DWORD size,pages,p,at,end,want,k;
 rom_rd(a,tab,3);size=g24(tab);pages=(size+4095)/4096;if(rom_bad||pages>512||size>room){rom_bad=TRUE;return;}
 rom_rd(a,tab,3+3*pages);at=3+3*pages;
 for(p=0;p<pages&&!rom_bad;p++,at=end){
  end=g24(tab+3+3*p);want=size-4096*p;if(want>4096)want=4096;k=end-at;
  if(end<at||end>n||k>sizeof(lz_in)){rom_bad=TRUE;return;}
  if(!k)continue;
  if(k==want){rom_rd(a+at,out+4096*p,want);continue;}
  rom_rd(a+at,lz_in,k);if(k<20||g32(lz_in)!=16||g32(lz_in+4)!=want||g32(lz_in+8)>k-16){rom_bad=TRUE;return;}
  lz_page(out+4096*p,g32(lz_in+8),want);
 }
}

#ifndef IX35_ROM_READ_ONLY
static DWORD up512(DWORD n){return (n+511)&~511UL;}
static BYTE*pe_at(BYTE*f,DWORD rva){DWORD i,n=g16(f+134);for(i=0;i<n;i++){BYTE*s=f+376+40*i;DWORD v=g32(s+12);if(rva>=v&&rva-v<g32(s+16))return f+g32(s+20)+(rva-v);}rom_bad=TRUE;return f;}
/* Module name -> PE file in memory (LocalAlloc); 0 = not found or damaged. */
static BYTE*rom_module(const char*name,DWORD*size){
 static const char*const nm[4]={".text",".rdata",".data",".pdata"};
 DWORD base=0xffffffffUL,hdr,cnt,i,k,e32,o32,total=1024,at=1024,code=0,init=0,data=0,top=0,q;BYTE b[64],e[112],o[96],*f,*s;
 for(i=0;i<rom_n;i++)if(rom_rec[i].addr<base)base=rom_rec[i].addr;
 if(rom_u32(base+64)!=0x43454345UL)return 0;hdr=rom_u32(base+68);cnt=rom_u32(hdr+16);if(rom_bad||cnt>2000)return 0;
 for(i=0;i<cnt&&!rom_bad;i++){
  q=rom_u32(hdr+84+32*i+16);for(k=0;k<32;k++){rom_rd(q+k,b,1);if(b[0]!=(BYTE)name[k]||!b[0])break;}
  if(k<32&&!b[0]&&!name[k])break;
 }
 if(rom_bad||i==cnt)return 0;
 e32=rom_u32(hdr+84+32*i+20);o32=rom_u32(hdr+84+32*i+24);rom_rd(e32,e,112);if(rom_bad||g16(e)!=4)return 0;rom_rd(o32,o,96);
 for(i=0;i<4;i++){q=g32(o+24*i);if(q>0x400000UL)return 0;total+=up512(q);}
 f=(BYTE*)LocalAlloc(0x40,total);if(!f)return 0;
 for(i=0;i<4&&!rom_bad;i++){
  DWORD vs=g32(o+24*i),rva=g32(o+24*i+4),ps=g32(o+24*i+8),ptr=g32(o+24*i+12),fl=g32(o+24*i+20),raw=up512(vs);
  s=f+376+40*i;for(k=0;nm[i][k];k++)s[k]=(BYTE)nm[i][k];
  p32(s+8,vs);p32(s+12,rva);p32(s+16,raw);p32(s+20,at);p32(s+36,fl&~0x2000UL);
  if(fl&0x2000)rom_unpack(ptr,ps,f+at,raw);else rom_rd(ptr,f+at,ps<vs?ps:vs);
  if(fl&0x20)code+=raw;else init+=raw;if((fl&0x80000000UL)&&!data)data=rva;at+=raw;top=rva+vs;
 }
 f[0]='M';f[1]='Z';p32(f+60,128);f[128]='P';f[129]='E';p16(f+132,0x166);p16(f+134,4);p32(f+136,g32(e+32));p16(f+148,224);p16(f+150,g16(e+2)|1);
 s=f+152;p16(s,0x10b);p32(s+4,code);p32(s+8,init);p32(s+16,g32(e+4));p32(s+20,g32(o+4));p32(s+24,data);p32(s+28,g32(e+8));p32(s+32,4096);p32(s+36,512);
 p16(s+40,6);p16(s+48,6);p32(s+56,(top+4095)&~4095UL);p32(s+60,1024);p16(s+68,9);p32(s+72,0x10000);p32(s+76,0x1000);p32(s+80,0x100000);p32(s+84,0x1000);p32(s+92,16);
 for(i=0;i<16;i++)s[96+i]=e[36+i];for(i=0;i<8;i++)s[120+i]=e[60+i];
 /* the import addresses in ROM are already resolved: put the names / ordinals back */
 for(q=g32(e+44);q&&!rom_bad;q+=20){
  DWORD ilt=g32(pe_at(f,q)),iat=g32(pe_at(f,q+16)),v;if(!iat)break;if(!ilt){rom_bad=TRUE;break;}
  for(k=0;!rom_bad;k+=4){v=g32(pe_at(f,ilt+k));p32(pe_at(f,iat+k),v);if(!v)break;}
 }
 if(rom_bad){LocalFree(f);return 0;}
 *size=total;return f;
}
typedef struct {const char*rom;const WCHAR*name;DWORD size,crc,fnv;} DECODER;
static const DECODER decoder[2]={{"DecodeFilter.dll",L"DecodeFilter.dll",DECODER_0},{"VideoRenderer.dll",L"VideoRenderer.dll",DECODER_1}};
static BOOL right_decoder(const BYTE*f,DWORD n,const DECODER*d){
 static const DWORD t[16]={0,0x1db71064UL,0x3b6e20c8UL,0x26d930acUL,0x76dc4190UL,0x6b6b51f4UL,0x4db26158UL,0x5005713cUL,
  0xedb88320UL,0xf00f9344UL,0xd6d6a3e8UL,0xcb61b38cUL,0x9b64c2b0UL,0x86d3d2d4UL,0xa00ae278UL,0xbdbdf21cUL};
 DWORD c=0xffffffffUL,h=0x811c9dc5UL,i;if(n!=d->size)return FALSE;
 for(i=0;i<n;i++){c^=f[i];c=(c>>4)^t[c&15];c=(c>>4)^t[c&15];h=(h^f[i])*0x01000193UL;}
 return (c^0xffffffffUL)==d->crc&&h==d->fnv;
}
/* Writes both decoder files into folder dst. FALSE = no suitable image on the card (reported). */
static BOOL decoder_from_radio(const WCHAR*dst){
 WCHAR own[MAX_PATH],p[MAX_PATH],s[MAX_PATH+80];const WCHAR*src[3];DWORD i,j,k,n,w,x=0,b=0;BYTE*f;HANDLE h;BOOL ok;
 for(i=0;i<32;i++){lz_extra[i]=(BYTE)x;lz_base[i]=b;b+=1UL<<x;if(i>1&&(i&1))x++;}
 sibling(own,L"NK.bin");src[0]=L"\\Storage Card\\NK_ActiveSync\\NK.bin";src[1]=L"\\Storage Card\\Model\\GEN15\\Storage Card\\NK_ActiveSync\\NK.bin";src[2]=own;
 for(i=0;i<3;i++){
  if(!rom_open(src[i])){s[0]=0;wcat(s,L"No decoder image: ");wcat(s,src[i]);rline(s);continue;}
  for(j=0,ok=TRUE;j<2&&ok;j++){
   n=0;f=rom_module(decoder[j].rom,&n);ok=f&&right_decoder(f,n,&decoder[j]);
   if(ok){p[0]=0;wcat(p,dst);wcat(p,L"\\");wcat(p,decoder[j].name);
    h=CreateFileW(p,GENERIC_WRITE,0,0,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,0);w=0;ok=h!=INVALID_HANDLE_VALUE;
    for(k=0;ok&&k<n;k+=w){w=n-k>32768?32768:n-k;x=w;ok=WriteFile(h,f+k,x,&w,0)&&w==x;}
    if(h!=INVALID_HANDLE_VALUE)CloseHandle(h);}
   if(f)LocalFree(f);
   s[0]=0;wcat(s,decoder[j].name);wcat(s,ok?L" taken from ":L" NOT usable (other version or card full): ");wcat(s,src[i]);rline(s);
  }
  CloseHandle(rom_f);if(ok)return TRUE;
 }
 return FALSE;
}
#endif
