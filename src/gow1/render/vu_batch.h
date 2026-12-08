// SuperMedo God of War Collection PC - decompiled GOW1: the VU1 batch packet builder. A batch keeps two
// chains (slots 0 / 1) of DMA tags, one REF per record, each record's VIF packet built at the batch's
// cursor: the head codes, an UNPACK of the VU base, up to four UNPACK blocks (kinds 0..3, from the info's
// flags 1 / 2 / 4 / 8; kind 3 between two STMODs), the tail code and padding. The VU input buffer rotates
// through 0, 0x155 and 0x2ab (triple buffering), and the record's MSCAL picks the matching program entry.
#pragma once
#include "gowc/types.h"

namespace gowc::render {

struct VuBatchInfo {
    u8 _00[8];
    be<u32> flags;          // 0x08 bits 0..3: kinds 0, 1, 2, 3; 0x20: the chains are not the batch's;
                            //      0x40: one chain for both slots
    be<u32> head_code2;     // 0x0c
    be<u32> head_field;     // 0x10 (shifted to bit 15 of the second head code)
    u8 _14[0x2c - 0x14];
    be<u32> _2c;            // 0x2c with _30 and the records, the chain's extra bytes
    be<u32> block_qwords;   // 0x30 qwords of each UNPACK block
    be<s32> records;        // 0x34
};
GOWC_OFFSET(VuBatchInfo, block_qwords, 0x30);

// a chain's DMA tag block: a header, then a REF per record from +0x20, a RET and a zero word
struct VuChain {
    be<u32> kind;           // 0x00 0x1d
    be<u32> builds;         // 0x04 records built through this chain
    be<u16> _08;            // 0x08 0
    be<u16> _0a;            // 0x0a 1
    be<u32> _0c;            // 0x0c 1
    be<s32> _10;            // 0x10 0x10 with info flag 4, else 0
    be<s32> _14;            // 0x14 -0x11 with info flag 4, else -1
    u8 _18;                 // 0x18 1
    u8 _19;                 // 0x19 0
    be<u16> phase;          // 0x1a builds % 3
    be<u16> _1c;            // 0x1c 0
    be<u16> _1e;            // 0x1e 0
    be<u32> tags[1][4];     // 0x20 (open-ended)
};
GOWC_OFFSET(VuChain, tags, 0x20);

struct VuRecord {
    bep<be<u32>> start[2];   // 0x00 the record's packet, per slot
    be<s32> head_words;      // 0x08 words from the start to the head codes' end
    be<s32> block_word[4];   // 0x0c per kind: words from the start to its UNPACK data
};
GOWC_SIZE(VuRecord, 0x1c);

// a world node (c13_part_base) that owns its packets
struct VuBatch {
    u8 _00[0x1c];
    bep<VuBatchInfo> info;    // 0x1c
    u8 _20[0xd0 - 0x20];
    be<u32> source;           // 0xd0 (+8 -> a model whose parts decide kind 3's STMOD)
    u8 _d4[0xdc - 0xd4];
    be<f32> _dc[4];           // 0xdc 0
    bep<VuChain> chain[2];    // 0xec per slot
    be<u32> head;             // 0xf4 the first VIF code
    be<u32> tail;             // 0xf8 the code after the blocks
    be<u32> head_codes[4];    // 0xfc
    be<u32> unpack[4];        // 0x10c per kind: the UNPACK code (the VU base is added)
    be<u32> cycle;            // 0x11c
    be<u32> unpack_addr[4];   // 0x120 per kind: the VU address (and flags) of its UNPACK
    be<u32> vu_base;          // 0x130 0, 0x155, 0x2ab
    be<u32> chain_bytes;      // 0x134 a heap chain's size
    bep<be<u32>> cursor;      // 0x138
    bep<VuRecord> record;     // 0x13c
    u8 built;                 // 0x140 records built since the reset
    u8 _141;
    u8 slot;                  // 0x142 the slot last asked for
    u8 single;                // 0x143 0: the arena commit measures chain 1, else chain 0
    be<u32> handle;           // 0x144 a render handle, freed with the batch
    be<u32> _148;             // 0x148 0
};
GOWC_OFFSET(VuBatch, chain, 0xec);
GOWC_OFFSET(VuBatch, vu_base, 0x130);
GOWC_OFFSET(VuBatch, slot, 0x142);

// the node from its definition, the handle, the records, the VU addresses (2 + 1 per kind 1 / 2 / 3 block
// before it), the codes, then the chains built: none with flag 0x20, one shared with 0x40, else one per slot
void vu_batch_construct(VuBatch* b, const VuBatchInfo* def);                       // 0x1716d4 / 0x171978
// the VIF codes from the info: STCYCL head / tail, the head codes, the four UNPACK codes
void vu_batch_init_codes(VuBatch* b);                                              // 0x170ca0
// a chain header for the info's records: at the frame arena's start with info flag 0x20, else on the heap
VuChain* vu_batch_alloc_chain(VuBatch* b);                                         // 0x1714ec
// both chains dropped, a new one for the slot the commit measures, and that slot reset
void vu_batch_new_chain(VuBatch* b);                                               // 0x171664
be<u32>* vu_batch_block(VuBatch* b, be<u32>* p, s32 kind, s32 record, s32 slot);   // 0x170d6c
void vu_batch_build(VuBatch* b, s32 record, s32 slot);                             // 0x170e18
void vu_batch_reset(VuBatch* b, s32 slot);                                         // 0x1711d0
void vu_batch_build_all(VuBatch* b, s32 slot);                                     // 0x17122c
// qword `qword` of a record's kind-`kind` UNPACK data; the record is built first when it is not yet
be<u32>* vu_batch_data(VuBatch* b, s32 kind, s32 qword, s32 record, s32 slot);     // 0x1712a4

// the frame arena (g_video.arena) moved past the chain's packets, rounded up to a qword
void vu_batch_commit(VuBatch* b);                                                  // 0x1713fc
// the handle, the chains (unless borrowed) and the records freed, the object detached
void vu_batch_destruct(VuBatch* b);                                                // 0x171450 / 0x171360

}  // namespace gowc::render

namespace gowc::render::vif {
// at the write cursor (qword aligned): a DMA REF of qwc qwords at addr, STCYCL 1,1 and an UNPACK V4-32 of
// qwc qwords to vu_addr
void ref_unpack(u32 addr, u32 qwc, u32 vu_addr);                                   // 0x170c18
}  // namespace gowc::render::vif
