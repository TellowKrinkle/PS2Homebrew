#include <kernel.h>
#include <tamtypes.h>
#include <stdio.h>
#include <string.h>

#include <packet.h>
#include <stdlib.h>
#include <fcntl.h>
#include <iterator>
#include <zlib.h>

#include "defs.h"

static char* const vu1code = reinterpret_cast<char*>(0x11008000);
static char* const vu1data = reinterpret_cast<char*>(0x1100c000);

extern "C" {
	extern const char vubeg, vuend, vuatan, vuexp, vurcpr, vursqrt, vusin, vusqrt;
}

void dma_send_vif1(u128* begin, u128* end) {
	// Wait for previous DMA to complete
	while (*D1_CHCR & 0x100)
		;
	*D1_QWC = end - begin;
	*D1_MADR = (u32)begin;
	*D1_CHCR = 0x101;
}

static struct {
	u32 pad0[2] = { VIF1_NOP, VIF1_NOP };
	u32 itop;
	u32 unpack0;
	u32 data0[192 * 4];
	u32 pad1[3] = { VIF1_NOP, VIF1_NOP, VIF1_NOP };
	u32 unpack1;
	u32 data1[192 * 4];
	u32 pad2[3] = { VIF1_NOP, VIF1_NOP, VIF1_NOP };
	u32 unpack2;
	u32 data2[128 * 4];
} __attribute__((packed, aligned(16))) packet_upload_data;

static struct {
	u32 mscal;
	u32 pad[3] = { VIF1_NOP, VIF1_NOP, VIF1_NOP };
} __attribute__((packed, aligned(16))) packet_start;

static void vif1_send_data(const char *prog, u32 data) {
	packet_upload_data.itop = VIF1_ITOP(data);
	packet_upload_data.unpack0 = VIF1_UNPACK4X32(192, data);
	packet_upload_data.unpack1 = VIF1_UNPACK4X32(192, data + 192);
	packet_upload_data.unpack2 = VIF1_UNPACK4X32(128, data + 384);
	packet_start.mscal = VIF1_MSCAL((prog - &vubeg) / 8);
	FlushCache(0);
	dma_send_vif1((u128*)&packet_upload_data, (u128*)(&packet_upload_data + 1));
}

static void vif1_start_next(void) {
	dma_send_vif1((u128*)&packet_start, (u128*)(&packet_start + 1));
}

static void vu1_wait(void) {
	while (*VIF1_STAT & 3)
		;
	while (true) {
		u32 stat;
		asm volatile("cfc2 %[stat], $29\n\t" : [stat]"=r"(stat));
		if (!(stat & 0x100))
			break;
	}
}

static void copyResults(void* dst, const void* src) {
	asm volatile(
		".set noreorder      \n\t"
		"addiu $12, %[src], 8192\n"
		"0:                  \n\t"
		"lq  $8,    0(%[src])\n\t"
		"addiu %[dst], %[dst], 64\n\t"
		"lq  $9,   16(%[src])\n\t"
		"lq  $10,  32(%[src])\n\t"
		"lq  $11,  48(%[src])\n\t"
		"addiu %[src], %[src], 64\n\t"
		"sq  $8,  -64(%[dst])\n\t"
		"sq  $9,  -48(%[dst])\n\t"
		"sq  $10, -32(%[dst])\n\t"
		"bne %[src], $12, 0b \n\t"
		"sq  $11, -16(%[dst])\n\t"
		".set reorder        \n\t"

		: [dst]"+r"(dst), [src]"+r"(src)
		:: "memory", "8", "9", "10", "11", "12"
	);
}

static u32 fill(u32 beg) {
	for (u32 i = 0; i < sizeof(packet_upload_data.data0) / sizeof(u32); i++, beg++) {
		packet_upload_data.data0[i] = beg;
	}
	for (u32 i = 0; i < sizeof(packet_upload_data.data1) / sizeof(u32); i++, beg++) {
		packet_upload_data.data1[i] = beg;
	}
	for (u32 i = 0; i < sizeof(packet_upload_data.data2) / sizeof(u32); i++, beg++) {
		packet_upload_data.data2[i] = beg;
	}
	return beg;
}

static void run(u32 beg, u32 end, gzFile file, const char* prog) {
	static char download[8192] __attribute__((aligned(16)));
	u32 size = 8192;
	u32 buffer = 0;
	beg = fill(beg);
	vif1_send_data(prog, buffer);
	vif1_start_next();
	buffer ^= 512;
	beg = fill(beg);
	vif1_send_data(prog, buffer);
	while (beg != end) {
		buffer ^= 512;
		vu1_wait();
		copyResults(download, vu1data + buffer * 16);
		vif1_start_next();
		beg = fill(beg);
		vif1_send_data(prog, buffer);
		gzfwrite(download, size, 1, file);
		if ((beg & 0xffffff) == 0)
			printf("\t%08x\n", beg);
	}
	buffer ^= 512;
	vu1_wait();
	copyResults(download, vu1data + buffer * 16);
	vif1_start_next();
	gzfwrite(download, size, 1, file);
	buffer ^= 512;
	vu1_wait();
	copyResults(download, vu1data + buffer * 16);
	gzfwrite(download, size, 1, file);
}

static const struct {
	const char* name;
	const char* prog;
} programs[] = {
	"atan",  &vuatan,
	"exp",   &vuexp,
	"rcpr",  &vurcpr,
	"rsqrt", &vursqrt,
	"sin",   &vusin,
	"sqrt",  &vusqrt,
};

int main(int argc, const char* argv[]) {
	memcpy(vu1code, &vubeg, &vuend - &vubeg);
	FlushCache(0);
	for (const auto& prog : programs) {
		printf("Testing %s...\n", prog.name);
		char fname[64];
		snprintf(fname, sizeof(fname), "host:vu%s.bin.gz", prog.name);
		gzFile file = gzopen(fname, "wb1");
		run(0, 0, file, prog.prog);
		gzclose(file);
	}
	printf("Sleeping\n");
	SleepThread();
}
