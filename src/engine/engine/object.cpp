// SuperMedo God of War Collection PC - decompiled GOW1 / GOW2 (same code): object definitions, transform
// nodes, child lists, matrix rotations and the animation player's channel walks (see gow1/engine/object.h).
// Moved verbatim from src/gow1/engine/object.cpp so gow2 builds them too; the functions
// whose GOW2 code differs stay there.
#include "gow1/render/view.h"
#include "gow1/engine/object.h"
#include "gow1/engine/camera.h"
#include "gow1/core/trig.h"

#include "gow1/engine/model.h"
#include "gow1/mem/heap.h"
#include <cmath>

namespace gowc::engine {
be<u64> g_xform_stamp = 1;   // @gow1 0052b228 @gow2 0056b8b0
namespace {

// rows of 4 floats compared one by one (the order matters only for NaN, where != is true)
bool rows_identity(const Mat4* m) {
    static const f32 id[12] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0};
    for (int i = 0; i < 12; i++)
        if (f32(m->m[i]) != id[i]) return false;
    return true;
}
bool last_row_identity(const Mat4* m) {
    return !(f32(m->m[12]) != 0.0f || f32(m->m[13]) != 0.0f || f32(m->m[14]) != 0.0f ||
             f32(m->m[15]) != 1.0f);
}
void copy_floats(be<f32>* dst, const be<f32>* src, int n) {
    for (int i = 0; i < n; i++) dst[i] = src[i];
}
void set_identity(Mat4* m) {
    for (int i = 0; i < 16; i++) m->m[i] = (i % 5 == 0) ? 1.0f : 0.0f;
}
}  // namespace

// ---------------------------------------------------------------------------------------------------------
// world matrices (moved from src/gow1/engine/object.cpp: Model's fields move in GOW2, model.h has
// both layouts)

// Rebuilds the world matrix if it is older than what it depends on. Returns true if it was rebuilt.
// (moved from src/gow1/engine/object.cpp) nonzero: the node's joint is visible (no joint, owner or
// model: 1)
// @gow1 001571b4 @gow2 0024b10c
u32 node_joint_visible(Node* n) {
    s32 j = s16(n->joint);
    if (j < 0 || !n->owner) return 1;
    Model* m = n->owner->model;
    if (!m) return 1;
    return (1u << (j & 31)) & u32(m->joint_visible[u32(j) >> 5]);
}

// @gow1 001572f4 @gow2 0024b408
bool node_update_world(WorldNode* n, u64 stamp) {
    Instance* owner = n->owner;
    s32 joint = s16(n->joint);
    Mat4 m;
    if (owner && joint != kJointNone) {
        if (joint == kJointOwnerSkel) {
            const Mat4* parent = &owner->local;
            u64 skel_stamp = owner->model->stamp;
            if (s16(owner->joint) != kJointNone) {
                if (u64(owner->stamp) != u64(g_xform_stamp)) node_update_world(owner, g_xform_stamp);
                parent = &owner->world;
            }
            if (u64(owner->stamp) <= u64(n->stamp) && skel_stamp != 0 && skel_stamp <= u64(n->stamp)) {
                n->stamp = stamp;
                return false;
            }
            Model* model = owner->model;
            const Mat4* root = model_root_matrix(model);
            Mat4 t;
            gowc::render::mat4_mul(&t, &n->local, root);
            gowc::render::mat4_mul(&m, &t, parent);
        } else if (joint == kJointOwner) {
            const Mat4* parent = &owner->local;
            if (s16(owner->joint) != kJointNone) {
                if (u64(owner->stamp) != u64(g_xform_stamp)) node_update_world(owner, g_xform_stamp);
                parent = &owner->world;
            }
            if (u64(owner->stamp) <= u64(n->stamp)) {
                n->stamp = stamp;
                return false;
            }
            gowc::render::mat4_mul(&m, &n->local, parent);
        } else {
            Model* model = owner->model;
            if (u64(model->stamp) != u64(g_xform_stamp)) model_update(model, g_xform_stamp);
            u64 ms = model->stamp;
            if (ms != 0 && u64(n->stamp) >= ms) {
                n->stamp = stamp;
                return false;
            }
            gowc::render::mat4_mul(&m, &n->local, &model->world_joints.get()[joint]);
        }
        n->world = m;
        n->stamp = stamp;
        return true;
    }
    if (u64(n->stamp) == 0) {
        n->world = n->local;
        n->stamp = stamp;
        return false;
    }
    n->stamp = stamp;
    return false;
}

