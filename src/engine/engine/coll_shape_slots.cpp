// SuperMedo God of War Collection PC - decompiled, shared by GOW1 and GOW2: the collision shapes' trivial slots
// (moved from src/gow1/engine/collision.cpp). The mesh's kind (+0x30) and joint (+0x28) sit at
// the same offsets in both games' meshes (GOW2's CollisionMesh2 is in src/gow2/engine/coll_record2.cpp).
#include "gow1/engine/collision.h"

namespace gowc::engine {

// @gow1 00388edc  @gow1 00388ee0 @gow2 00421618 @gow2 0042161c (view_no_camera: the same empty body)
void shape_view_pass(CollShape*, u32) {}
// @gow1 00388ee4 @gow2 0042160c
void shape_view_at(CollShape*, Vec4, u32) {}

// @gow1 00388ef0 @gow2 00421620
u32 collision_mesh_kind(CollShape* s) { return static_cast<CollisionMesh*>(s)->kind; }

// @gow1 00388ef8 @gow2 00421628
u32 collision_mesh_joint(CollShape* s) { return static_cast<CollisionMesh*>(s)->joint_index; }

// @gow1 00388eb8 @gow1 00388ebc @gow1 00388ec0 @gow2 004215f4 @gow1 00388ecc @gow1 00388ed0 @gow2 00421600
// @gow1 00388ed4  the no-op slots 0x30..0x48
void shape_nop(CollShape*) {}
// @gow1 00388ec4 @gow2 004215f8 @gow2 00421604  the same, returning 0 (GOW2's sheet: no bounds (slot 0x0c, so it is
// not put in a sphere table) and no joint (slot 0x14)); GOW1's table names shape_nop for it (nothing reads it there)
u32 shape_zero(CollShape*) { return 0; }

// @gow1 00166798 @gow2 0025c4c8  (never hits)
s32 collision_mesh_hit_sphere2(CollShape*, Vec4, Vec4) { return 0; }

}  // namespace gowc::engine
