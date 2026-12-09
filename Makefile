# Stronghold (1993, SSI) — Phase 1 Borland C++ 3.1 / TASM Build & Verification Harness
# Compiles/assembles reconstructed modules headlessly in DOSBox-X and verifies
# masked machine-code bytes against original/STRONG.EXE.

BCC    := tools/bcc31.sh
DIFF   := python3 tools/diff_obj.py
EXE    := original/STRONG.EXE
SEGMAP := docs/segment_map.json
CFLAGS := -ml -2 -Y -G -c -IC:\INCLUDE -ID:\INCLUDE -nC:\BUILD
RFLAGS := -ml -2 -G -c -IC:\INCLUDE -ID:\INCLUDE -nC:\BUILD
AFLAGS := /ml /m2

.PHONY: all verify verify-data link run play clean \
        verify-res00 verify-main verify-res02 verify-res03 \
        verify-ovr00 verify-ovr01 verify-ovr02 verify-ovr03 verify-ovr04 \
        verify-ovr06 verify-ovr07 verify-ovr08 verify-ovr09 verify-ovr10 \
        verify-ovr11 verify-ovr12 verify-ovr13 verify-ovr14 verify-ovr15 verify-ovr16 verify-ovr17 verify-ovr18 verify-ovr19 verify-ovr20 verify-ovr21 verify-ovr22 verify-ovr23 \
        verify-ovr24 verify-ovr25 verify-ovr26 verify-ovr27 verify-ovr28 verify-ovr29 verify-ovr30 verify-ovr31 verify-ovr32 \
        verify-ovr33 verify-ovr34 verify-ovr35 verify-ovr36 verify-ovr37 verify-ovr38 verify-ovr39 \
        verify-ovr40 verify-ovr41 verify-ovr42 verify-ovr43 \
        verify-ovr44 verify-ovr45 verify-ovr46 verify-ovr47 verify-ovr48 verify-ovr49 verify-ovr50

OBJS := build/RES00.OBJ build/MAIN.OBJ build/RES02.OBJ build/RES03.OBJ \
        build/GLOBALS.OBJ build/FARBSS.OBJ \
        build/DAT12.OBJ build/DAT13.OBJ build/DAT15.OBJ build/DAT16.OBJ build/DAT18.OBJ \
        build/OVR00.OBJ build/OVR01.OBJ build/OVR02.OBJ build/OVR03.OBJ build/OVR04.OBJ \
        build/OVR06.OBJ build/OVR07.OBJ build/OVR08.OBJ build/OVR09.OBJ build/OVR10.OBJ \
        build/OVR11.OBJ build/OVR12.OBJ build/OVR13.OBJ build/OVR14.OBJ build/OVR15.OBJ build/OVR16.OBJ build/OVR17.OBJ build/OVR18.OBJ build/OVR19.OBJ build/OVR20.OBJ build/OVR21.OBJ build/OVR22.OBJ build/OVR23.OBJ \
        build/OVR24.OBJ build/OVR25.OBJ build/OVR26.OBJ build/OVR27.OBJ build/OVR28.OBJ build/OVR29.OBJ build/OVR30.OBJ build/OVR31.OBJ build/OVR32.OBJ \
        build/OVR33.OBJ build/OVR34.OBJ build/OVR35.OBJ build/OVR36.OBJ build/OVR37.OBJ build/OVR38.OBJ build/OVR39.OBJ \
        build/OVR40.OBJ build/OVR41.OBJ build/OVR42.OBJ build/OVR43.OBJ \
        build/OVR44.OBJ build/OVR45.OBJ build/OVR46.OBJ build/OVR47.OBJ build/OVR48.OBJ build/OVR49.OBJ build/OVR50.OBJ

all: verify

# --- Resident modules (seg[0..3]) ---
build/RES00.OBJ: src/res00.asm
	$(BCC) 'TASM $(AFLAGS) C:\SRC\RES00.ASM C:\BUILD\RES00.OBJ'

build/MAIN.OBJ: src/main.c include/strong.h include/globals.h
	$(BCC) 'BCC $(RFLAGS) C:\SRC\MAIN.C'

build/RES02.OBJ: src/res02.asm
	$(BCC) 'TASM $(AFLAGS) C:\SRC\RES02.ASM C:\BUILD\RES02.OBJ'