// ---------------------------------------------------------------------------------------------------------
// definitions

// @gow1 00156d54 @gow2 0024acac
void objdef_clear_xform(ObjDef* d) { d->xform = 0; }

// @gow1 00156d60 @gow1 00157194 @gow2 0024b0cc @gow2 0024b0ec
void objdef_init(ObjDef* d, u32 id, u32 b) {
    d->id = id;
    d->_04 = b;
    d->sub = -1;
    d->joint = -1;
    objdef_clear_xform(d);
}

// @gow1 00157140 @gow2 0024af84 @gow1 00157214 @gow2 0024b1f8
void objdef_init_from(ObjDef* d, const ObjDefSrc* src, u32 b) {
    d->_04 = b;
    d->id = src->id;
    d->joint = src->joint;
    d->sub = src->sub;
    d->xform = pack_xform(&src->local);
}

// @gow1 00156d80 @gow2 0024acb8
u32 pack_xform(const Mat4* m) {
    bool rot_identity = rows_identity(m);
    bool no_projection = last_row_identity(m);
    if (rot_identity) {
        if (no_projection) return kXfIdentity;
        auto* t = static_cast<Vec4*>(mem::alloc(0x10));
        copy_floats(&t->x, &m->m[12], 4);
        return addr_of(t) | kXfTranslation;
    }
    if (no_projection) {
        auto* r = static_cast<be<f32>*>(mem::alloc(0x30));
        copy_floats(r, m->m, 12);
        return addr_of(r) | kXfRotation;
    }
    auto* f = static_cast<Mat4*>(mem::alloc(0x40));
    copy_floats(f->m, m->m, 16);
    return addr_of(f) | kXfFull;
}

// @gow1 00157a20 @gow2 0024b978
void unpack_xform(u32 packed, Mat4* out) {
    u32 kind = packed & 3;
    const be<f32>* data = ptr<be<f32>>(packed & ~3u);
    if (kind == kXfFull) {
        copy_floats(out->m, data, 16);
        return;
    }
    set_identity(out);
    if (kind == kXfRotation)
        copy_floats(out->m, data, 12);
    else if (kind == kXfTranslation)
        copy_floats(&out->m[12], data, 4);
}

// @gow1 00157ba8 @gow2 0024bb00
void objdef_get_xform(const ObjDef* d, Mat4* out) { unpack_xform(d->xform, out); }

// ---------------------------------------------------------------------------------------------------------
// headers and nodes

void obj_header_init(ObjHdr* o, const ObjDef* def) {
    o->id = (u32(def->id) & 0x0fffffff) | kObjLive;
    o->state = kObjStateNew;
    o->prev = nullptr;
    o->next = nullptr;
    o->guard = 0xdeadbeef;
}

void node_touch(Node* n) {
    u64 s = u64(g_xform_stamp) + 1;
    g_xform_stamp = s;
    n->stamp = s16(n->joint) == kJointNone ? s : 0;
}

// @gow1 0015704c @gow2 0024afd8 @gow1 0015792c @gow2 0024b884
void node_init_identity(Node* n, const ObjDef* def) {
    obj_header_init(n, def);
    n->owner = nullptr;
    n->def = def;
    n->stamp = 0;
    n->joint = -1;
    n->attach = -1;
    set_identity(&n->local);
    node_touch(n);
}

// @gow1 00157bb0 @gow2 0024bb08
void node_set_from_def(Node* n, const ObjDef* def) {
    objdef_get_xform(def, &n->local);
    n->joint = def->joint;
    n->attach = def->sub;
    node_touch(n);
}

// @gow1 00157c40 @gow2 0024bb98 @gow2 0024bc08 @gow1 00157cb0
void node_init(Node* n, const ObjDef* def) {
    obj_header_init(n, def);
    n->def = def;
    n->owner = nullptr;
    n->stamp = 0;
    node_set_from_def(n, def);
}

// @gow1 00157d20 @gow2 0024bc78 @gow2 0024bcfc @gow1 00157da4
void world_node_init(WorldNode* n, const ObjDef* def) {
    node_init(n, def);
    set_identity(&n->world);
}

// @gow1 00157e28 @gow2 0024bd80 @gow2 0024be04 @gow1 00157eac
void world_node_init_identity(WorldNode* n, const ObjDef* def) {
    node_init_identity(n, def);
    set_identity(&n->world);
}

