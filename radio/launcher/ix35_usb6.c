/* Share V5's observer and V4's read-only ROM parser. Never activate USB drivers. */
#define IX35_V6
#define num scan_num
#include "ix35_usb4.c"
#undef num
#include "ix35_usb5.c"
