// Modified in this repository: headless desktop-reference runner
// for Gearsystem (drhelius/Gearsystem, GPL-3.0), built against the
// pinned upstream core cloned under ignored work/gearsystem-emu.
// Diagnostic/visual reference only, like Stella for Atari: never
// GBA timing evidence. See docs/provenance/gearsystem-reference.md.
//
// Usage: gearsystem_reference <rom> <frames> <out.ppm> [keys]
//   keys: comma list of "first-last:mask" holds or "frame:mask"
//         taps (1 frame), mask bits are Gearsystem GS_Keys:
//         Up=0x01 Down=0x02 Left=0x04 Right=0x08
//         SMS Button1 (Key_1)=0x10 Button2 (Key_2)=0x20 Start/Pause=0x80
// Output: P6 PPM of the native packed framebuffer, plus one
// stdout line: gearsystem system=N w=W h=H active=x0,y0,x1,y1 region=R
// system: 0=SMS 1=GG 2=SG-1000 3=GG-in-SMS-mode (Gearsystem runtime info)

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include "GearsystemCore.h"

// The core's Log() references this flag, normally defined by the
// desktop application (platforms/shared/desktop/application.cpp,
// which we do not link): provide it here, logging stays enabled.
bool g_mcp_stdio_mode = false;

struct KeySpan {
	int first;
	int last;
	int mask;
};

static bool parse_keys(const char *s, std::vector<KeySpan> &out) {
	if (s == nullptr || *s == '\0')
		return true;
	std::string text(s);
	size_t pos = 0;
	while (pos < text.size()) {
		size_t comma = text.find(',', pos);
		std::string item = text.substr(pos, comma == std::string::npos ? std::string::npos : comma - pos);
		size_t colon = item.find(':');
		if (colon == std::string::npos)
			return false;
		std::string range = item.substr(0, colon);
		int mask = (int)strtol(item.substr(colon + 1).c_str(), nullptr, 0);
		size_t dash = range.find('-');
		int first = (int)strtol(range.c_str(), nullptr, 10);
		int last = first;
		if (dash != std::string::npos)
			last = (int)strtol(range.substr(dash + 1).c_str(), nullptr, 10);
		out.push_back({first, last, mask});
		if (comma == std::string::npos)
			break;
		pos = comma + 1;
	}
	return true;
}