// ---------------------------------------------------------------------------------------------------------
// child lists

// @gow1 00157f30 @gow2 0024bf60
void instance_destroy_children(Instance* owner, u32 slot) {
    void* link = owner->children[slot];
    while (link) {
        void* next = *static_cast<bep<void>*>(link);
        Obj* o = obj_from_link(link);
        ObjClass* c = obj_class_of(o);
        c->vt->destroy(c, o);
        link = next;
    }
}

// @gow1 00157fc8 @gow2 0024bff8
void instance_add_child(Instance* owner, Obj* child) {
    child->owner = owner;
    bep<void>& head = owner->children[child_slot(obj_class(child->id))];
    child->sibling = static_cast<Obj*>(head.get());
    head = &child->sibling;
}

// @gow1 00157ffc @gow2 0024c02c
void instance_remove_child(Instance* owner, Obj* child) {
    auto* p = reinterpret_cast<bep<void>*>(&owner->children[child_slot(obj_class(child->id))]);
    for (;;) {
        auto* next = static_cast<bep<void>*>(p->get());
        if (next == reinterpret_cast<bep<void>*>(&child->sibling)) break;
        p = next;
    }
    *p = child->sibling.get();
    child->owner = nullptr;
}

// @gow1 00158040 @gow2 0024c070 @gow1 0015891c @gow2 0024c3fc
void obj_detach(Obj* o) {
    if (!o->owner) return;
    instance_remove_child(o->owner, o);
}

// @gow1 00158058 @gow2 0024c088
void instance_set_callback(Instance* in, void (*cb)(Instance*, u32, u32), u32 arg) {
    in->callback_arg = arg;
    in->callback = cb;
}

// @gow1 00158064 @gow2 0024c094
auto instance_get_callback(Instance* in, u32* arg) -> void (*)(Instance*, u32, u32) {
    if (arg) *arg = in->callback_arg;
    return in->callback;
}

// @gow1 0015807c @gow2 0024c0ac
void instance_notify(Instance* in, u32 event) {
    if (!in->callback) return;
    in->callback(in, event, in->callback_arg);
}

// @gow1 0015839c @gow2 0024c1fc
Obj* instance_find_child(Instance* owner, const ObjDef* def, u32 cls) {
    for (void* link = owner->children[child_slot(cls)]; link; link = *static_cast<bep<void>*>(link)) {
        Obj* o = obj_from_link(link);
        if (o->def.get() == def) return o;
    }
    return nullptr;
}

// in the first 13 lists
// @gow1 00158934 @gow2 0024c414
Obj* instance_find_child_any(Instance* owner, const ObjDef* def) {
    for (int slot = 0; slot < 13; slot++) {
        for (void* link = owner->children[slot]; link; link = *static_cast<bep<void>*>(link)) {
            Obj* o = obj_from_link(link);
            if (o->def.get() == def) return o;
        }
    }
    return nullptr;
}

// Activates every inactive child of class 3 (the animation players) through its manager.
// @gow1 00158478 @gow2 0024cdc4
void instance_activate_anims(Instance* owner) {
    for (void* link = owner->children[child_slot(kClassAnim)]; link;) {
        Obj* o = obj_from_link(link);
        link = *static_cast<bep<void>*>(link);
        if (u16(o->state) & kObjStateActive) continue;
        ObjClass* c = obj_class_of(o);
        c->vt->activate(c, o);
    }
}

static f32 rot_add(f64 a, f32 x, f64 b, f32 y) { return f32(a * f64(x) + f64(f32(b * f64(y)))); }
static f32 rot_sub(f64 a, f32 x, f64 b, f32 y) { return f32(a * f64(x) - f64(f32(b * f64(y)))); }

// @gow1 001ccd50 @gow2 002b87b8
void mat_rotate_x(Mat4* m, f32 a) {
    const f64 c = math::sin_cos(a, 1);
    const f64 s = math::sin_cos(a, 0);
    for (int r = 0; r < 3; r++) {
        const f32 y = m->m[r * 4 + 1];
        const f32 z = m->m[r * 4 + 2];
        m->m[r * 4 + 2] = rot_add(c, z, s, y);
        m->m[r * 4 + 1] = rot_sub(c, y, s, z);
    }
}