build/RES03.OBJ: src/res03.c include/strong.h include/globals.h
	$(BCC) 'BCC $(RFLAGS) C:\SRC\RES03.C'

# --- Static data & DGROUP modules (seg[6..19], seg[80]) ---
build/GLOBALS.OBJ: src/globals.c include/strong.h include/globals.h
	$(BCC) 'BCC $(RFLAGS) C:\SRC\GLOBALS.C'

build/FARBSS.OBJ: src/farbss.c include/strong.h include/globals.h
	$(BCC) 'BCC $(RFLAGS) C:\SRC\FARBSS.C'

build/DAT12.OBJ: src/dat12.c include/strong.h include/globals.h
	$(BCC) 'BCC $(RFLAGS) C:\SRC\DAT12.C'

build/DAT13.OBJ: src/dat13.c include/strong.h include/globals.h
	$(BCC) 'BCC $(RFLAGS) C:\SRC\DAT13.C'

build/DAT15.OBJ: src/dat15.c include/strong.h include/globals.h
	$(BCC) 'BCC $(RFLAGS) C:\SRC\DAT15.C'

build/DAT16.OBJ: src/dat16.c include/strong.h include/globals.h
	$(BCC) 'BCC $(RFLAGS) C:\SRC\DAT16.C'

build/DAT18.OBJ: src/dat18.c include/strong.h include/globals.h
	$(BCC) 'BCC $(RFLAGS) C:\SRC\DAT18.C'

# --- Overlay modules (OVR_00..OVR_50) ---
build/OVR00.OBJ: src/ovr00.asm
	$(BCC) 'TASM $(AFLAGS) C:\SRC\OVR00.ASM C:\BUILD\OVR00.OBJ'

build/OVR01.OBJ: src/ovr01.c include/strong.h include/globals.h
	$(BCC) 'BCC $(CFLAGS) C:\SRC\OVR01.C'

build/OVR02.OBJ: src/ovr02.c include/strong.h include/globals.h
	$(BCC) 'BCC $(CFLAGS) C:\SRC\OVR02.C'

build/OVR03.OBJ: src/ovr03.c include/strong.h include/globals.h
	$(BCC) 'BCC $(CFLAGS) C:\SRC\OVR03.C'

build/OVR04.OBJ: src/ovr04.c include/strong.h include/globals.h
	$(BCC) 'BCC $(CFLAGS) C:\SRC\OVR04.C'

build/OVR06.OBJ: src/ovr06.c include/strong.h include/globals.h
	$(BCC) 'BCC $(CFLAGS) C:\SRC\OVR06.C'

build/OVR07.OBJ: src/ovr07.c include/strong.h include/globals.h
	$(BCC) 'BCC $(CFLAGS) C:\SRC\OVR07.C'

build/OVR08.OBJ: src/ovr08.c include/strong.h include/globals.h
	$(BCC) 'BCC $(CFLAGS) C:\SRC\OVR08.C'

build/OVR09.OBJ: src/ovr09.c include/strong.h include/globals.h
	$(BCC) 'BCC $(CFLAGS) C:\SRC\OVR09.C'

build/OVR10.OBJ: src/ovr10.c include/strong.h include/globals.h
	$(BCC) 'BCC $(CFLAGS) C:\SRC\OVR10.C'

build/OVR11.OBJ: src/ovr11.c include/strong.h include/globals.h
	$(BCC) 'BCC $(CFLAGS) C:\SRC\OVR11.C'

build/OVR12.OBJ: src/ovr12.c include/strong.h include/globals.h
	$(BCC) 'BCC $(CFLAGS) C:\SRC\OVR12.C'

build/OVR13.OBJ: src/ovr13.c include/strong.h include/globals.h
	$(BCC) 'BCC $(CFLAGS) C:\SRC\OVR13.C'

build/OVR14.OBJ: src/ovr14.c include/strong.h include/globals.h
	$(BCC) 'BCC $(CFLAGS) C:\SRC\OVR14.C'

build/OVR15.OBJ: src/ovr15.c include/strong.h include/globals.h
	$(BCC) 'BCC $(CFLAGS) C:\SRC\OVR15.C'

build/OVR16.OBJ: src/ovr16.c include/strong.h include/globals.h
	$(BCC) 'BCC $(CFLAGS) C:\SRC\OVR16.C'

