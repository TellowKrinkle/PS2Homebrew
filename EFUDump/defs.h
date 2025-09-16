// Taken from the debug ps2_screenshot source

#define D1_CHCR             ((volatile unsigned int *)(0x10009000))
#define D1_MADR             ((volatile unsigned int *)(0x10009010))
#define D1_QWC              ((volatile unsigned int *)(0x10009020))
#define D1_TADR             ((volatile unsigned int *)(0x10009030))
#define D1_ASR0             ((volatile unsigned int *)(0x10009040))
#define D1_ASR1             ((volatile unsigned int *)(0x10009050))

#define VIF1_STAT           ((volatile u32 *)(0x10003c00))
#define VIF1_STAT_FDR       (1<< 23)
#define VIF1_MSKPATH3(mask) ((u32)(mask) | ((u32)0x06 << 24))
#define VIF1_NOP            0
#define VIF1_FLUSHA         (((u32)0x13 << 24))
#define VIF1_FLUSHE         (((u32)0x10 << 24))
#define VIF1_DIRECT(count)  ((u32)(count) | ((u32)(0x50) << 24))
#define VIF1_FIFO           ((volatile u128 *)(0x10005000))
#define VIF1_MSCAL(addr)    ((u32)(addr) | (0x14 << 24))
#define VIF1_UNPACK4X32(count, addr) ((0x6C << 24) | ((u32)(count) << 16) | (addr))
#define VIF1_ITOP(addr)     ((0x04 << 24) | ((addr) & 0x3ff))
#define VIF1_MARK(val)      ((0x07 << 24) | ((val) & 0xffff))
#define MAKE_U128(a, b, c, d) ((u128)(a) | ((u128)(b) << 32) | ((u128)(c) << 64) | ((u128)(d) << 96))