// @gow1 001ccc8c @gow2 002b8ed0
void mat_rotate_y(Mat4* m, f32 a) {
    const f64 c = math::sin_cos(a, 1);
    const f64 s = math::sin_cos(a, 0);
    for (int r = 0; r < 3; r++) {
        const f32 x = m->m[r * 4 + 0];
        const f32 z = m->m[r * 4 + 2];
        m->m[r * 4 + 0] = rot_add(s, z, c, x);
        m->m[r * 4 + 2] = rot_sub(c, z, s, x);
    }
}

// @gow1 001cc748 @gow2 002b898c
void mat_rotate_z(Mat4* m, f32 a) {
    const f64 c = math::sin_cos(a, 1);
    const f64 s = math::sin_cos(a, 0);
    for (int r = 0; r < 3; r++) {
        const f32 x = m->m[r * 4 + 0];
        const f32 y = m->m[r * 4 + 1];
        m->m[r * 4 + 1] = rot_add(c, y, s, x);
        m->m[r * 4 + 0] = rot_sub(c, x, s, y);
    }
}

// @gow1 001cc808 @gow2 002b8a4c
void mat_look_at(Mat4* out, Vec4 eye, Vec4 at, Vec4 up, f32 roll, Mat4* inv) {
    const f32 ex = eye.x, ey = eye.y, ez = eye.z;
    f32 fx = f32(at.x) - ex, fy = f32(at.y) - ey, fz = f32(at.z) - ez;
    for (int i = 0; i < 16; ++i) out->m[i] = (i % 5 == 0) ? 1.0f : 0.0f;
    const f32 ux = up.x, uy = up.y, uz = up.z;
    f32 len = std::sqrt(std::fmaf(fz, fz, std::fmaf(fx, fx, fy * fy)));
    if (len != 0.0f) {
        const f32 r = 1.0f / len;
        fz *= r, fx *= r, fy *= r;
    }
    // side = forward x up
    f32 sy = std::fmaf(ux, fz, -(uz * fx));
    f32 sx = std::fmaf(uz, fy, -(uy * fz));
    f32 sz = std::fmaf(uy, fx, -(ux * fy));
    len = std::sqrt(std::fmaf(sz, sz, std::fmaf(sx, sx, sy * sy)));
    if (len != 0.0f) {
        const f32 r = 1.0f / len;
        sz *= r, sx *= r, sy *= r;
    }
    // up' = side x forward
    f32 vy = std::fmaf(sz, fx, -(sx * fz));
    f32 vx = std::fmaf(sy, fz, -(sz * fy));
    f32 vz = std::fmaf(sx, fy, -(sy * fx));
    len = std::sqrt(std::fmaf(vz, vz, std::fmaf(vx, vx, vy * vy)));
    if (len != 0.0f) {
        const f32 r = 1.0f / len;
        vz *= r, vx *= r, vy *= r;
    }
    out->m[0] = sx, out->m[1] = vx, out->m[2] = -fx, out->m[3] = 0.0f;
    out->m[4] = sy, out->m[5] = vy, out->m[6] = -fy, out->m[7] = 0.0f;
    out->m[8] = sz, out->m[9] = vz, out->m[10] = -fz, out->m[11] = 0.0f;
    out->m[15] = 1.0f;
    out->m[14] = std::fmaf(ez, fz, std::fmaf(ex, fx, ey * fy));
    out->m[12] = std::fmaf(ez, -sz, std::fmaf(ey, -sy, -(sx * ex)));
    out->m[13] = std::fmaf(ez, -vz, std::fmaf(ey, -vy, -(vx * ex)));
    if (roll != 0.0f) {
        Mat4 rot, tmp;
        for (int i = 0; i < 16; ++i) rot.m[i] = (i % 5 == 0) ? 1.0f : 0.0f;
        mat_rotate_z(&rot, -roll);
        render::mat4_mul(&tmp, out, &rot);
        *out = tmp;
    }
    if (!inv) return;
    for (int r = 0; r < 4; ++r)
        for (int c = 0; c < 4; ++c) inv->m[r * 4 + c] = f32(out->m[c * 4 + r]);
    inv->m[3] = 0.0f, inv->m[7] = 0.0f, inv->m[11] = 0.0f;
    inv->m[15] = 1.0f, inv->m[12] = ex, inv->m[13] = ey, inv->m[14] = ez;
}

// @gow1 001ccec4 @gow2 002b9044  the rows rotated about x, then y, then z (in place)
void mat_rotate_xyz(Mat4* m, f32 x, f32 y, f32 z) {
    mat_rotate_x(m, x);
    mat_rotate_y(m, y);
    mat_rotate_z(m, z);
}