build/OVR17.OBJ: src/ovr17.c include/strong.h include/globals.h
	$(BCC) 'BCC $(CFLAGS) C:\SRC\OVR17.C'

build/OVR18.OBJ: src/ovr18.c include/strong.h include/globals.h
	$(BCC) 'BCC $(CFLAGS) C:\SRC\OVR18.C'

build/OVR19.OBJ: src/ovr19.c include/strong.h include/globals.h
	$(BCC) 'BCC $(CFLAGS) C:\SRC\OVR19.C'

build/OVR20.OBJ: src/ovr20.c include/strong.h include/globals.h
	$(BCC) 'BCC $(CFLAGS) C:\SRC\OVR20.C'

build/OVR21.OBJ: src/ovr21.c include/strong.h include/globals.h
	$(BCC) 'BCC $(CFLAGS) C:\SRC\OVR21.C'

build/OVR22.OBJ: src/ovr22.c include/strong.h include/globals.h
	$(BCC) 'BCC $(CFLAGS) C:\SRC\OVR22.C'

build/OVR23.OBJ: src/ovr23.c include/strong.h include/globals.h
	$(BCC) 'BCC $(CFLAGS) C:\SRC\OVR23.C'

build/OVR24.OBJ: src/ovr24.c include/strong.h include/globals.h
	$(BCC) 'BCC $(CFLAGS) C:\SRC\OVR24.C'

build/OVR25.OBJ: src/ovr25.c include/strong.h include/globals.h
	$(BCC) 'BCC $(CFLAGS) C:\SRC\OVR25.C'

build/OVR26.OBJ: src/ovr26.c include/strong.h include/globals.h
	$(BCC) 'BCC $(CFLAGS) C:\SRC\OVR26.C'

build/OVR27.OBJ: src/ovr27.c include/strong.h include/globals.h
	$(BCC) 'BCC $(CFLAGS) C:\SRC\OVR27.C'

build/OVR28.OBJ: src/ovr28.c include/strong.h include/globals.h
	$(BCC) 'BCC $(CFLAGS) C:\SRC\OVR28.C'

build/OVR29.OBJ: src/ovr29.c include/strong.h include/globals.h
	$(BCC) 'BCC $(CFLAGS) C:\SRC\OVR29.C'

build/OVR30.OBJ: src/ovr30.c include/strong.h include/globals.h
	$(BCC) 'BCC $(CFLAGS) C:\SRC\OVR30.C'

build/OVR31.OBJ: src/ovr31.c include/strong.h include/globals.h
	$(BCC) 'BCC -ml -Y -G -c -IC:\INCLUDE -ID:\INCLUDE -nC:\BUILD C:\SRC\OVR31.C'

build/OVR32.OBJ: src/ovr32.c include/strong.h include/globals.h
	$(BCC) 'BCC $(CFLAGS) C:\SRC\OVR32.C'

build/OVR33.OBJ: src/ovr33.c include/strong.h include/globals.h
	$(BCC) 'BCC $(CFLAGS) C:\SRC\OVR33.C'

build/OVR34.OBJ: src/ovr34.c include/strong.h include/globals.h
	$(BCC) 'BCC $(CFLAGS) C:\SRC\OVR34.C'

build/OVR35.OBJ: src/ovr35.c include/strong.h include/globals.h
	$(BCC) 'BCC $(CFLAGS) C:\SRC\OVR35.C'

build/OVR36.OBJ: src/ovr36.c include/strong.h include/globals.h
	$(BCC) 'BCC $(CFLAGS) C:\SRC\OVR36.C'

build/OVR37.OBJ: src/ovr37.c include/strong.h include/globals.h
	$(BCC) 'BCC $(CFLAGS) C:\SRC\OVR37.C'

build/OVR38.OBJ: src/ovr38.c include/strong.h include/globals.h
	$(BCC) 'BCC $(CFLAGS) C:\SRC\OVR38.C'

build/OVR39.OBJ: src/ovr39.c include/strong.h include/globals.h
	$(BCC) 'BCC $(CFLAGS) C:\SRC\OVR39.C'

build/OVR40.OBJ: src/ovr40.c include/strong.h include/globals.h
	$(BCC) 'BCC $(CFLAGS) C:\SRC\OVR40.C'

build/OVR41.OBJ: src/ovr41.c include/strong.h include/globals.h
	$(BCC) 'BCC $(CFLAGS) C:\SRC\OVR41.C'

