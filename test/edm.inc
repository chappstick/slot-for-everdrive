/* Behavioural model of the EverDrive GBA Mini, from Warp Drive's hardware notes and driver. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <mgba/internal/gba/cart/gpio.h>
int edm_on; uint8_t *edm_card; uint32_t edm_card_sectors; uint8_t edm_sram[0x40000];
uint32_t edm_secs, edm_bad, edm_reads, edm_writes, edm_failread; int edm_sealed; uint16_t edm_cfg = 3;
static int keyed, ie_warn; static uint16_t sdcfg;
#define BAD(...) do { edm_bad++; if (edm_bad < 30) { fprintf(stderr, "EDM: " __VA_ARGS__); fputc('\n', stderr); } } while (0)
/* command line */
static uint8_t cs = 0xFF, cq[600]; static int cqh, cqt; static uint64_t cin; static int cbits = -1;
static int app, ready_polls, stream; /* 0 none 1 read 2 write */ static uint32_t sec; static uint8_t rb[512]; static int rpos = -1;
static int busy_clk; static uint32_t ds = 0xFFFFFFFF; static uint8_t dq[64]; static int dqh, dqt;
static uint8_t wb[520]; static int wn = -1; /* nibbles since start token */ static uint8_t crcram[512]; static int crcpos;
static uint8_t crc7(const uint8_t *p, int n) { unsigned c = 0; while (n--) { unsigned b = *p++; for (int k = 0; k < 8; k++, b <<= 1) { unsigned t = ((b >> 7) ^ (c >> 6)) & 1; c = (c << 1) & 0x7F; if (t) c ^= 9; } } return c << 1 | 1; }
static void resp(const uint8_t *p, int n) { cqh = cqt = 0; for (int i = 0; i < 12; i++) cq[cqt++] = 1; for (int i = 0; i < n * 8; i++) cq[cqt++] = p[i / 8] >> (7 - i % 8) & 1; }
static void r1(int idx, uint32_t v) { uint8_t r[6] = { idx, v >> 24, v >> 16, v >> 8, v }; r[5] = crc7(r, 5); resp(r, 6); }
static void command(uint64_t c) {
	uint8_t f[6]; for (int i = 0; i < 6; i++) f[i] = c >> (40 - 8 * i);
	int idx = f[0] & 63; uint32_t a = (uint32_t) f[1] << 24 | f[2] << 16 | f[3] << 8 | f[4];
	if (crc7(f, 5) != f[5]) { BAD("CMD%d bad CRC", idx); return; }
	int wasapp = app; app = 0; cqh = cqt = 0;
	uint8_t r2[17] = { 0x3F, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 0 }; r2[16] = crc7(r2 + 1, 15);
	if (stream && idx != 12 && idx != 0) BAD("CMD%d with open stream", idx);
	static int strict = -1; if (strict < 0) { strict = getenv("EDM_STRICT") != 0; if (strict) stream = 1; }
	static int idle_ok; if (strict && idx == 0 && a) return; if (idx == 0) idle_ok = 1; if (strict && !idle_ok && idx != 12) return;
	static int inits; if (idx == 0) inits++;
	if (getenv("EDM_BAD") && inits <= atoi(getenv("EDM_BAD")) && idx == (getenv("EDM_CMD") ? atoi(getenv("EDM_CMD")) : 55)) return;
	switch (idx) {
	case 0: stream = 0; ready_polls = 0; break;
	case 8: r1(8, a); break;
	case 55: app = 1; r1(55, 0x120); break;
	case 41: { uint8_t r[6] = { 0x3F, ++ready_polls > (getenv("EDM_SLOW") ? atoi(getenv("EDM_SLOW")) : 3) ? 0xC0 : 0x40, 0xFF, 0x80, 0, 0xFF }; resp(r, 6); break; }
	case 2: case 9: resp(r2, 17); break;
	case 3: r1(3, 0x12340500); break;
	case 7: if (a) r1(7, 0x700); break;
	case 6: if (!wasapp || a != 2) BAD("CMD6"); r1(6, 0x920); break;
	case 18: stream = 1; sec = a; rpos = -1; edm_reads++; r1(18, 0x900); if (a >= edm_card_sectors) BAD("read past end %u", a); break;
	case 25: stream = 2; sec = a; wn = -1; edm_writes++; r1(25, 0x900); if (a >= edm_card_sectors) BAD("write past end %u", a); break;
	case 12: if (!stream) break; if (stream == 2) busy_clk = 200; stream = 0; r1(12, 0x900); break;
	default: BAD("CMD%d unsupported", idx);
	}
}
static void cclk(int bit) { /* host drives (0/1) or listens (-1) */
	int in = 1; if (cqh < cqt) in = cq[cqh++];
	cs = cs << 1 | in;
	if (bit < 0) return;
	if (cbits < 0) { if (bit == 0) { cbits = 1; cin = 0; } return; }
	cin = cin << 1 | bit; if (++cbits == 48) { cbits = -1; command(cin); }
}
static uint16_t crc16(const uint8_t *p, int n) { unsigned c = 0; while (n--) { c ^= *p++ << 8; for (int k = 0; k < 8; k++) c = c & 0x8000 ? c << 1 ^ 0x1021 : c << 1; c &= 0xFFFF; } return c; }
static void dnib(int out) {
	int in = 15; if (dqh < dqt) in = dq[dqh++]; else if (busy_clk) { busy_clk--; in = 14; }
	ds = ds << 4 | in;
	if (out < 0 || stream != 2) return;
	if (wn < 0) { if (out == 0) wn = 0; return; }
	if (wn < 1024) wb[wn / 2] = wn & 1 ? wb[wn / 2] | out : out << 4; else { int k = wn - 1024; wb[512 + k / 2] = k & 1 ? wb[512 + k / 2] | out : out << 4; }
	if (++wn < 1040) return;
	wn = -1; int ok = 1; uint8_t lane[4][128] = {{0}}; uint16_t got[4] = {0};
	for (int i = 0; i < 1024; i++) { int v = i & 1 ? wb[i / 2] & 15 : wb[i / 2] >> 4; for (int l = 0; l < 4; l++) lane[l][i / 8] |= (v >> l & 1) << (7 - i % 8); }
	for (int i = 0; i < 16; i++) { int v = i & 1 ? wb[512 + i / 2] & 15 : wb[512 + i / 2] >> 4; for (int l = 0; l < 4; l++) got[l] = got[l] << 1 | (v >> l & 1); }
	for (int l = 0; l < 4; l++) if (crc16(lane[l], 128) != got[l]) ok = 0;
	if (!ok) BAD("write CRC sector %u", sec);
	if (ok && sec < edm_card_sectors) memcpy(edm_card + (size_t) sec * 512, wb, 512);
	sec++; dqh = dqt = 0; uint8_t s[] = { 15, 15, 14, ok ? 14 : 15, ok ? 15 : 14, ok ? 14 : 15, 15 }; memcpy(dq, s, 7); dqt = 7; busy_clk = 60;
}
static int clocks(void) { return 1 << (sdcfg >> 1 & 3); }
static unsigned reg_rd(unsigned r) {
	switch (r) {
	case 1: return rpos == -2 ? 2 : 0;
	case 8: { unsigned v = cs; for (int i = clocks(); i--;) cclk(-1); return v; }
	case 10: return cs;
	case 9:
		if (sdcfg & 8) { if (stream != 1) { rpos = -2; return 0; } if (edm_failread && sec == edm_failread) { rpos = -2; return 0; }
			memcpy(rb, edm_card + (size_t) (sec % edm_card_sectors) * 512, 512); sec++; edm_secs++; rpos = 0; return 0; }
		{ unsigned v = ds & 0xFFFF; for (int i = clocks(); i--;) dnib(-1); return v; }
	case 11: { unsigned v = crcram[crcpos & 511] | crcram[(crcpos + 1) & 511] << 8; crcpos += 2; return v; }
	default: return 0;
	}
}
static void rom_window(struct GBA* gba) { (void) gba; }
static void reg_wr(struct GBA* gba, unsigned r, unsigned v) {
	if (r == 0x5A) { keyed = v == 0xA5; return; }
	if (!keyed) { BAD("register %x written while locked", r); return; }
	switch (r) {
	case 0: if ((edm_cfg & 1) && !(v & 1)) { edm_sealed++; keyed = 0; fprintf(stderr, "EDM: sealed cfg=%04x stream=%d\n", v, stream); }
		if ((v & 0x200) && !(edm_cfg & 0x200)) GBAHardwareInitRTC(&gba->memory.hw);
		edm_cfg = v; if (!(v & 2)) BAD("PSRAM unmapped"); break;
	case 8: for (int i = 0; i < clocks(); i++) cclk(v >> (7 - i) & 1); break;
	case 9: { int n = clocks(); int nib[8] = { v >> 4 & 15, v & 15, v >> 12 & 15, v >> 8 & 15, 15, 15, 15, 15 };
		if (n == 4 && wn >= 0 && wn < 1024) for (int i = 0; i < 4; i++) { int k = wn + i; for (int l = 0; l < 4; l++) { uint8_t *p = &crcram[l * 128 + k / 8]; int s = 7 - k % 8; *p = (*p & ~(1 << s)) | (nib[i] >> l & 1) << s; } }
		for (int i = 0; i < n; i++) dnib(nib[i]); break; }
	case 10: sdcfg = v; break;
	case 11: crcpos = 0; break;
	default: BAD("register %x", r);
	}
}
/* save chips, all backed by the battery SRAM */
static int fst, fbank, ferase, fprog, fbk;
static uint8_t sav_rd(uint32_t a) {
	a &= 0xFFFF; int t = edm_cfg & 0x70;
	if (t == 0x20) return edm_sram[(edm_cfg >> 7 & 3) * 65536 + a];
	if (t == 0x40 || t == 0x50) return edm_sram[(t == 0x50 ? fbank : 0) * 65536 + a];
	return 0xFF;
}
static void sav_wr(uint32_t a, uint8_t v) {
	a &= 0xFFFF; int t = edm_cfg & 0x70;
	if (t == 0x20) { edm_sram[(edm_cfg >> 7 & 3) * 65536 + a] = v; return; }
	if (t != 0x40 && t != 0x50) return;
	if (fprog) { fprog = 0; edm_sram[(t == 0x50 ? fbank : 0) * 65536 + a] &= v; return; }
	if (fbk) { fbk = 0; fbank = v & 1; return; }
	if (fst == 0 && a == 0x5555 && v == 0xAA) { fst = 1; return; }
	if (fst == 1 && a == 0x2AAA && v == 0x55) { fst = 2; return; }
	if (fst == 2 && a == 0x5555) { fst = 0; if (v == 0xA0) fprog = 1; else if (v == 0xB0) fbk = 1; else if (v == 0x80) ferase = 1; else if (v == 0x10 && ferase) { memset(edm_sram, 0xFF, 131072); ferase = 0; } return; }
	fst = 0;
}
static uint8_t es[100]; static int en, er = -1; static unsigned ea;
static void eep_wr(int bit, int last) {
	if (en < 100) es[en++] = bit;
	if (!last) return;
	int ab = en == 9 || en == 73 ? 6 : en == 17 || en == 81 ? 14 : 0;
	if (!ab || !es[0]) { BAD("EEPROM frame %d bits", en); en = 0; return; }
	ea = 0; for (int i = 0; i < ab; i++) ea = ea << 1 | es[2 + i]; ea &= 1023;
	if (es[1]) er = 0; else for (int i = 0; i < 64; i++) edm_sram[ea * 64 + i] = 0xFE | es[2 + ab + i];
	en = 0;
}
static int eep_rd(void) { if (er < 0) return 1; int v = er < 4 ? 0 : edm_sram[ea * 64 + er - 4] & 1; if (++er == 68) er = -1; return v; }
/* returns 1 if handled */
static uint32_t lat; static int latreg;
static int edm_load(struct ARMCore* cpu, uint32_t a, int size, uint32_t *v) {
	struct GBA* gba = (struct GBA*) cpu->master; unsigned reg = a >> 24;
	if (reg == 14 || reg == 15) { *v = sav_rd(a); if (size > 1) *v |= *v << 8; if (size > 2) *v |= *v << 16; return 1; }
	if ((edm_cfg & 0x70) == 0x10 && (((edm_cfg & 1) && a >= 0x09FE0000 && a < 0x0A000000) || (!(edm_cfg & 1) && reg == 13))) { if (size == 4) { *v = 0; return 1; } *v = eep_rd(); return 1; }
	if ((edm_cfg & 1) && a >= 0x09FC0000 && a < 0x09FE0000) {
		if (size == 4) { *v = 0; return 1; } /* emulator DMA prefetch: no bus cycle */
		unsigned r = (a - 0x09FC0000) >> 1;
		if (gba->performingDMA) { if (a == lat + 2 || (a == lat && latreg == 9)) r = latreg; else latreg = r; lat = a; } else lat = 0;
		if (gba->performingDMA && r == 9 && !(sdcfg & 0) && rpos >= 0) { *v = rb[rpos] | rb[rpos + 1] << 8; if (getenv("EDM_NOISE") && !(rand() % atoi(getenv("EDM_NOISE")))) *v ^= 0x10; rpos += 2; if (rpos == 512) { rpos = -1; lat = 0; } return 1; }
		if (gba->performingDMA && r == 9) { BAD("DMA read without token"); *v = 0; return 1; }
		*v = reg_rd(r); if (size == 1) BAD("byte register read"); return 1;
	}
	if ((edm_cfg & 0x400) && reg >= 8 && reg < 14) { uint8_t *p = (uint8_t *) gba->memory.rom + ((a & 0xFFFFFF) + 0x1000000); *v = size == 1 ? p[0] : size == 2 ? *(uint16_t *) p : *(uint32_t *) p; return 1; }
	return 0;
}
static int edm_store(struct ARMCore* cpu, uint32_t a, int size, uint32_t v) {
	struct GBA* gba = (struct GBA*) cpu->master; unsigned reg = a >> 24;
	if (reg >= 14) { sav_wr(a, v); return 1; }
	if (size == 1) { BAD("byte write to PSRAM %08x pc=%08x", a, cpu->gprs[15]); return 1; }
	if (size == 4) { edm_store(cpu, a & ~3, 2, v & 0xFFFF); edm_store(cpu, (a & ~3) + 2, 2, v >> 16); return 1; }
	if ((edm_cfg & 0x70) == 0x10 && (((edm_cfg & 1) && a >= 0x09FE0000 && a < 0x0A000000) || (!(edm_cfg & 1) && reg == 13))) { eep_wr(v & 1, gba->memory.dma[3].nextCount == 1); return 1; }
	if (a >= 0x09FC0000 && a < 0x09FE0000 && ((edm_cfg & 1) || a == 0x09FC00B4)) { reg_wr(gba, (a - 0x09FC0000) >> 1, v & 0xFFFF); return 1; }
	if ((edm_cfg & 0x200) && a >= 0x080000C4 && a < 0x080000CA) { GBAHardwareGPIOWrite(&gba->memory.hw, a & 0xFF, v); return 1; }
	if (!(edm_cfg & 4)) return 1; /* write-protected */
	uint32_t o = (a & 0x1FFFFFE); if (edm_cfg & 0x400) o = (a & 0xFFFFFE) + 0x1000000;
	if ((edm_cfg & 1) && !(edm_cfg & 0x400) && o >= 0x1FC0000) return 1;
	*(uint16_t *) ((uint8_t *) gba->memory.rom + o) = v; return 1;
}
void edm_attach(struct GBA* gba, const uint8_t *first, size_t n) {
	uint8_t *p = malloc(0x2000000 + 64); for (size_t i = 0; i < 0x2000000; i++) p[i] = (i * 167 + 13) >> 3; memcpy(p, first, n);
	gba->memory.rom = (uint32_t *) p; gba->memory.romSize = 0x2000000; gba->memory.romMask = 0x1FFFFFF;
	gba->memory.hw.gpioBase = (uint16_t *) (p + 0xC4); edm_on = 1; edm_cfg = 3; keyed = 0; edm_sealed = 0; stream = 0; rpos = -1; wn = -1; cbits = -1; en = 0; er = -1; fst = fbank = ferase = fprog = fbk = 0; busy_clk = 0; dqh = dqt = 0;
}