// @gow1 001cc4f0 @gow2 002b83f4  rows 0 and 1 normalized (when not zero), row 2 = row 0 x row 1, row 1 = row 2 x row 0; the
// fourth column and the translation copied
Mat4* mat4_orthonormalize(Mat4* out, const Mat4* in) {
    auto I = [&](u32 i) { return f32(in->m[i]); };
    f32 x0 = I(0), x1 = I(1), x2 = I(2);
    const f32 lx = std::sqrt(std::fmaf(x2, x2, std::fmaf(x0, x0, x1 * x1)));
    if (lx != 0.0f) {
        const f32 k = 1.0f / lx;
        x2 = x2 * k;
        x0 = x0 * k;
        x1 = x1 * k;
    }
    f32 y0 = I(4), y1 = I(5), y2 = I(6);
    const f32 ly = std::sqrt(std::fmaf(y2, y2, std::fmaf(y0, y0, y1 * y1)));
    if (ly != 0.0f) {
        const f32 k = 1.0f / ly;
        y2 = k * y2;
        y0 = k * y0;
        y1 = k * y1;
    }
    const f32 z0 = std::fmaf(y2, x1, -(y1 * x2));
    const f32 z1 = std::fmaf(y0, x2, -(y2 * x0));
    const f32 z2 = std::fmaf(y1, x0, -(y0 * x1));
    out->m[3] = in->m[3];
    out->m[0] = x0;
    out->m[2] = x2;
    out->m[1] = x1;
    out->m[7] = in->m[7];
    out->m[11] = in->m[11];
    for (u32 i = 12; i < 16; ++i) out->m[i] = in->m[i];
    out->m[9] = z1;
    out->m[8] = z0;
    out->m[10] = z2;
    out->m[6] = std::fmaf(z0, x1, -(z1 * x0));
    out->m[5] = std::fmaf(z2, x0, -(z0 * x2));
    out->m[4] = std::fmaf(z1, x2, -(z2 * x1));
    return out;
}

// @gow1 001cce14 @gow2 002b8f94
void mat_from_angles(f32 x, f32 y, f32 z, Mat4* out) {
    for (int i = 0; i < 16; i++) out->m[i] = (i % 5 == 0) ? 1.0f : 0.0f;
    mat_rotate_x(out, x);
    mat_rotate_y(out, y);
    mat_rotate_z(out, z);
}

// @gow1 001ccf1c @gow2 002b909c  the rotation by the angles x, then y, then z (rows 0..2 written, their w 0; row 3 left as
// it is). The PS3 code has a case for each set of zero angles; those give the same values as this one
// (a zero angle's sine 0 and cosine 1), short of the sign of a zero.
void mat_rotation(f32 x, f32 y, f32 z, Mat4* out) {
    if (x == 0.0f && y == 0.0f && z == 0.0f) {
        for (int i = 0; i < 12; i++) out->m[i] = (i % 5 == 0) ? 1.0f : 0.0f;
        return;
    }
    const f32 cx = math::sin_cos(x, 1), sx = math::sin_cos(x, 0);
    const f32 cy = math::sin_cos(y, 1), sy = math::sin_cos(y, 0);
    const f32 cz = math::sin_cos(z, 1), sz = math::sin_cos(z, 0);
    const f32 sxsy = sx * sy, cxsy = cx * sy;
    out->m[0] = cy * cz;
    out->m[1] = cy * sz;
    out->m[2] = -sy;
    out->m[3] = 0.0f;
    out->m[4] = std::fma(cz, sxsy, cx * -sz);
    out->m[5] = std::fma(sz, sxsy, cx * cz);
    out->m[6] = sx * cy;
    out->m[7] = 0.0f;
    out->m[8] = std::fma(cz, cxsy, sx * sz);
    out->m[9] = std::fma(sz, cxsy, cz * -sx);
    out->m[10] = cx * cy;
    out->m[11] = 0.0f;
}