build/OVR42.OBJ: src/ovr42.c include/strong.h include/globals.h
	$(BCC) 'BCC $(CFLAGS) C:\SRC\OVR42.C'

build/OVR43.OBJ: src/ovr43.c include/strong.h include/globals.h
	$(BCC) 'BCC $(CFLAGS) C:\SRC\OVR43.C'

build/OVR44.OBJ: src/ovr44.c include/strong.h include/globals.h
	$(BCC) 'BCC $(CFLAGS) C:\SRC\OVR44.C'

build/OVR45.OBJ: src/ovr45.c include/strong.h include/globals.h
	$(BCC) 'BCC $(CFLAGS) C:\SRC\OVR45.C'

build/OVR46.OBJ: src/ovr46.c include/strong.h include/globals.h
	$(BCC) 'BCC $(CFLAGS) C:\SRC\OVR46.C'

build/OVR47.OBJ: src/ovr47.c include/strong.h include/globals.h
	$(BCC) 'BCC $(CFLAGS) C:\SRC\OVR47.C'

build/OVR48.OBJ: src/ovr48.c include/strong.h include/globals.h
	$(BCC) 'BCC $(CFLAGS) C:\SRC\OVR48.C'

build/OVR49.OBJ: src/ovr49.c include/strong.h include/globals.h
	$(BCC) 'BCC $(CFLAGS) C:\SRC\OVR49.C'

build/OVR50.OBJ: src/ovr50.c include/strong.h include/globals.h
	$(BCC) 'BCC $(CFLAGS) -O C:\SRC\OVR50.C'

# --- Verification targets ---
verify-res00: build/RES00.OBJ
	$(DIFF) build/RES00.OBJ $(EXE) $(SEGMAP) --res 0 --slice 0x264:0x803

verify-main: build/MAIN.OBJ
	$(DIFF) build/MAIN.OBJ $(EXE) $(SEGMAP) --res 1 --slice 0:0x8c6 | head -n 6

verify-res02: build/RES02.OBJ
	$(DIFF) build/RES02.OBJ $(EXE) $(SEGMAP) --res 2 --slice 0:0x1c9

verify-res03: build/RES03.OBJ
	$(DIFF) build/RES03.OBJ $(EXE) $(SEGMAP) --res 3 --slice 0:0x587 | head -n 6

verify-ovr00: build/OVR00.OBJ
	$(DIFF) build/OVR00.OBJ $(EXE) $(SEGMAP) --ovr 0

verify-ovr01: build/OVR01.OBJ
	$(DIFF) build/OVR01.OBJ $(EXE) $(SEGMAP) --ovr 1 | head -n 6

verify-ovr02: build/OVR02.OBJ
	$(DIFF) build/OVR02.OBJ $(EXE) $(SEGMAP) --ovr 2 | head -n 6

verify-ovr03: build/OVR03.OBJ
	$(DIFF) build/OVR03.OBJ $(EXE) $(SEGMAP) --ovr 3 | head -n 6

verify-ovr04: build/OVR04.OBJ
	$(DIFF) build/OVR04.OBJ $(EXE) $(SEGMAP) --ovr 4

verify-ovr06: build/OVR06.OBJ
	$(DIFF) build/OVR06.OBJ $(EXE) $(SEGMAP) --ovr 6 | head -n 6

verify-ovr07: build/OVR07.OBJ
	$(DIFF) build/OVR07.OBJ $(EXE) $(SEGMAP) --ovr 7 | head -n 6

verify-ovr08: build/OVR08.OBJ
	$(DIFF) build/OVR08.OBJ $(EXE) $(SEGMAP) --ovr 8 | head -n 6

verify-ovr09: build/OVR09.OBJ
	$(DIFF) build/OVR09.OBJ $(EXE) $(SEGMAP) --ovr 9 | head -n 6

verify-ovr10: build/OVR10.OBJ
	$(DIFF) build/OVR10.OBJ $(EXE) $(SEGMAP) --ovr 10 | head -n 6

verify-ovr11: build/OVR11.OBJ
	$(DIFF) build/OVR11.OBJ $(EXE) $(SEGMAP) --ovr 11 | head -n 6

verify-ovr12: build/OVR12.OBJ
	$(DIFF) build/OVR12.OBJ $(EXE) $(SEGMAP) --ovr 12 | head -n 6

