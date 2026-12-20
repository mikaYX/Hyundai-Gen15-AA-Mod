#ifndef CARLINK_EXCHANGE_H
#define CARLINK_EXCHANGE_H

/* AutoKit Open, matching node-carplay's serializer and the PC test settings. */
static const unsigned char carlink_open_request[]={
 0xaa,0x55,0xaa,0x55,28,0,0,0,1,0,0,0,0xfe,0xff,0xff,0xff,
 0x20,0x03,0,0,0xe0,0x01,0,0,30,0,0,0,5,0,0,0,
 0,0xc0,0,0,2,0,0,0,2,0,0,0
};

static unsigned long carlink_word(const unsigned char *p){
 return (unsigned long)p[0]|((unsigned long)p[1]<<8)|
        ((unsigned long)p[2]<<16)|((unsigned long)p[3]<<24);
}

#ifdef IX35_CARLINK_VIDEO
#define CARLINK_STARTUP_MAX 49152UL
#define CAP_CARLINK_HEARTBEAT 0x00222038UL
#ifdef IX35_CARLINK_DISPLAY
#define CAP_CARLINK_VIDEO_CHUNK 0x0022203cUL
#define CARLINK_VIDEO_LIMIT 262144UL
#endif
static const unsigned char carlink_heartbeat[]={
 0xaa,0x55,0xaa,0x55,0,0,0,0,170,0,0,0,0x55,0xff,0xff,0xff
};
#else
#define CARLINK_STARTUP_MAX 4096UL
#endif
static int carlink_message_header(const unsigned char *p,unsigned long size){
 unsigned long limit=CARLINK_STARTUP_MAX;
 if(size!=16||carlink_word(p)!=0x55aa55aaUL||
    (carlink_word(p+8)^carlink_word(p+12))!=0xffffffffUL)return 0;
#ifdef IX35_CARLINK_DISPLAY
 /* Media metadata can include album art. Discard its payload in USB-sized
  * chunks without increasing the video or per-transfer buffer size. */
 if(carlink_word(p+8)==42)limit=524288UL;
 if(carlink_word(p+8)==6)limit=CARLINK_VIDEO_LIMIT;
#endif
 return carlink_word(p+4)<=limit;
}
#endif