// a *= b on the 3x3 parts (rows of a times b); a's column 3 of rows 0..2 becomes 0.
// @gow1 001cc170 @gow2 002b806c
void mat3_mul_in_place(be<f32>* a, const be<f32>* b) {
    f32 r[9];
    for (u32 i = 0; i < 3; ++i) {
        const f32 a0 = a[i * 4], a1 = a[i * 4 + 1], a2 = a[i * 4 + 2];
        for (u32 j = 0; j < 3; ++j) r[i * 3 + j] = std::fmaf(a2, b[8 + j], std::fmaf(a0, b[j], a1 * f32(b[4 + j])));
    }
    for (u32 i = 0; i < 3; ++i) {
        a[i * 4] = r[i * 3];
        a[i * 4 + 1] = r[i * 3 + 1];
        a[i * 4 + 2] = r[i * 3 + 2];
        a[i * 4 + 3] = 0.0f;
    }
}

// @gow1 00117590 @gow2 0020ea9c  the ring at anim+0x20 (next at each node's +0, object 4 bytes behind): vcall slot 10
void anim_player_reset(Obj* anim, u32 a, u32 b) {
    auto* head = reinterpret_cast<u8*>(anim) + 0x20;
    for (u8* n = (*reinterpret_cast<bep<u8>*>(head)).get(); n != head; n = (*reinterpret_cast<bep<u8>*>(n)).get()) {
        vcall<void>(n ? n - 4 : nullptr, 10, a, b);
    }
}

// @gow1 00116f64 @gow2 0020e508  the channel of the ring whose slot 7 (its layer) is `layer` (0: none)
u8* anim_player_channel(Obj* anim, u32 layer) {
    auto* head = reinterpret_cast<u8*>(anim) + 0x20;
    for (u8* n = (*reinterpret_cast<bep<u8>*>(head)).get(); n != head; n = (*reinterpret_cast<bep<u8>*>(n)).get()) {
        u8* ch = n ? n - 4 : nullptr;
        if (vcall<u32>(ch, 7) == layer) return ch;
    }
    return nullptr;
}

// @gow1 0011f638 @gow2 00210658  (moved from src/gow1/engine/level_sets.cpp)
// the first entry of the list at +0x18 whose own list (+0xc) is not empty (0: none)
u8* anim_first_busy(u8* x) {
    auto word = [](const u8* p, u32 off) { return u32(*reinterpret_cast<const be<u32>*>(p + off)); };
    u32 head = word(x, 0x18);
    u32 cur = head ? head - 4 : 0;
    for (;;) {
        const u32 self = cur ? cur + 4 : 0;
        if (addr_of(x) + 0x18 == self) return nullptr;
        const u32 c = word(ptr<u8>(cur), 0xc);
        const u32 r = c ? c - 4 : 0;
        const u32 cmp = (c && r) ? c : 0;
        if (cur + 0xc != cmp) return ptr<u8>(r);
        const u32 n = word(ptr<u8>(cur), 4);
        cur = n ? n - 4 : 0;
    }
}

// @gow1 0011703c @gow2 0020e5e0  every channel of the ring gets slot 12 with `a`
void anim_player_notify_all(Obj* anim, s32 a) {
    auto* head = reinterpret_cast<u8*>(anim) + 0x20;
    for (u8* n = (*reinterpret_cast<bep<u8>*>(head)).get(); n != head; n = (*reinterpret_cast<bep<u8>*>(n)).get())
        vcall<void>(n ? n - 4 : nullptr, 12, a);
}

// @gow1 0012072c @gow2 00211730  a channel's entries' flags (+0x30) together: its groups (ring at +0x18, links at +4) and
// each group's entries (ring at +0xc, links at +4)
u32 anim_channel_flags(u8* ch) {
    u32 r = 0;
    u8* gh = ch + 0x18;
    for (u8* gl = (*reinterpret_cast<bep<u8>*>(gh)).get(); gl != gh;) {
        u8* g = gl - 4;
        u8* eh = g + 0xc;
        for (u8* el = (*reinterpret_cast<bep<u8>*>(eh)).get(); el != eh;) {
            u8* e = el - 4;
            r |= u32(*reinterpret_cast<be<u32>*>(e + 0x30));
            el = (*reinterpret_cast<bep<u8>*>(e + 4)).get();
        }
        gl = (*reinterpret_cast<bep<u8>*>(g + 4)).get();
    }
    return r;
}

// @gow1 001177c0 @gow2 0020eccc  every channel's flags together (anim_channel_flags; bit 0: still running)
u32 anim_player_flags(Obj* anim) {
    u32 r = 0;
    auto* head = reinterpret_cast<u8*>(anim) + 0x20;
    for (u8* n = (*reinterpret_cast<bep<u8>*>(head)).get(); n != head; n = (*reinterpret_cast<bep<u8>*>(n)).get())
        r |= anim_channel_flags(n ? n - 4 : nullptr);
    return r;
}