int main(int argc, char **argv) {
	if (argc < 4) {
		fprintf(stderr, "usage: %s <rom> <frames> <out.ppm> [keys]\n", argv[0]);
		return 2;
	}
	const char *rom_path = argv[1];
	int frames = atoi(argv[2]);
	const char *out_path = argv[3];
	std::vector<KeySpan> keys;
	if (argc > 4 && !parse_keys(argv[4], keys)) {
		fprintf(stderr, "invalid key list: %s\n", argv[4]);
		return 2;
	}

	FILE *f = fopen(rom_path, "rb");
	if (f == nullptr) {
		fprintf(stderr, "cannot open ROM: %s\n", rom_path);
		return 2;
	}
	fseek(f, 0, SEEK_END);
	long size = ftell(f);
	fseek(f, 0, SEEK_SET);
	if (size < 0) {
		fprintf(stderr, "cannot size ROM: %s\n", rom_path);
		fclose(f);
		return 2;
	}
	std::vector<u8> rom((size_t)size);
	if (size > 0 && fread(rom.data(), 1, (size_t)size, f) != (size_t)size) {
		fprintf(stderr, "short read on ROM: %s\n", rom_path);
		fclose(f);
		return 2;
	}
	fclose(f);

	GearsystemCore core;
	core.Init(GS_PIXEL_RGBA8888);
	Cartridge::ForceConfiguration force_cfg;
	memset(&force_cfg, 0, sizeof(force_cfg));
	Cartridge::ForceConfiguration *force_ptr = nullptr;
	if (getenv("GEARSYSTEM_FORCE_EEPROM") != nullptr) {
		// Test hook: force the EEPROM 93C46 mapper (upstream detects
		// it by CRC database only, so homebrew test ROMs need this).
		force_cfg.type = Cartridge::CartridgeEeprom93C46Mapper;
		force_cfg.system = Cartridge::CartridgeGG2ASIC;
		force_ptr = &force_cfg;
	}
	if (!core.LoadROMFromBuffer(rom.data(), (int)rom.size(), force_ptr, rom_path)) {
		fprintf(stderr, "Gearsystem failed to load ROM: %s\n", rom_path);
		return 1;
	}

	if (getenv("GEARSYSTEM_TRACE") != nullptr) {
		TraceLogger *tl = core.GetTraceLogger();
		tl->SetCapacity(0x100000);
		tl->SetEnabledFlags(0xFFFFFFFF);
		tl->SetEventFilter(TRACE_CPU, 0xFFFFFFFF);
		tl->SetEventFilter(TRACE_VDP, 0xFFFFFFFF);
	}
	const int max_pixels = GS_RESOLUTION_MAX_WIDTH_WITH_OVERSCAN * GS_RESOLUTION_MAX_HEIGHT_WITH_OVERSCAN;
	std::vector<u8> fb((size_t)max_pixels * 4, 0);
	std::vector<s16> audio(8192, 0);
	std::vector<s16> *wav_samples = nullptr;
	std::vector<s16> wav_storage;
	if (getenv("GEARSYSTEM_DUMP_WAV") != nullptr) {
		wav_samples = &wav_storage;
	}
	const int key_bits[7] = {Key_Up, Key_Down, Key_Left, Key_Right, Key_1, Key_2, Key_Start};
	int cur_mask = 0;
	for (int frame = 0; frame < frames; frame++) {
		int want = 0;
		for (const KeySpan &k : keys) {
			if (frame >= k.first && frame <= k.last)
				want |= k.mask;
		}
		if (want != cur_mask) {
			for (int b : key_bits) {
				if ((want & b) && !(cur_mask & b))
					core.KeyPressed(Joypad_1, (GS_Keys)b);
				else if (!(want & b) && (cur_mask & b))
					core.KeyReleased(Joypad_1, (GS_Keys)b);
			}
			cur_mask = want;
		}
		int samples = 0;
		core.RunToVBlank(fb.data(), audio.data(), &samples);
		if (wav_samples != nullptr) {
			for (int i = 0; i < samples; i++) {
				wav_samples->push_back(audio[(size_t)i * 2 + 0]);
				wav_samples->push_back(audio[(size_t)i * 2 + 1]);
			}
		}
	}

	if (getenv("GEARSYSTEM_DUMP_VRAM") != nullptr) {
		u8 *vram = core.GetVideo()->GetVRAM();
		FILE *vf = fopen(getenv("GEARSYSTEM_DUMP_VRAM"), "wb");
		if (vf == nullptr) {
			fprintf(stderr, "cannot write VRAM dump: %s\n", getenv("GEARSYSTEM_DUMP_VRAM"));
			return 2;
		}
		fwrite(vram, 1, 0x4000, vf);
		fclose(vf);
		u8 *cram = core.GetVideo()->GetCRAM();
		fprintf(stderr, "CRAM[0..3]=%02x %02x %02x %02x CRAM[16..17]=%02x %02x\n", cram[0],cram[1],cram[2],cram[3],cram[16],cram[17]);
	}
	if (getenv("GEARSYSTEM_TRACE") != nullptr) {
		TraceLogger *tl = core.GetTraceLogger();
		fprintf(stderr, "trace count=%u\n", tl->GetCount());
		int want_pc = getenv("GEARSYSTEM_TRACE_PC") ? atoi(getenv("GEARSYSTEM_TRACE_PC")) : -1;
		for (u32 i = 0; i < tl->GetCount(); i++) {
			const GS_Trace_Entry &e = tl->GetEntry(i);
			if (e.type == TRACE_CPU && e.cpu.pc >= 0x0B30 && e.cpu.pc <= 0x0B60)
				fprintf(stderr, "CPUH pc=%04x hl=%04x af=%04x\n", e.cpu.pc, e.cpu.hl, e.cpu.af);
			else if (e.type == TRACE_VDP && e.vdp.event >= TRACE_VDP_SPRITE_OVERFLOW && e.vdp.event <= TRACE_VDP_SPRITE_COLLISION)
				fprintf(stderr, "VDP-SPR ev=%d raw=%02x addr=%04x line=%d\n", e.vdp.event, e.vdp.raw, e.vdp.address, e.vdp.line);
			else if (e.type == TRACE_CPU && (want_pc < 0 || (int)e.cpu.pc == want_pc))
				fprintf(stderr, "CPU pc=%04x hl=%04x af=%04x bc=%04x de=%04x\n", e.cpu.pc, e.cpu.hl, e.cpu.af, e.cpu.bc, e.cpu.de);
		}
	}
	if (getenv("GEARSYSTEM_DUMP_RAM") != nullptr) {
		const char *spec = getenv("GEARSYSTEM_DUMP_RAM");
		unsigned addr = (unsigned)strtoul(spec, nullptr, 16);
		fprintf(stderr, "RAM[%04x]=%02x RAM[%04x]=%02x\n", addr, core.GetMemory()->Read((u16)addr), addr + 1, core.GetMemory()->Read((u16)(addr + 1)));
	}
	if (wav_samples != nullptr) {
		// Gearsystem output sample rate: 44100 Hz stereo s16 (core default).
		FILE *wf = fopen(getenv("GEARSYSTEM_DUMP_WAV"), "wb");
		if (wf == nullptr) {
			fprintf(stderr, "cannot write WAV dump: %s\n", getenv("GEARSYSTEM_DUMP_WAV"));
			return 2;
		}
		uint32_t data_bytes = (uint32_t)(wav_samples->size() * 2);
		fwrite("RIFF", 1, 4, wf);
		uint32_t riff_size = 36 + data_bytes;
		fwrite(&riff_size, 4, 1, wf);
		fwrite("WAVEfmt ", 1, 8, wf);
		uint32_t fmt_size = 16;
		fwrite(&fmt_size, 4, 1, wf);
		uint16_t audio_fmt = 1, channels = 2;
		fwrite(&audio_fmt, 2, 1, wf);
		fwrite(&channels, 2, 1, wf);
		uint32_t sample_rate = 44100;
		fwrite(&sample_rate, 4, 1, wf);
		uint32_t byte_rate = sample_rate * channels * 2;
		fwrite(&byte_rate, 4, 1, wf);
		uint16_t block_align = channels * 2, bits = 16;
		fwrite(&block_align, 2, 1, wf);
		fwrite(&bits, 2, 1, wf);
		fwrite("data", 1, 4, wf);
		fwrite(&data_bytes, 4, 1, wf);
		fwrite(wav_samples->data(), 2, wav_samples->size(), wf);
		fclose(wf);
		fprintf(stderr, "wav: %zu frames (44100 Hz stereo)\n", wav_samples->size() / 2);
	}
	GS_RuntimeInfo info;
	memset(&info, 0, sizeof(info));
	core.GetRuntimeInfo(info);
	const char *system_name = info.system_type == 1 ? "GG" :
	                          info.system_type == 2 ? "SG-1000" :
	                          info.system_type == 3 ? "GG-SMS-mode" : "SMS";
	printf("gearsystem system=%d (%s) w=%d h=%d active=%d,%d,%d,%d region=%s\n",
	       info.system_type, system_name, info.screen_width, info.screen_height,
	       info.active_region[0], info.active_region[1], info.active_region[2], info.active_region[3],
	       info.region == Region_PAL ? "PAL" : "NTSC");

	FILE *out = fopen(out_path, "wb");
	if (out == nullptr) {
		fprintf(stderr, "cannot open output: %s\n", out_path);
		return 2;
	}
	fprintf(out, "P6\n%d %d\n255\n", info.screen_width, info.screen_height);
	int pixels = info.screen_width * info.screen_height;
	for (int i = 0; i < pixels; i++) {
		fputc(fb[(size_t)i * 4 + 0], out);
		fputc(fb[(size_t)i * 4 + 1], out);
		fputc(fb[(size_t)i * 4 + 2], out);
	}
	fclose(out);
	return 0;
}
