#include <mgba/core/core.h>
#include <mgba/core/log.h>
#include <mgba/internal/gba/gba.h>
#include <mgba-util/vfs.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
extern uint8_t *edm_card, edm_sram[]; extern uint32_t edm_card_sectors, edm_bad, edm_reads, edm_writes, edm_failread; extern uint32_t edm_secs; extern int edm_sealed, edm_hard;
void edm_attach(struct GBA*, const uint8_t *, size_t);
static void quiet(struct mLogger *l, int c, enum mLogLevel lv, const char *f, va_list a) { (void)l;(void)c; if (lv & (mLOG_FATAL)) { vfprintf(stderr, f, a); fputc('\n', stderr); } }
static mColor fb[240*160];
static void shot(const char *n) { FILE *f = fopen(n, "wb"); fprintf(f, "P6 240 160 255\n"); for (int i = 0; i < 240*160; i++) fwrite(&fb[i], 1, 3, f); fclose(f); }
/* run boot.gba card.img sram.bin script... ; script: key:frames  -:frames  shot:name  failread:sector */
static void step(struct mCore *core) { core->runFrame(core); if (edm_hard) { edm_hard = 0; fprintf(stderr, "HardReset sealed=%d\n", edm_sealed); core->reset(core); } }
int main(int c, char **v) {
	static struct mLogger lg = { .log = quiet }; mLogSetDefaultLogger(&lg);
	FILE *f = fopen(v[1], "rb"); static uint8_t rom[131072]; size_t n = fread(rom, 1, sizeof rom, f); fclose(f);
	f = fopen(v[2], "rb"); fseek(f, 0, SEEK_END); long sz = ftell(f); rewind(f); edm_card = malloc(sz); fread(edm_card, 1, sz, f); fclose(f); edm_card_sectors = sz / 512;
	memset(edm_sram, 0xFF, 262144); if ((f = fopen(v[3], "rb"))) { fread(edm_sram, 1, 262144, f); fclose(f); }
	struct mCore *core = mCoreFindVF(VFileFromConstMemory(rom, n)); core->init(core); mCoreInitConfig(core, 0);
	core->setVideoBuffer(core, fb, 240); core->loadROM(core, VFileFromConstMemory(rom, n));
	edm_attach(core->board, rom, n); core->reset(core); ((struct GBA*)core->board)->memory.hw.gpioBase = (uint16_t*)((uint8_t*)((struct GBA*)core->board)->memory.rom + 0xC4);
	static const char *kn[] = { "a","b","select","start","right","left","up","down","r","l" }; int fr = 0;
	for (int i = 4; i < c; i++) {
		char *p = strchr(v[i], ':'); *p++ = 0;
		if (!strcmp(v[i], "mark")) { printf("%-10s frame %5d  opens %5u  sectors %6u  writes %4u\n", p, fr, edm_reads, edm_secs, edm_writes); continue; }
		if (!strcmp(v[i], "shot")) { char q[99]; snprintf(q, 99, "%s.ppm", p); shot(q); continue; } if (!strcmp(v[i], "failread")) { edm_failread = atoi(p); continue; }
		int k = 0; for (int j = 0; j < 10; j++) if (!strcmp(v[i], kn[j])) k = 1 << j;
		if (!strcmp(v[i], "untilseal")) { int s = edm_sealed, m = atoi(p), j = 0; while (edm_sealed == s && j++ < m) { core->setKeys(core, 0); step(core); fr++; } printf("seal after %d frames (%s)\n", j, edm_sealed > s ? "yes" : "NO"); continue; }
		for (int m = atoi(p); m--; fr++) { core->setKeys(core, k); step(core); }
		if (k) for (int m = 4; m--; fr++) { core->setKeys(core, 0); step(core); }
	}
	struct ARMCore *cpu = core->cpu; printf("frames %d pc=%08x bad=%u reads=%u writes=%u\n", fr, cpu->gprs[15], edm_bad, edm_reads, edm_writes);
	f = fopen(v[2], "wb"); fwrite(edm_card, 1, sz, f); fclose(f); f = fopen(v[3], "wb"); fwrite(edm_sram, 1, 262144, f); fclose(f); return edm_bad != 0;
}
