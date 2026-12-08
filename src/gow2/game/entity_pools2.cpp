// SuperMedo God of War Collection PC - decompiled GOW2: the entity pools' free functions. GOW2 keeps one pool per
// kind of entity record in g_00575200[15] (made on first use); each kind's deleting destructor gives its record back
// through its own copy of the same 48-byte function (0x18654.. one every 0x30 bytes, pool 2.. 13). GOW1 has one of
// these (ai1_free 0x10808, the soldier template pool); [1] is the creature AI table pool (0x18624, shared with GOW1).
#include "gow1/mem/heap.h"

extern "C" {
extern gowc::be<gowc::u32> g_00575200[15];   // the entity pools: [12] the level object records, [13] the spawn records
}

namespace gowc::game {

// a record given back to entity pool `i`
void entity_pool_free2(u32 i, void* p) { mem::pool_free(ptr<mem::Pool>(u32(g_00575200[i])), p); }

// @gow2 00018654  a record given back to entity pool 2 (0x575208)
void entity_pool2_free2(void* p) { entity_pool_free2(2, p); }

// @gow2 00018684  a record given back to entity pool 3 (0x57520c)
void entity_pool3_free2(void* p) { entity_pool_free2(3, p); }

// @gow2 000186b4  a record given back to entity pool 4 (0x575210)
void entity_pool4_free2(void* p) { entity_pool_free2(4, p); }

// @gow2 000186e4  a record given back to entity pool 5 (0x575214)
void entity_pool5_free2(void* p) { entity_pool_free2(5, p); }

// @gow2 00018714  a record given back to entity pool 6 (0x575218)
void entity_pool6_free2(void* p) { entity_pool_free2(6, p); }

// @gow2 00018744  a record given back to entity pool 7 (0x57521c)
void entity_pool7_free2(void* p) { entity_pool_free2(7, p); }

// @gow2 00018774  a record given back to entity pool 8 (0x575220)
void entity_pool8_free2(void* p) { entity_pool_free2(8, p); }

// @gow2 000187a4  a record given back to entity pool 9 (0x575224)
void entity_pool9_free2(void* p) { entity_pool_free2(9, p); }

// @gow2 000187d4  a record given back to entity pool 10 (0x575228)
void entity_pool10_free2(void* p) { entity_pool_free2(10, p); }

// @gow2 00018804  a record given back to entity pool 11 (0x57522c)
void entity_pool11_free2(void* p) { entity_pool_free2(11, p); }

// @gow2 00018834  a record given back to entity pool 12 (0x575230)
void entity_pool12_free2(void* p) { entity_pool_free2(12, p); }

// @gow2 00018864  a record given back to entity pool 13 (0x575234)
void entity_pool13_free2(void* p) { entity_pool_free2(13, p); }

}  // namespace gowc::game