// @gow1 00116d44 @gow2 0020e47c  every channel of the ring gets slot 3
void anim_player_restart(Obj* anim) {
    auto* head = reinterpret_cast<u8*>(anim) + 0x20;
    for (u8* n = (*reinterpret_cast<bep<u8>*>(head)).get(); n != head; n = (*reinterpret_cast<bep<u8>*>(n)).get())
        vcall<void>(n ? n - 4 : nullptr, 3);
}

namespace {
template <class F>
void anim_for_each_channel(Obj* anim, F f) {
    auto* head = reinterpret_cast<u8*>(anim) + 0x20;
    for (u8* n = (*reinterpret_cast<bep<u8>*>(head)).get(); n != head; n = (*reinterpret_cast<bep<u8>*>(n)).get())
        f(n ? n - 4 : nullptr);
}
}  // namespace

// @gow1 0011763c @gow2 0020eb48
void anim_player_clear_eval_flags(Obj* anim, u32 mask) {
    anim_for_each_channel(anim, [&](u8* ch) { class3_channel_clear_eval_flags(ch, mask); });
}

// @gow1 001178c4 @gow2 0020edd0
void anim_player_set_eval_flags(Obj* anim, u32 mask) {
    anim_for_each_channel(anim, [&](u8* ch) { class3_channel_set_eval_flags(ch, mask); });
}

// @gow1 00157268 @gow2 0024b16c
u8* node_find_channel(Node* n) {
    Instance* owner = n->owner;
    if (!owner || !owner->model) return nullptr;
    Obj* player = owner->model->anim;
    if (!player) return nullptr;
    s32 id = s16(n->attach);
    if (id < 0) return nullptr;
    u32 head = addr_of(player) + 0x20;
    u32 link = *ptr<be<u32>>(head);
    if (link == head) return nullptr;
    u8* ch;
    do {
        ch = link ? ptr<u8>(link - 4) : nullptr;
        if (s32(*reinterpret_cast<be<s32>*>(ch + 0x20)) == id) return ch;
        link = *ptr<be<u32>>(link);
    } while (link != head);
    return ch;   // quirk: not found returns the last channel, not null
}

// (moved from src/gow1/engine/object.cpp and model.cpp)
// @gow1 00157770 @gow2 0024b24c
void node_get_world(Node* n, Mat4* out) {
    if (s16(n->joint) != kJointNone) {
        Mat4 j, m;
        instance_joint_matrix(n->owner, s16(n->joint), &j);
        gowc::render::mat4_mul(&m, &n->local, &j);
        *out = m;
        return;
    }
    *out = n->local;
}

// The owner's model root matrix in world space.
// @gow1 001589a4 @gow2 0024ce80
Mat4* instance_model_matrix(Mat4* out, Instance* in) {
    const Mat4* root = model_root_matrix(in->model);
    const Mat4* parent = &in->local;
    if (s16(in->joint) != kJointNone) {
        if (u64(in->stamp) != u64(g_xform_stamp)) node_update_world(in, g_xform_stamp);
        parent = &in->world;
    }
    gowc::render::mat4_mul(out, root, parent);
    return out;
}

// Joint matrix of an Instance: -1 identity, -2 the model root in world space, -3 the instance's own
// matrix, >= 0 a world joint matrix of its model (updated first if stale).
// @gow1 00159708 @gow2 0024d900
void instance_joint_matrix(Instance* in, s32 joint, Mat4* out) {
    if (joint >= 0) {
        Model* m = in->model;
        if (u64(m->stamp) != u64(g_xform_stamp)) model_update(m, g_xform_stamp);
        *out = m->world_joints.get()[joint];
        return;
    }
    if (joint == kJointOwnerSkel) {
        Mat4 r;
        instance_model_matrix(&r, in);
        *out = r;
    } else if (joint == kJointNone) {
        for (int i = 0; i < 16; i++) out->m[i] = (i % 5 == 0) ? 1.0f : 0.0f;
    } else if (joint == kJointOwner) {
        const Mat4* src = &in->local;
        if (s16(in->joint) != kJointNone) {
            if (u64(in->stamp) != u64(g_xform_stamp)) node_update_world(in, g_xform_stamp);
            src = &in->world;
        }
        *out = *src;
    }
}

}  // namespace gowc::engine
