// GOW2's sound SPU program images, as the PPU function scan sees them.
//
// GOW2 embeds the next-synth (0x4ee900) and effects DSP (0x4ffe80) SPU ELFs byte for byte as GOW1 does (// rechecked word by word over the scan's "functions" below: all words equal, the regions only 16 bytes
// apart in where the scan cut them). The scan lists runs of their code as PPU "functions". The SPU code they hold
// is decompiled in src/gow1/spu (built into gow2 through src/gow2/shared_extra.txt), where GOW1's matching scan
// "functions" carry their @gow1-inline tags:
//   GOW1 0x4b2610 (34120 B, nsynth LS 0xa118..: filter design, next_synth_spu.cpp)  = GOW2 0x4f4f20 (34104 B)
//   GOW1 0x4c144c (12524 B, effects DSP: lr1_dsp.cpp)                                = GOW2 0x503d5c (12508 B)
//   GOW1 0x4c4538 (20264 B, effects DSP: lr1_reverb.cpp)                             = GOW2 0x506e38 (20264 B)
// The tags are kept here because src/gow1/spu is
//
// @gow2-inline 004f4f20  (next_synth_spu.cpp, as GOW1 0x4b2610)
// @gow2-inline 00503d5c  (lr1_dsp.cpp, as GOW1 0x4c144c)
// @gow2-inline 00506e38  (lr1_reverb.cpp, as GOW1 0x4c4538)