verify-ovr13: build/OVR13.OBJ
	$(DIFF) build/OVR13.OBJ $(EXE) $(SEGMAP) --ovr 13 | head -n 6

verify-ovr14: build/OVR14.OBJ
	$(DIFF) build/OVR14.OBJ $(EXE) $(SEGMAP) --ovr 14 | head -n 6

verify-ovr15: build/OVR15.OBJ
	$(DIFF) build/OVR15.OBJ $(EXE) $(SEGMAP) --ovr 15 | head -n 6

verify-ovr16: build/OVR16.OBJ
	$(DIFF) build/OVR16.OBJ $(EXE) $(SEGMAP) --ovr 16 | head -n 6

verify-ovr17: build/OVR17.OBJ
	$(DIFF) build/OVR17.OBJ $(EXE) $(SEGMAP) --ovr 17 | head -n 6

verify-ovr18: build/OVR18.OBJ
	$(DIFF) build/OVR18.OBJ $(EXE) $(SEGMAP) --ovr 18 | head -n 6

verify-ovr19: build/OVR19.OBJ
	$(DIFF) build/OVR19.OBJ $(EXE) $(SEGMAP) --ovr 19 | head -n 6

verify-ovr20: build/OVR20.OBJ
	$(DIFF) build/OVR20.OBJ $(EXE) $(SEGMAP) --ovr 20 | head -n 6

verify-ovr21: build/OVR21.OBJ
	$(DIFF) build/OVR21.OBJ $(EXE) $(SEGMAP) --ovr 21 | head -n 6

verify-ovr22: build/OVR22.OBJ
	$(DIFF) build/OVR22.OBJ $(EXE) $(SEGMAP) --ovr 22 | head -n 6

verify-ovr23: build/OVR23.OBJ
	$(DIFF) build/OVR23.OBJ $(EXE) $(SEGMAP) --ovr 23 | head -n 6

verify-ovr24: build/OVR24.OBJ
	$(DIFF) build/OVR24.OBJ $(EXE) $(SEGMAP) --ovr 24 | head -n 6

verify-ovr25: build/OVR25.OBJ
	$(DIFF) build/OVR25.OBJ $(EXE) $(SEGMAP) --ovr 25 | head -n 6

verify-ovr26: build/OVR26.OBJ
	$(DIFF) build/OVR26.OBJ $(EXE) $(SEGMAP) --ovr 26 | head -n 6

verify-ovr27: build/OVR27.OBJ
	$(DIFF) build/OVR27.OBJ $(EXE) $(SEGMAP) --ovr 27 | head -n 6

verify-ovr28: build/OVR28.OBJ
	$(DIFF) build/OVR28.OBJ $(EXE) $(SEGMAP) --ovr 28 | head -n 6

verify-ovr29: build/OVR29.OBJ
	$(DIFF) build/OVR29.OBJ $(EXE) $(SEGMAP) --ovr 29

verify-ovr30: build/OVR30.OBJ
	$(DIFF) build/OVR30.OBJ $(EXE) $(SEGMAP) --ovr 30 | head -n 6

verify-ovr31: build/OVR31.OBJ
	$(DIFF) build/OVR31.OBJ $(EXE) $(SEGMAP) --ovr 31 | head -n 6

verify-ovr32: build/OVR32.OBJ
	$(DIFF) build/OVR32.OBJ $(EXE) $(SEGMAP) --ovr 32 | head -n 6

verify-ovr33: build/OVR33.OBJ
	$(DIFF) build/OVR33.OBJ $(EXE) $(SEGMAP) --ovr 33 | head -n 6

verify-ovr34: build/OVR34.OBJ
	$(DIFF) build/OVR34.OBJ $(EXE) $(SEGMAP) --ovr 34 | head -n 6

verify-ovr35: build/OVR35.OBJ
	$(DIFF) build/OVR35.OBJ $(EXE) $(SEGMAP) --ovr 35 | head -n 6

verify-ovr36: build/OVR36.OBJ
	$(DIFF) build/OVR36.OBJ $(EXE) $(SEGMAP) --ovr 36 | head -n 6

verify-ovr37: build/OVR37.OBJ
	$(DIFF) build/OVR37.OBJ $(EXE) $(SEGMAP) --ovr 37 | head -n 6

verify-ovr38: build/OVR38.OBJ
	$(DIFF) build/OVR38.OBJ $(EXE) $(SEGMAP) --ovr 38 | head -n 6

