/*
 * DAT13: Asset filename registry & DOS file-table state (seg[13], 10,336 bytes).
 * Reconstructed from original STRONG.EXE seg[13] (0ef4:0000..285f).
 */
#include "strong.h"
#include "globals.h"

char far * far g_file_names[544] = {
    "strong.dat", /* 0x000 (  0) */
    "bigcomp.lbm", /* 0x001 (  1) */
    "bighous1.lbm", /* 0x002 (  2) */
    "bighous2.lbm", /* 0x003 (  3) */
    "bighous3.lbm", /* 0x004 (  4) */
    "bighous6.lbm", /* 0x005 (  5) */
    "davfont.lbm", /* 0x006 (  6) */
    "anim\\2rdrag0.lbm", /* 0x007 (  7) */
    "gamfont1.lbm", /* 0x008 (  8) */
    "mouse.lbm", /* 0x009 (  9) */
    "nwpanel2.lbm", /* 0x00a ( 10) */
    "build\\rock01.lbm", /* 0x00b ( 11) */
    "star.lbm", /* 0x00c ( 12) */
    "trees2.lbm", /* 0x00d ( 13) */
    "triangls.lbm", /* 0x00e ( 14) */
    "nwpanel1.lbm", /* 0x00f ( 15) */
    "anim\\1fi1m.lbm", /* 0x010 ( 16) */
    "water1.lbm", /* 0x011 ( 17) */
    "ping.xmi", /* 0x012 ( 18) */
    "zound007.voc", /* 0x013 ( 19) */
    "zound011.voc", /* 0x014 ( 20) */
    "zound006.voc", /* 0x015 ( 21) */
    "zound001.voc", /* 0x016 ( 22) */
    "mages.lbm", /* 0x017 ( 23) */
    "zound005.voc", /* 0x018 ( 24) */
    "thud2.voc", /* 0x019 ( 25) */
    "csite1.lbm", /* 0x01a ( 26) */
    "anim\\1cl1m.lbm", /* 0x01b ( 27) */
    "skels1.lbm", /* 0x01c ( 28) */
    "bighous4.lbm", /* 0x01d ( 29) */
    "bighous5.lbm", /* 0x01e ( 30) */
    "wall2.lbm", /* 0x01f ( 31) */
    "thieves2.lbm", /* 0x020 ( 32) */
    "orcs.lbm", /* 0x021 ( 33) */
    "elves.lbm", /* 0x022 ( 34) */
    "bolt.lbm", /* 0x023 ( 35) */
    "anim\\2fi1m.lbm", /* 0x024 ( 36) */
    "fire.lbm", /* 0x025 ( 37) */
    "dwarves.lbm", /* 0x026 ( 38) */
    "halfls.lbm", /* 0x027 ( 39) */
    "crwlrs.lbm", /* 0x028 ( 40) */
    "aunts.lbm", /* 0x029 ( 41) */
    "castle01.lbm", /* 0x02a ( 42) */
    "castle02.lbm", /* 0x02b ( 43) */
    "castle03.lbm", /* 0x02c ( 44) */
    "keep1.lbm", /* 0x02d ( 45) */
    "keep2.lbm", /* 0x02e ( 46) */
    "keep3.lbm", /* 0x02f ( 47) */
    "keep4.lbm", /* 0x030 ( 48) */
    "keep5.lbm", /* 0x031 ( 49) */
    "harpies.lbm", /* 0x032 ( 50) */
    "bridge.lbm", /* 0x033 ( 51) */
    "build\\mine01.lbm", /* 0x034 ( 52) */
    "keep6.lbm", /* 0x035 ( 53) */
    "dlair.lbm", /* 0x036 ( 54) */
    "wolves.lbm", /* 0x037 ( 55) */
    "build\\cletem01.lbm", /* 0x038 ( 56) */
    "univ.lbm", /* 0x039 ( 57) */
    "anim\\nubats.lbm", /* 0x03a ( 58) */
    "mage.xmi", /* 0x03b ( 59) */
    "anim\\1fi1f.lbm", /* 0x03c ( 60) */
    "blasts.lbm", /* 0x03d ( 61) */
    "kobolds.lbm", /* 0x03e ( 62) */
    "house1.lbm", /* 0x03f ( 63) */
    "house2.lbm", /* 0x040 ( 64) */
    "house3.lbm", /* 0x041 ( 65) */
    "fallen.xmi", /* 0x042 ( 66) */
    "falloop.xmi", /* 0x043 ( 67) */
    "falop2.xmi", /* 0x044 ( 68) */
    "antkill.xmi", /* 0x045 ( 69) */
    "add.xmi", /* 0x046 ( 70) */
    "march.xmi", /* 0x047 ( 71) */
    "ants2.xmi", /* 0x048 ( 72) */
    "ant2loop.xmi", /* 0x049 ( 73) */
    "mageloop.xmi", /* 0x04a ( 74) */
    "magelop2.xmi", /* 0x04b ( 75) */
    "granary.lbm", /* 0x04c ( 76) */
    "ogolems.lbm", /* 0x04d ( 77) */
    "talkwin9.lbm", /* 0x04e ( 78) */
    "faces.lbm", /* 0x04f ( 79) */
    "frmlnd.lbm", /* 0x050 ( 80) */
    "toads.lbm", /* 0x051 ( 81) */
    "stone1.lbm", /* 0x052 ( 82) */
    "stone2.lbm", /* 0x053 ( 83) */
    "harpy01.lbm", /* 0x054 ( 84) */
    "hobs.lbm", /* 0x055 ( 85) */
    "gobs.lbm", /* 0x056 ( 86) */
    "stucco1.lbm", /* 0x057 ( 87) */
    "stucco2.lbm", /* 0x058 ( 88) */
    "wicker1.lbm", /* 0x059 ( 89) */
    "wicker2.lbm", /* 0x05a ( 90) */
    "thatch1.lbm", /* 0x05b ( 91) */
    "thatch2.lbm", /* 0x05c ( 92) */
    "csite1.lbm", /* 0x05d ( 93) */
    "csite2.lbm", /* 0x05e ( 94) */
    "csite3.lbm", /* 0x05f ( 95) */
    "csite4.lbm", /* 0x060 ( 96) */
    "bhouse01.lbm", /* 0x061 ( 97) */
    "bhouse02.lbm", /* 0x062 ( 98) */
    "bhouse03.lbm", /* 0x063 ( 99) */
    "bhouse05.lbm", /* 0x064 (100) */
    "bhouse04.lbm", /* 0x065 (101) */
    "bhouse06.lbm", /* 0x066 (102) */
    "bat.voc", /* 0x067 (103) */
    "dragon.voc", /* 0x068 (104) */
    "clank.voc", /* 0x069 (105) */
    "sword4.voc", /* 0x06a (106) */
    "foots.voc", /* 0x06b (107) */
    "clink.voc", /* 0x06c (108) */
    "crash1.voc", /* 0x06d (109) */
    "foots2.voc", /* 0x06e (110) */
    "walk2.voc", /* 0x06f (111) */
    "magic.voc", /* 0x070 (112) */
    "dies.voc", /* 0x071 (113) */
    "harpy.voc", /* 0x072 (114) */
    "arch1.lbm", /* 0x073 (115) */
    "arch2.lbm", /* 0x074 (116) */
    "western1.lbm", /* 0x075 (117) */
    "western2.lbm", /* 0x076 (118) */
    "castle04.lbm", /* 0x077 (119) */
    "castle05.lbm", /* 0x078 (120) */
    "castle06.lbm", /* 0x079 (121) */
    "castle07.lbm", /* 0x07a (122) */
    "castle08.lbm", /* 0x07b (123) */
    "castle09.lbm", /* 0x07c (124) */
    "anim\\2mansc0.lbm", /* 0x07d (125) */
    "scorps.lbm", /* 0x07e (126) */
    "panel01.lbm", /* 0x07f (127) */
    "wgolems.lbm", /* 0x080 (128) */
    "mouse03.lbm", /* 0x081 (129) */
    "brick1.lbm", /* 0x082 (130) */
    "brick2.lbm", /* 0x083 (131) */
    "brick3.lbm", /* 0x084 (132) */
    "brick4.lbm", /* 0x085 (133) */
    "ruin1.lbm", /* 0x086 (134) */
    "ruin2.lbm", /* 0x087 (135) */
    "frog.voc", /* 0x088 (136) */
    "pelf.lbm", /* 0x089 (137) */
    "talkwin8.lbm", /* 0x08a (138) */
    "butt01.lbm", /* 0x08b (139) */
    "davfont2.lbm", /* 0x08c (140) */
    "anim\\1el1m.lbm", /* 0x08d (141) */
    "anim\\1el1f.lbm", /* 0x08e (142) */
    "anim\\1el2m.lbm", /* 0x08f (143) */
    "anim\\1el2f.lbm", /* 0x090 (144) */
    "anim\\1el3m.lbm", /* 0x091 (145) */
    "anim\\1el3f.lbm", /* 0x092 (146) */
    "anim\\1ma1m.lbm", /* 0x093 (147) */
    "anim\\1ma1f.lbm", /* 0x094 (148) */
    "anim\\1ma2m.lbm", /* 0x095 (149) */
    "anim\\1ma2f.lbm", /* 0x096 (150) */
    "anim\\1ma3m.lbm", /* 0x097 (151) */
    "anim\\1ma3f.lbm", /* 0x098 (152) */
    "anim\\2ma1m.lbm", /* 0x099 (153) */
    "anim\\2ma2m.lbm", /* 0x09a (154) */
    "anim\\2ma3m.lbm", /* 0x09b (155) */
    "build\\gencas01.lbm", /* 0x09c (156) */
    "build\\gencas03.lbm", /* 0x09d (157) */
    "back03.lbm", /* 0x09e (158) */
    "midgrnd5.lbm", /* 0x09f (159) */
    "strong4.lbm", /* 0x0a0 (160) */
    "marble.lbm", /* 0x0a1 (161) */
    "anim\\2medus0.lbm", /* 0x0a2 (162) */
    "rattler.voc", /* 0x0a3 (163) */
    "anim\\1cl1f.lbm", /* 0x0a4 (164) */
    "anim\\1fi2f.lbm", /* 0x0a5 (165) */
    "anim\\1fi3f.lbm", /* 0x0a6 (166) */
    "anim\\1fi2m.lbm", /* 0x0a7 (167) */
    "anim\\1fi3m.lbm", /* 0x0a8 (168) */
    "anim\\2fi2m.lbm", /* 0x0a9 (169) */
    "anim\\2fi3m.lbm", /* 0x0aa (170) */
    "pemage.lbm", /* 0x0ab (171) */
    "build\\gentow01.lbm", /* 0x0ac (172) */
    "build\\genmkt01.lbm", /* 0x0ad (173) */
    "build\\gengra01.lbm", /* 0x0ae (174) */
    "build\\gentow02.lbm", /* 0x0af (175) */
    "build\\gengra02.lbm", /* 0x0b0 (176) */
    "pfdwarf.lbm", /* 0x0b1 (177) */
    "pffight.lbm", /* 0x0b2 (178) */
    "button1.lbm", /* 0x0b3 (179) */
    "anim\\1th1m.lbm", /* 0x0b4 (180) */
    "anim\\1th1f.lbm", /* 0x0b5 (181) */
    "anim\\1th2m.lbm", /* 0x0b6 (182) */
    "anim\\1th2f.lbm", /* 0x0b7 (183) */
    "anim\\1th3m.lbm", /* 0x0b8 (184) */
    "anim\\1th3f.lbm", /* 0x0b9 (185) */
    "anim\\2th3m.lbm", /* 0x0ba (186) */
    "anim\\2th1m.lbm", /* 0x0bb (187) */
    "anim\\2th2m.lbm", /* 0x0bc (188) */
    "anim\\1cl2m.lbm", /* 0x0bd (189) */
    "anim\\1cl2f.lbm", /* 0x0be (190) */
    "anim\\1cl3m.lbm", /* 0x0bf (191) */
    "anim\\1cl3f.lbm", /* 0x0c0 (192) */
    "anim\\2cl1m.lbm", /* 0x0c1 (193) */
    "anim\\2cl2m.lbm", /* 0x0c2 (194) */
    "anim\\2cl3m.lbm", /* 0x0c3 (195) */
    "anim\\1dw1m.lbm", /* 0x0c4 (196) */
    "anim\\1dw1f.lbm", /* 0x0c5 (197) */
    "anim\\1dw2m.lbm", /* 0x0c6 (198) */
    "anim\\1dw2f.lbm", /* 0x0c7 (199) */
    "anim\\1ha1m.lbm", /* 0x0c8 (200) */
    "anim\\1ha1f.lbm", /* 0x0c9 (201) */
    "anim\\1ha2m.lbm", /* 0x0ca (202) */
    "anim\\1ha2f.lbm", /* 0x0cb (203) */
    "cue13.xmi", /* 0x0cc (204) */
    "cue2.xmi", /* 0x0cd (205) */
    "cue3.xmi", /* 0x0ce (206) */
    "cue4.xmi", /* 0x0cf (207) */
    "cue5a.xmi", /* 0x0d0 (208) */
    "cue6.xmi", /* 0x0d1 (209) */
    "cue7.xmi", /* 0x0d2 (210) */
    "cue8.xmi", /* 0x0d3 (211) */
    "cue10.xmi", /* 0x0d4 (212) */
    "cue12.xmi", /* 0x0d5 (213) */
    "cue15a.xmi", /* 0x0d6 (214) */
    "cue15b.xmi", /* 0x0d7 (215) */
    "cuex1.xmi", /* 0x0d8 (216) */
    "cuex2b.xmi", /* 0x0d9 (217) */
    "theme2.xmi", /* 0x0da (218) */
    "pfhfight.lbm", /* 0x0db (219) */
    "portrait\\sp06.lbm", /* 0x0dc (220) */
    "pfhthief.lbm", /* 0x0dd (221) */
    "cleric.voc", /* 0x0de (222) */
    "2.voc", /* 0x0df (223) */
    "6.voc", /* 0x0e0 (224) */
    "6B.voc", /* 0x0e1 (225) */
    "poison.voc", /* 0x0e2 (226) */
    "8.voc", /* 0x0e3 (227) */
    "murm1.voc", /* 0x0e4 (228) */
    "magecast.voc", /* 0x0e5 (229) */
    "magecst2.voc", /* 0x0e6 (230) */
    "hit1.voc", /* 0x0e7 (231) */
    "hit2.voc", /* 0x0e8 (232) */
    "miss.voc", /* 0x0e9 (233) */
    "17.voc", /* 0x0ea (234) */
    "18.voc", /* 0x0eb (235) */
    "19.voc", /* 0x0ec (236) */
    "20.voc", /* 0x0ed (237) */
    "21.voc", /* 0x0ee (238) */
    "zero.voc", /* 0x0ef (239) */
    "zero.voc", /* 0x0f0 (240) */
    "zero.voc", /* 0x0f1 (241) */
    "zero.voc", /* 0x0f2 (242) */
    "22.voc", /* 0x0f3 (243) */
    "placeb1.xmi", /* 0x0f4 (244) */
    "placeb2.xmi", /* 0x0f5 (245) */
    "placeb3.xmi", /* 0x0f6 (246) */
    "placeb5.xmi", /* 0x0f7 (247) */
    "mine4.xmi", /* 0x0f8 (248) */
    "attack1.xmi", /* 0x0f9 (249) */
    "zero.voc", /* 0x0fa (250) */
    "zero.voc", /* 0x0fb (251) */
    "zero.voc", /* 0x0fc (252) */
    "29.voc", /* 0x0fd (253) */
    "wolf.voc", /* 0x0fe (254) */
    "31.voc", /* 0x0ff (255) */
    "32.voc", /* 0x100 (256) */
    "zero.voc", /* 0x101 (257) */
    "33.voc", /* 0x102 (258) */
    "33B.voc", /* 0x103 (259) */
    "zero.voc", /* 0x104 (260) */
    "zero.voc", /* 0x105 (261) */
    "35a.voc", /* 0x106 (262) */
    "zero.voc", /* 0x107 (263) */
    "zero.voc", /* 0x108 (264) */
    "37.voc", /* 0x109 (265) */
    "38.voc", /* 0x10a (266) */
    "39.voc", /* 0x10b (267) */
    "sword5.voc", /* 0x10c (268) */
    "spore2.voc", /* 0x10d (269) */
    "spore3.voc", /* 0x10e (270) */
    "phoenix.voc", /* 0x10f (271) */
    "troll.voc", /* 0x110 (272) */
    "fire4.voc", /* 0x111 (273) */
    "zero.voc", /* 0x112 (274) */
    "zero.voc", /* 0x113 (275) */
    "zero.voc", /* 0x114 (276) */
    "zero.voc", /* 0x115 (277) */
    "zero.voc", /* 0x116 (278) */
    "45A.voc", /* 0x117 (279) */
    "45B.voc", /* 0x118 (280) */
    "zero.voc", /* 0x119 (281) */
    "zero.voc", /* 0x11a (282) */
    "zero.voc", /* 0x11b (283) */
    "x1.voc", /* 0x11c (284) */
    "cue11.xmi", /* 0x11d (285) */
    "cue9b.xmi", /* 0x11e (286) */
    "cue16.xmi", /* 0x11f (287) */
    "gate.lbm", /* 0x120 (288) */
    "zero.voc", /* 0x121 (289) */
    "zero.voc", /* 0x122 (290) */
    "zero.voc", /* 0x123 (291) */
    "zero.voc", /* 0x124 (292) */
    "zero.voc", /* 0x125 (293) */
    "zero.voc", /* 0x126 (294) */
    "zero.voc", /* 0x127 (295) */
    "zero.voc", /* 0x128 (296) */
    "volume.xmi", /* 0x129 (297) */
    "cue9a.xmi", /* 0x12a (298) */
    "wintree.lbm", /* 0x12b (299) */
    "falltree.lbm", /* 0x12c (300) */
    "anim\\2wights0.lbm", /* 0x12d (301) */
    "anim\\2bdrag0.lbm", /* 0x12e (302) */
    "anim\\2bdragt0.lbm", /* 0x12f (303) */
    "anim\\2pworm0.lbm", /* 0x130 (304) */
    "l1.lbm", /* 0x131 (305) */
    "l3.lbm", /* 0x132 (306) */
    "l2.lbm", /* 0x133 (307) */
    "build\\figcas01.lbm", /* 0x134 (308) */
    "build\\figcas02.lbm", /* 0x135 (309) */
    "dwfcas03.lbm", /* 0x136 (310) */
    "dwfcas04.lbm", /* 0x137 (311) */
    "build\\figres01.lbm", /* 0x138 (312) */
    "build\\figres02.lbm", /* 0x139 (313) */
    "build\\dwfres01.lbm", /* 0x13a (314) */
    "build\\dwfres02.lbm", /* 0x13b (315) */
    "dwffrg01.lbm", /* 0x13c (316) */
    "dwffrg02.lbm", /* 0x13d (317) */
    "build\\hafcas01.lbm", /* 0x13e (318) */
    "build\\hafcas02.lbm", /* 0x13f (319) */
    "build\\hafhal01.lbm", /* 0x140 (320) */
    "build\\hafhal02.lbm", /* 0x141 (321) */
    "anim\\2sgian0.lbm", /* 0x142 (322) */
    "anim\\2troll0.lbm", /* 0x143 (323) */
    "anim\\2griff0.lbm", /* 0x144 (324) */
    "place.xmi", /* 0x145 (325) */
    "VOLUME.xmi", /* 0x146 (326) */
    "VOLUME.xmi", /* 0x147 (327) */
    "l4.lbm", /* 0x148 (328) */
    "l5.lbm", /* 0x149 (329) */
    "l6.lbm", /* 0x14a (330) */
    "l7.lbm", /* 0x14b (331) */
    "l8.lbm", /* 0x14c (332) */
    "l9.lbm", /* 0x14d (333) */
    "14a.xmi", /* 0x14e (334) */
    "cue5b.xmi", /* 0x14f (335) */
    "boos.voc", /* 0x150 (336) */
    "zero.voc", /* 0x151 (337) */
    "lightngn.voc", /* 0x152 (338) */
    "outdoor1.voc", /* 0x153 (339) */
    "outdoor2.voc", /* 0x154 (340) */
    "outdoor3.voc", /* 0x155 (341) */
    "unhappy1.voc", /* 0x156 (342) */
    "unhappy2.voc", /* 0x157 (343) */
    "unhappy3.voc", /* 0x158 (344) */
    "trn1out.voc", /* 0x159 (345) */
    "trn2out.voc", /* 0x15a (346) */
    "trn3out.voc", /* 0x15b (347) */
    "mine1out.voc", /* 0x15c (348) */
    "mine2out.voc", /* 0x15d (349) */
    "mine3out.voc", /* 0x15e (350) */
    "mark1.voc", /* 0x15f (351) */
    "mark2.voc", /* 0x160 (352) */
    "mark3.voc", /* 0x161 (353) */
    "forg3out.voc", /* 0x162 (354) */
    "forg2out.voc", /* 0x163 (355) */
    "forg1out.voc", /* 0x164 (356) */
    "saw1out.voc", /* 0x165 (357) */
    "saw2out.voc", /* 0x166 (358) */
    "saw3out.voc", /* 0x167 (359) */
    "crick1.voc", /* 0x168 (360) */
    "crick2.voc", /* 0x169 (361) */
    "crick3.voc", /* 0x16a (362) */
    "birdssp.voc", /* 0x16b (363) */
    "birds1.voc", /* 0x16c (364) */
    "birds2.voc", /* 0x16d (365) */
    "birds3.voc", /* 0x16e (366) */
    "howl1.voc", /* 0x16f (367) */
    "howl2.voc", /* 0x170 (368) */
    "howl3.voc", /* 0x171 (369) */
    "breeze1.voc", /* 0x172 (370) */
    "breeze2.voc", /* 0x173 (371) */
    "breeze3.voc", /* 0x174 (372) */
    "riv1.voc", /* 0x175 (373) */
    "riv2.voc", /* 0x176 (374) */
    "riv3.voc", /* 0x177 (375) */
    "brook1.voc", /* 0x178 (376) */
    "brook2.voc", /* 0x179 (377) */
    "brook3.voc", /* 0x17a (378) */
    "farm1.voc", /* 0x17b (379) */
    "farm2.voc", /* 0x17c (380) */
    "farm3.voc", /* 0x17d (381) */
    "anim\\2fgian0.lbm", /* 0x17e (382) */
    "anim\\2phoen0.lbm", /* 0x17f (383) */
    "anim\\2minot0.lbm", /* 0x180 (384) */
    "anim\\2cockas0.lbm", /* 0x181 (385) */
    "anim\\2vamps0.lbm", /* 0x182 (386) */
    "build\\geninn01.lbm", /* 0x183 (387) */
    "strong.fli", /* 0x184 (388) */
    "build\\hafres01.lbm", /* 0x185 (389) */
    "build\\cleres01.lbm", /* 0x186 (390) */
    "build\\cleres02.lbm", /* 0x187 (391) */
    "build\\magres01.lbm", /* 0x188 (392) */
    "build\\magres02.lbm", /* 0x189 (393) */
    "fighal01.lbm", /* 0x18a (394) */
    "portrait\\sp07.lbm", /* 0x18b (395) */
    "portrait\\sp08.lbm", /* 0x18c (396) */
    "portrait\\sp09.lbm", /* 0x18d (397) */
    "portrait\\sp10.lbm", /* 0x18e (398) */
    "portrait\\sp11.lbm", /* 0x18f (399) */
    "portrait\\sp12.lbm", /* 0x190 (400) */
    "portrait\\sp13.lbm", /* 0x191 (401) */
    "portrait\\sp14.lbm", /* 0x192 (402) */
    "portrait\\sp15.lbm", /* 0x193 (403) */
    "portrait\\sp16.lbm", /* 0x194 (404) */
    "portrait\\sp17.lbm", /* 0x195 (405) */
    "portrait\\sp18.lbm", /* 0x196 (406) */
    "portrait\\sp19.lbm", /* 0x197 (407) */
    "portrait\\sp20.lbm", /* 0x198 (408) */
    "portrait\\sp21.lbm", /* 0x199 (409) */
    "portrait\\sp22.lbm", /* 0x19a (410) */
    "demfont1.lbm", /* 0x19b (411) */
    "back2.lbm", /* 0x19c (412) */
    "frnt3.lbm", /* 0x19d (413) */
    "midl3.lbm", /* 0x19e (414) */
    "sky06.fli", /* 0x19f (415) */
    "storm01.lbm", /* 0x1a0 (416) */
    "ssilogo.lbm", /* 0x1a1 (417) */
    "thunshrt.voc", /* 0x1a2 (418) */
    "txtscrn6.lbm", /* 0x1a3 (419) */
    "winrefg1.lbm", /* 0x1a4 (420) */
    "winremg2.lbm", /* 0x1a5 (421) */
    "winrebg1.lbm", /* 0x1a6 (422) */
    "build\\elfres01.lbm", /* 0x1a7 (423) */
    "portrait\\sp23.lbm", /* 0x1a8 (424) */
    "portrait\\sp24.lbm", /* 0x1a9 (425) */
    "portrait\\sp25.lbm", /* 0x1aa (426) */
    "portrait\\sp26.lbm", /* 0x1ab (427) */
    "portrait\\sp27.lbm", /* 0x1ac (428) */
    "portrait\\sp28.lbm", /* 0x1ad (429) */
    "portrait\\sp29.lbm", /* 0x1ae (430) */
    "portrait\\sp30.lbm", /* 0x1af (431) */
    "portrait\\sp31.lbm", /* 0x1b0 (432) */
    "portrait\\sp32.lbm", /* 0x1b1 (433) */
    "portrait\\sp33.lbm", /* 0x1b2 (434) */
    "portrait\\sp34.lbm", /* 0x1b3 (435) */
    "portrait\\sp35.lbm", /* 0x1b4 (436) */
    "captbg2.lbm", /* 0x1b5 (437) */
    "captmg3.lbm", /* 0x1b6 (438) */
    "captfg1.lbm", /* 0x1b7 (439) */
    "build\\gencas04.lbm", /* 0x1b8 (440) */
    "build\\gencas02.lbm", /* 0x1b9 (441) */
    "build\\hafres02.lbm", /* 0x1ba (442) */
    "fighal02.lbm", /* 0x1bb (443) */
    "build\\cletem02.lbm", /* 0x1bc (444) */
    "anim\\2mndark.lbm", /* 0x1bd (445) */
    "build\\elfres02.lbm", /* 0x1be (446) */
    "build\\thfgld01.lbm", /* 0x1bf (447) */
    "build\\thfgld02.lbm", /* 0x1c0 (448) */
    "build\\thfres01.lbm", /* 0x1c1 (449) */
    "build\\thfres02.lbm", /* 0x1c2 (450) */
    "portrait\\sp36.lbm", /* 0x1c3 (451) */
    "portrait\\sp37.lbm", /* 0x1c4 (452) */
    "portrait\\sp38.lbm", /* 0x1c5 (453) */
    "portrait\\sp39.lbm", /* 0x1c6 (454) */
    "portrait\\sp40.lbm", /* 0x1c7 (455) */
    "portrait\\sp41.lbm", /* 0x1c8 (456) */
    "portrait\\sp42.lbm", /* 0x1c9 (457) */
    "portrait\\sp43.lbm", /* 0x1ca (458) */
    "build\\magunv01.lbm", /* 0x1cb (459) */
    "build\\magunv02.lbm", /* 0x1cc (460) */
    "portrait\\sp00.lbm", /* 0x1cd (461) */
    "build\\elfgar01.lbm", /* 0x1ce (462) */
    "build\\elfgar02.lbm", /* 0x1cf (463) */
    "garden03.lbm", /* 0x1d0 (464) */
    "figcas01.lbm", /* 0x1d1 (465) */
    "figcas02.lbm", /* 0x1d2 (466) */
    "magcas01.lbm", /* 0x1d3 (467) */
    "magcas02.lbm", /* 0x1d4 (468) */
    "build\\elfwood1.lbm", /* 0x1d5 (469) */
    "build\\elfwood2.lbm", /* 0x1d6 (470) */
    "build\\genbnk01.lbm", /* 0x1d7 (471) */
    "build\\genbnk02.lbm", /* 0x1d8 (472) */
    "build\\magjwl01.lbm", /* 0x1d9 (473) */
    "build\\magjwl02.lbm", /* 0x1da (474) */
    "build\\thfgls01.lbm", /* 0x1db (475) */
    "build\\thfgls02.lbm", /* 0x1dc (476) */
    "build\\gencmp01.lbm", /* 0x1dd (477) */
    "build\\gencmp02.lbm", /* 0x1de (478) */
    "build\\hafbak01.lbm", /* 0x1df (479) */
    "build\\hafbak02.lbm", /* 0x1e0 (480) */
    "build\\clescr01.lbm", /* 0x1e1 (481) */
    "build\\clescr02.lbm", /* 0x1e2 (482) */
    "build\\magmil01.lbm", /* 0x1e3 (483) */
    "build\\magmil02.lbm", /* 0x1e4 (484) */
    "build\\geninn02.lbm", /* 0x1e5 (485) */
    "build\\thfgam01.lbm", /* 0x1e6 (486) */
    "build\\gentrad1.lbm", /* 0x1e7 (487) */
    "build\\gentrad2.lbm", /* 0x1e8 (488) */
    "build\\elfarro1.lbm", /* 0x1e9 (489) */
    "build\\elfarro2.lbm", /* 0x1ea (490) */
    "build\\clebath1.lbm", /* 0x1eb (491) */
    "build\\clebath2.lbm", /* 0x1ec (492) */
    "build\\dwfmas01.lbm", /* 0x1ed (493) */
    "build\\dwfmas02.lbm", /* 0x1ee (494) */
    "build\\genaren1.lbm", /* 0x1ef (495) */
    "build\\genaren2.lbm", /* 0x1f0 (496) */
    "build\\thfgam02.lbm", /* 0x1f1 (497) */
    "build\\genoutp1.lbm", /* 0x1f2 (498) */
    "build\\genoutp2.lbm", /* 0x1f3 (499) */
    "build\\tree01.lbm", /* 0x1f4 (500) */
    "build\\tree02.lbm", /* 0x1f5 (501) */
    "build\\tree03.lbm", /* 0x1f6 (502) */
    "build\\tree04.lbm", /* 0x1f7 (503) */
    "build\\tree05.lbm", /* 0x1f8 (504) */
    "build\\tree06.lbm", /* 0x1f9 (505) */
    "build\\figfrg01.lbm", /* 0x1fa (506) */
    "build\\figfrg02.lbm", /* 0x1fb (507) */
    "hourgls4.lbm", /* 0x1fc (508) */
    "build\\evlres01.lbm", /* 0x1fd (509) */
    "build\\evlres02.lbm", /* 0x1fe (510) */
    "build\\evlres03.lbm", /* 0x1ff (511) */
    "build\\evlres04.lbm", /* 0x200 (512) */
    "build\\evlcas01.lbm", /* 0x201 (513) */
    "build\\evlcas02.lbm", /* 0x202 (514) */
    "build\\evlcas03.lbm", /* 0x203 (515) */
    "build\\evlcas04.lbm", /* 0x204 (516) */
    "build\\evlcas05.lbm", /* 0x205 (517) */
    "build\\evlcas06.lbm", /* 0x206 (518) */
    "build\\evlcas07.lbm", /* 0x207 (519) */
    "build\\evlcas08.lbm", /* 0x208 (520) */
    "build\\evlcas09.lbm", /* 0x209 (521) */
    "build\\evlcas10.lbm", /* 0x20a (522) */
    "build\\evlcas11.lbm", /* 0x20b (523) */
    "build\\evlcas12.lbm", /* 0x20c (524) */
    "build\\evlcas13.lbm", /* 0x20d (525) */
    "build\\evlcas14.lbm", /* 0x20e (526) */
    "build\\evltow01.lbm", /* 0x20f (527) */
    "build\\evltow02.lbm", /* 0x210 (528) */
    "build\\evlruin1.lbm", /* 0x211 (529) */
    "portrait\\phoenix.lbm", /* 0x212 (530) */
    "csite5.lbm", /* 0x213 (531) */
    "csite6.lbm", /* 0x214 (532) */
    "csite7.lbm", /* 0x215 (533) */
    "csite8.lbm", /* 0x216 (534) */
    "anim\\tmstrs.lbm", /* 0x217 (535) */
    "build\\genbazr1.lbm", /* 0x218 (536) */
    "build\\genbazr2.lbm", /* 0x219 (537) */
    "sky07.lbm", /* 0x21a (538) */
    "cred01.lbm", /* 0x21b (539) */
    "cred02.lbm", /* 0x21c (540) */
    "cred03.lbm", /* 0x21d (541) */
    "youlose1.lbm", /* 0x21e (542) */
    "button2.lbm" /* 0x21f (543) */
};

byte  far g_file_flags[544];
dword far g_file_sizes[544];
dword far g_file_pos[544];
dword far g_file_aux[544];
int   far g_file_handles[544];