verify-ovr39: build/OVR39.OBJ
	$(DIFF) build/OVR39.OBJ $(EXE) $(SEGMAP) --ovr 39 | head -n 6

verify-ovr40: build/OVR40.OBJ
	$(DIFF) build/OVR40.OBJ $(EXE) $(SEGMAP) --ovr 40 | head -n 6

verify-ovr41: build/OVR41.OBJ
	$(DIFF) build/OVR41.OBJ $(EXE) $(SEGMAP) --ovr 41 | head -n 6

verify-ovr42: build/OVR42.OBJ
	$(DIFF) build/OVR42.OBJ $(EXE) $(SEGMAP) --ovr 42 | head -n 6

verify-ovr43: build/OVR43.OBJ
	$(DIFF) build/OVR43.OBJ $(EXE) $(SEGMAP) --ovr 43 | head -n 6

verify-ovr44: build/OVR44.OBJ
	$(DIFF) build/OVR44.OBJ $(EXE) $(SEGMAP) --ovr 44 | head -n 6

verify-ovr45: build/OVR45.OBJ
	$(DIFF) build/OVR45.OBJ $(EXE) $(SEGMAP) --ovr 45 | head -n 6

verify-ovr46: build/OVR46.OBJ
	$(DIFF) build/OVR46.OBJ $(EXE) $(SEGMAP) --ovr 46 | head -n 6

verify-ovr47: build/OVR47.OBJ
	$(DIFF) build/OVR47.OBJ $(EXE) $(SEGMAP) --ovr 47 | head -n 6

verify-ovr48: build/OVR48.OBJ
	$(DIFF) build/OVR48.OBJ $(EXE) $(SEGMAP) --ovr 48 | head -n 6

verify-ovr49: build/OVR49.OBJ
	$(DIFF) build/OVR49.OBJ $(EXE) $(SEGMAP) --ovr 49 | head -n 6

verify-ovr50: build/OVR50.OBJ
	$(DIFF) build/OVR50.OBJ $(EXE) $(SEGMAP) --ovr 50 | head -n 6

verify-data: build/DAT12.OBJ build/DAT13.OBJ build/DAT15.OBJ build/DAT16.OBJ build/DAT18.OBJ
	python3 tools/verify_data.py

build/STRONG.EXE: $(OBJS) tools/link.rsp
	$(BCC) 'TLINK /c /s @C:\TOOLS\LINK.RSP'
	python3 -c 'import struct; b=open("build/STRONG.EXE","rb").read(); cblp,cp=struct.unpack_from("<HH",b,2); mz=(cp-1)*512+cblp if cblp else cp*512; assert b[:2]==b"MZ" and b[mz:mz+4]==b"FBOV"; print(f"LINKED build/STRONG.EXE: {len(b):,} B (MZ={mz:,} B + FBOV overlay={len(b)-mz:,} B)")'

link: build/STRONG.EXE

run play: build/STRONG.EXE
	./tools/run_dosbox.sh

verify: verify-res00 verify-main verify-res02 verify-res03 \
        verify-ovr00 verify-ovr01 verify-ovr02 verify-ovr03 verify-ovr04 \
        verify-ovr06 verify-ovr07 verify-ovr08 verify-ovr09 verify-ovr10 \
        verify-ovr11 verify-ovr12 verify-ovr13 verify-ovr14 verify-ovr15 verify-ovr16 verify-ovr17 verify-ovr18 verify-ovr19 verify-ovr20 verify-ovr21 verify-ovr22 verify-ovr23 \
        verify-ovr24 verify-ovr25 verify-ovr26 verify-ovr27 verify-ovr28 verify-ovr29 verify-ovr30 verify-ovr31 verify-ovr32 \
        verify-ovr33 verify-ovr34 verify-ovr35 verify-ovr36 verify-ovr37 verify-ovr38 verify-ovr39 \
        verify-ovr40 verify-ovr41 verify-ovr42 verify-ovr43 \
        verify-ovr44 verify-ovr45 verify-ovr46 verify-ovr47 verify-ovr48 verify-ovr49 verify-ovr50 \
        verify-data link

clean:
	rm -rf build/*.OBJ build/*.obj build/*.EXE build/*.exe build/*.MAP build/*.map build/*.LOG build/*.TXT build/*.BAT build/*.CONF
