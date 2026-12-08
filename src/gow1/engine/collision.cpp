// SuperMedo God of War Collection PC - decompiled GOW1: collision shapes (see collision.h).
#include "gow1/render/view.h"
#include "gow1/engine/collision.h"
#include "gow1/render/video.h"
#include "gow1/engine/object.h"

#include <cmath>
#include <cstring>

#include "gow1/engine/model.h"
#include "gow1/mem/heap.h"
#include "gowc/arena.h"

// not decompiled yet
extern "C" {
extern gowc::bep<void> g_00563984;                     // the collision world
}

namespace gowc::engine {

CollQuery g_coll_query;                 // @gow1 00563988 @gow2-twin 006b9cec
CollHit g_coll_hit;                     // @gow1 005639b0 @gow2-twin 006b9d10
be<u32> g_coll_material_flags;          // @gow1 005639f0 offset of the flag word in a material record
CollScratch g_coll_scratch;             // @gow1 00699544

namespace {

struct V4 {
    f32 x, y, z, w;
};
inline V4 load(const Vec4& v) { return {v.x, v.y, v.z, v.w}; }
inline void store(Vec4& d, f32 x, f32 y, f32 z, f32 w) {
    d.x = x;
    d.y = y;
    d.z = z;
    d.w = w;
}
inline bool is_zero(const Vec4& v) { return f32(v.x) == 0.0f && f32(v.y) == 0.0f && f32(v.z) == 0.0f && f32(v.w) == 0.0f; }

// a 4x4 matrix in native floats
struct M4 {
    f32 m[16];
};
inline M4 load(const Mat4* p) {
    M4 r;
    for (int i = 0; i < 16; ++i) r.m[i] = p->m[i];
    return r;
}

// the definition a collision object is built from
struct CollDef {
    be<u32> id;            // 0x00
    u8 _04[8];
    bep<const u8> data;    // 0x0c the shape resource
    be<u32> _10;           // 0x10
};

inline u32 rd32(const u8* p, u32 off) { return *reinterpret_cast<const be<u32>*>(p + off); }
inline f32 rdf(const u8* p, u32 off) { return *reinterpret_cast<const be<f32>*>(p + off); }

inline Model* mesh_model(CollShape* s) {
    Instance* in = s->owner->owner;
    return in->model;
}
inline const Mat4* joint_world_cached(Model* m, u32 joint) {
    u32 base = *reinterpret_cast<const be<u32>*>(reinterpret_cast<u8*>(m) + 0x8c);
    return ptr<const Mat4>(base + joint * 0x40);
}
inline bool joint_visible(Model* m, u32 joint) {
    return (u32(m->joint_visible[joint >> 5]) & (1u << (joint & 31))) != 0;
}

// the material record of a sphere or hull (0 if the mesh has none)
inline u32 mesh_material(const CollisionMesh* m, const bep<u8>& index, u32 i) {
    if (u32(m->num_materials) == 0) return 0;
    return u32(index.get()[i]) * u32(m->material_stride) + u32(m->materials.addr);
}
// a material whose flags share a bit with the query mask is ignored
inline bool material_ignored(u32 mat) {
    return (u32(*ptr<be<u32>>(mat + u32(g_coll_material_flags))) & u32(g_coll_query.mask)) != 0;
}

// collision_mesh_refresh() without the once-per-frame check (inlined in every query)
inline void mesh_update_if_stale(CollisionMesh* m) {
    u64 stamp = m->stamp;
    if (stamp == u64(g_xform_stamp)) return;
    Model* model = mesh_model(m);
    u64 ms = model->stamp;
    if (ms != u64(g_xform_stamp)) {
        model_update(model, g_xform_stamp);
        ms = model->stamp;
        stamp = m->stamp;
    }
    if (stamp < ms) {
        m->stamp = ms;
        collision_mesh_transform(m);
    }
}

[[noreturn]] void pure_virtual(CollShape*) { fatal("pure virtual call (CollShape)"); }

}  // namespace

// ---------------------------------------------------------------------------------------------------------
// resources

// @gow1 001682ac @gow1 0016835c
void coll_resource_copy(CollResource* r, const u8* data) {
    r->type = 0x11;
    r->_04 = 0;
    r->_08 = 0;
    level_note_resource(g_00563984, rd32(data, 0x30));
    u32 size = rd32(data, 0x10);
    u8* copy = static_cast<u8*>(mem::heap_alloc(mem::heap_current(), size, 0x10));
    r->data = copy;
    std::memcpy(copy, data, rd32(data, 0x10));
    r->data2 = nullptr;
}

// @gow1 00168664 @gow2-twin 0025da70
void coll_resource_copy2(CollResource* r, const u8* data) {
    u32 size = rd32(data, 0xc);
    u8* copy = static_cast<u8*>(mem::heap_alloc(mem::heap_current(), size, 0x10));
    r->data2 = copy;
    std::memcpy(copy, data, rd32(data, 0xc));
}

// @gow1 00166930 @gow1 0016697c @gow2-twin 0025c63c @gow2-twin 0025c688
void coll_resource_free(CollResource* r) {
    mem::free(r->data);
    if (r->data2) mem::free(r->data2);
}

// ---------------------------------------------------------------------------------------------------------
// the collision object

// @gow1 00168a64
CollisionObj* collision_obj_create(const ObjDef* def) {
    auto* o = static_cast<CollisionObj*>(mem::heap_alloc(mem::heap_current(), sizeof(CollisionObj), 8));
    o->id = (u32(def->id) & 0x0fffffff) | kObjLive;
    o->state = kObjStateNew;
    o->prev = nullptr;
    o->next = nullptr;
    o->def = def;
    o->owner = nullptr;
    o->guard = 0xdeadbeef;
    o->shape = nullptr;
    ObjClass* mgr = g_006cffd0[27];
    o->group = mgr->vt->slot_48(mgr);
    o->_44 = 0;
    o->_2c = 2;
    o->_20[0] = 0;
    o->_20[1] = 0;
    o->_20[2] = 0;
    for (auto& w : o->_30) w = 0;
    auto* shape = static_cast<CollisionMesh*>(mem::heap_alloc(mem::heap_current(), sizeof(CollisionMesh), 0x10));
    collision_mesh_construct(shape, def, o);
    o->shape = shape;
    return o;
}

// ---------------------------------------------------------------------------------------------------------
// CollisionMesh

// @gow1 0016840c @gow1 0016880c
void collision_mesh_construct(CollisionMesh* m, const ObjDef* def, CollisionObj* owner) {
    m->vt = &g_coll_shape_vt;
    m->owner = owner;
    m->vt = &g_coll_mesh_vt;
    auto* cd = reinterpret_cast<const CollDef*>(def);
    const u8* d = cd->data;
    m->local_sphere.x = rdf(d, 0x1c);
    m->local_sphere.w = rdf(d, 0x28);
    m->local_sphere.y = rdf(d, 0x20);
    m->local_sphere.z = rdf(d, 0x24);
    m->joint_index = rd32(d, 0x2c);
    m->_2c = cd->_10;
    m->kind = rd32(d, 0x04);
    m->num_spheres = rd32(d, 0x14);
    u32 groups = rd32(d, 0x18);
    m->num_groups = groups;
    m->num_materials = rd32(d, 0x34);
    m->material_stride = rd32(d, 0x38);
    u32 base = addr_of(d);
    m->materials = ptr<u8>(base + rd32(d, 0x3c));
    m->sphere_joint = ptr<u8>(base + rd32(d, 0x40));
    m->sphere_part = ptr<u8>(base + rd32(d, 0x44));
    m->sphere_material = ptr<u8>(base + rd32(d, 0x48));
    m->spheres = ptr<Vec4>(base + rd32(d, 0x4c));
    u8* counts = ptr<u8>(base + rd32(d, 0x50));
    m->group_count = counts;
    m->group_joint = ptr<u8>(base + rd32(d, 0x54));
    m->group_part = ptr<u8>(base + rd32(d, 0x58));
    m->_64 = ptr<u8>(base + rd32(d, 0x5c));
    m->group_material = ptr<u8>(base + rd32(d, 0x60));
    m->planes = ptr<Vec4>(base + rd32(d, 0x64));

    u32 has = 0, num_planes = 0;
    if (groups != 0) {
        for (u32 i = 0; i < groups; ++i) num_planes += counts[i];
        has = 2;
    }
    u32 spheres = m->num_spheres;
    m->stamp = 0;
    m->frame = -1;
    m->has = has | (spheres != 0 ? 1 : 0);
    m->world_spheres = spheres == 0 ? nullptr
                                    : static_cast<Vec4*>(mem::heap_alloc(mem::heap_current(), spheres * 16, 0x10));
    m->world_planes = num_planes == 0
                          ? nullptr
                          : static_cast<Vec4*>(mem::heap_alloc(mem::heap_current(), num_planes * 16, 0x10));
}

// @gow1 00166e60 @gow1 00166f48
void collision_mesh_destruct(CollisionMesh* m) {
    m->vt = &g_coll_mesh_vt;
    if (m->world_planes) mem::free(m->world_planes);
    if (m->world_spheres) mem::free(m->world_spheres);
    m->vt = &g_coll_shape_vt;
}

// @gow1 00166ec8
void collision_mesh_destroy(CollisionMesh* m) {
    collision_mesh_destruct(m);
    mem::free(m);
}

// The world bounding sphere: the local one carried by the joint (radius scaled by the joint's x axis).
// @gow1 001676d4
bool collision_mesh_bounds(CollisionMesh* m, Vec4* out) {
    Model* model = mesh_model(m);
    u32 joint = m->vt->joint(m);
    M4 j;
    if (u64(model->stamp) == u64(g_xform_stamp)) {
        j = load(joint_world_cached(model, joint));
    } else {
        Mat4 jb;
        model_joint_world(&jb, model, joint);
        j = load(&jb);
    }
    f32 x = m->local_sphere.x, y = m->local_sphere.y, z = m->local_sphere.z;
    m->sphere.x = z * j.m[8] + x * j.m[0] + y * j.m[4] + j.m[12];
    m->sphere.y = z * j.m[9] + x * j.m[1] + y * j.m[5] + j.m[13];
    m->sphere.z = z * j.m[10] + x * j.m[2] + y * j.m[6] + j.m[14];
    m->sphere.w = z * j.m[11] + x * j.m[3] + y * j.m[7] + j.m[15];
    m->sphere.w = f32(m->local_sphere.w) * std::sqrt(j.m[2] * j.m[2] + j.m[0] * j.m[0] + j.m[1] * j.m[1]);
    out->y = f32(m->sphere.y);
    out->x = f32(m->sphere.x);
    out->w = f32(m->sphere.w);
    out->z = f32(m->sphere.z);
    return true;
}

// Rebuild the world arrays once per frame, if the owner's skeleton moved since.
// @gow1 00168088
void collision_mesh_refresh(CollisionMesh* m) {
    if (s32(m->frame) == s32(::gowc::render::g_video.frame)) return;
    m->frame = ::gowc::render::g_video.frame;
    mesh_update_if_stale(m);
}

// Spheres follow their joint (radius scaled); hull planes are transformed by the inverse transpose and
// renormalized (a one-plane "hull" is a sphere and is transformed like one). Hidden joints zero their
// entries, which the queries skip.
// @gow1 001678d8
void collision_mesh_transform(CollisionMesh* m) {
    Model* model = mesh_model(m);
    s32 last_joint = -1;
    f32 scale = 1.0f;
    u32 visible = 1;
    M4 j{};

    auto use_joint = [&](u32 joint) {
        if (u64(model->stamp) != u64(g_xform_stamp)) model_update(model, g_xform_stamp);
        j = load(joint_world_cached(model, joint));
        scale = std::sqrt(j.m[2] * j.m[2] + (j.m[0] * j.m[0] + j.m[1] * j.m[1]));
    };
    auto put_sphere = [&](Vec4& out, const Vec4& in) {
        f32 x = in.x, y = in.y, z = in.z;
        store(out, z * j.m[8] + x * j.m[0] + y * j.m[4] + j.m[12], z * j.m[9] + x * j.m[1] + y * j.m[5] + j.m[13],
              z * j.m[10] + x * j.m[2] + y * j.m[6] + j.m[14], z * j.m[11] + x * j.m[3] + y * j.m[7] + j.m[15]);
        out.w = scale * f32(in.w);
    };

    for (u32 i = 0; i < u32(m->num_spheres); ++i) {
        u32 k = u16(i);
        u32 joint = m->sphere_joint.get()[k];
        if (s32(joint) != last_joint) {
            visible = joint_visible(model, joint);
            last_joint = s32(joint);
            if (visible) use_joint(joint);
        }
        if (!visible) {
            store(m->world_spheres.get()[k], 0, 0, 0, 0);
            continue;
        }
        put_sphere(m->world_spheres.get()[k], m->spheres.get()[k]);
    }

    if (u32(m->num_groups) == 0) return;
    u32 p = 0;              // plane index
    bool have_inverse = false;
    M4 inv{};
    for (u32 g = 0; g < u32(m->num_groups); ++g) {
        u32 gk = u16(g);
        u32 joint = m->group_joint.get()[gk];
        if (s32(joint) != last_joint) {
            last_joint = s32(joint);
            visible = joint_visible(model, joint);
            if (visible) {
                use_joint(joint);
                have_inverse = false;
            }
        }
        u32 count = m->group_count.get()[gk];
        if (count == 1) {   // a sphere
            Vec4& out = m->world_planes.get()[u16(p)];
            if (!visible) store(out, 0, 0, 0, 0);
            else put_sphere(out, m->planes.get()[u16(p)]);
            ++p;
            continue;
        }
        if (visible && !have_inverse) {
            Mat4 jb, ib;
            for (int i = 0; i < 16; ++i) jb.m[i] = j.m[i];
            render::mat4_inverse_affine(&ib, &jb);
            inv = load(&ib);
            have_inverse = true;
        }
        for (u32 n = 0; n < count; ++n, ++p) {
            Vec4& out = m->world_planes.get()[u16(p)];
            if (!visible) {
                store(out, 0, 0, 0, 0);
                continue;
            }
            const Vec4& in = m->planes.get()[u16(p)];
            f32 a = in.x, b = in.y, c = in.z, d = in.w;
            f32 x = inv.m[3] * d + (inv.m[2] * c + (a * inv.m[0] + inv.m[1] * b));
            f32 y = inv.m[7] * d + (inv.m[6] * c + (a * inv.m[4] + inv.m[5] * b));
            f32 z = inv.m[11] * d + (inv.m[10] * c + (a * inv.m[8] + inv.m[9] * b));
            f32 w = inv.m[15] * d + (inv.m[14] * c + (a * inv.m[12] + inv.m[13] * b));
            f32 len = std::sqrt(z * z + (x * x + y * y));
            store(out, x / len, y / len, z / len, w / len);
        }
    }
}

// Shape vs shape: refresh both, then dispatch on what each one holds. A shape of kind 4 (a sphere set
// owned by game code) is tested against this mesh's spheres or bounding sphere instead.
// @gow1 0016814c
s32 collision_mesh_collide(CollisionMesh* m, CollShape* other, CollQuery* qa, CollQuery* qb) {
    collision_mesh_refresh(m);
    if (other->vt->type(other) != 4) {
        auto* o = static_cast<CollisionMesh*>(other);
        collision_mesh_refresh(o);
        CollPairFn fn = (&g_coll_pair[0][0])[(u32(m->has) << 2) | u32(o->has)];
        return fn(m, o, qa, qb);
    }
    if (u32(m->num_spheres) != 0) return collide_sphere_set(m, other, qa, qb);
    return collide_bounds_vs_sphere_set(m, other, qa, qb);
}

// This mesh's bounding sphere against a kind-4 shape.
// @gow1 001667b0
s32 collide_bounds_vs_sphere_set(CollisionMesh* m, CollShape* other, CollQuery* qa, CollQuery*) {
    g_coll_query = *qa;
    Vec4 zero;
    store(zero, 0, 0, 0, 0);
    if (!other->vt->hit_sphere2(other, m->sphere, zero)) return 0;
    g_coll_hit.normal.w = 0.0f;
    g_coll_hit.point.w = 1.0f;
    g_coll_hit.instance = nullptr;
    g_coll_hit.joint = 0;
    g_coll_hit.joint2 = 0;
    g_coll_hit._30 = 0;
    g_coll_hit.group = other->owner->group;
    g_coll_hit.part = 0;
    return qa->report() != kCollContinue;
}

// Each of this mesh's spheres against a kind-4 shape; contacts are reported nearest first.
// @gow1 00166fb0
s32 collide_sphere_set(CollisionMesh* m, CollShape* other, CollQuery* qa, CollQuery*) {
    CollScratch& s = g_coll_scratch;
    s.count = 1;
    g_coll_query = *qa;
    u32 n = m->num_spheres;
    for (u32 i = 0; i != n; ++i) {
        Vec4& sp = m->world_spheres.get()[u16(i)];
        if (is_zero(sp)) continue;
        Vec4 zero;
        store(zero, 0, 0, 0, 0);
        if (!other->vt->hit_sphere2(other, sp, zero)) continue;
        // push (a binary min-heap on the hit distance)
        CollHeapEntry e;
        e.key = f32(g_coll_hit.t);
        e.point = g_coll_hit.point;
        e.normal = g_coll_hit.normal;
        e.material = u32(g_coll_hit.material);
        e.a = u16(i);
        e.b = u16(i);
        s32 c = s.count;
        s.e[c] = e;
        for (s32 parent = c >> 1; parent > 0; parent >>= 1) {
            if (f32(s.e[parent].key) <= f32(e.key)) break;
            s.e[c] = s.e[parent];
            s.e[parent] = e;
            c = parent;
        }
        s.count = s32(s.count) + 1;
    }

    s32 reported = 0;
    for (;;) {
        CollHeapEntry top = s.e[1];
        if (s32(s.count) < 2) return reported;
        s.count = s32(s.count) - 1;
        s32 count = s.count;
        if (count != 1) {   // pop: move the last entry to the root and sift it down
            s.e[1] = s.e[count];
            s32 i = 1;
            for (s32 c = 2; c < count; c = i * 2) {
                if (c + 1 < count && !(f32(s.e[c].key) <= f32(s.e[c + 1].key))) ++c;
                if (f32(s.e[i].key) <= f32(s.e[c].key)) break;
                CollHeapEntry t = s.e[c];
                s.e[c] = s.e[i];
                s.e[i] = t;
                i = c;
            }
        }
        CollHit& h = g_coll_hit;
        h._30 = 0;
        h.normal.w = 0.0f;
        h.point.x = f32(top.point.x);
        h.point.y = f32(top.point.y);
        h.point.z = f32(top.point.z);
        h.point.w = 1.0f;
        h.normal.x = f32(top.normal.x);
        h.normal.y = f32(top.normal.y);
        h.normal.z = f32(top.normal.z);
        h.t = f32(top.key);
        h.instance = nullptr;
        h.material = u32(top.material);
        if (u32(m->num_materials) != 0)
            h._30 = u32(m->sphere_material.get()[u16(top.b)]) * u32(m->material_stride) + u32(m->materials.addr);
        h.joint = 0;
        h.joint2 = m->sphere_joint.get()[u16(top.a)];
        h.group = other->owner->group;
        h.part = 0;
        s32 r = qa->report();
        if (r != kCollContinue) {
            ++reported;
            if (r == kCollStop) return reported;
        }
    }
}

// Mesh vs mesh when both are bounding spheres only: each tests the other's sphere.
// Returns the number of reported contacts (or the raw test results when nobody listens).
// @gow1 001669c8
s32 collide_bounds_bounds(CollisionMesh* a, CollisionMesh* b, CollQuery* qa, CollQuery* qb) {
    const f32 one = 1.0f;
    f32 rb = b->sphere.w;
    g_coll_query = *qb;
    g_coll_query.report = nullptr;
    Vec4 cb;
    store(cb, b->sphere.x, b->sphere.y, b->sphere.z, one);
    s32 r1 = a->vt->hit_sphere(a, cb, rb);
    CollHit saved = g_coll_hit;
    if (r1 == 0) return 0;

    f32 ra = a->sphere.w;
    g_coll_query = *qa;
    g_coll_query.report = nullptr;
    Vec4 ca;
    store(ca, a->sphere.x, a->sphere.y, a->sphere.z, one);
    s32 r2 = b->vt->hit_sphere(b, ca, ra);
    g_coll_query.report = qa->report;
    if (r2 == 0) return 0;

    if (qa->report) {
        g_coll_hit.t = (one - f32(g_coll_hit.t)) * ra;
        g_coll_hit.instance = b->owner->owner;
        g_coll_hit.joint2 = 0;
        g_coll_hit._30 = 0;
        g_coll_hit.group = b->owner->group;
        g_coll_hit.part = 0;
        r1 = qa->report() != kCollContinue;
    }
    if (qb->report) {
        f32 t = (one - f32(saved.t)) * rb;
        g_coll_query = *qb;
        g_coll_hit = saved;
        g_coll_hit.t = t;
        g_coll_hit.instance = a->owner->owner;
        g_coll_hit.joint2 = 0;
        g_coll_hit._30 = 0;
        g_coll_hit.group = a->owner->group;
        g_coll_hit.part = 0;
        r2 = qb->report() != kCollContinue;
    }
    return u32(r1 + r2);
}

// Kind-4 test of the mesh base class: never hits.
// collision_mesh_hit_sphere2 (0x166798): moved to src/engine/engine/coll_shape_slots.cpp

// Sphere query: the mesh's spheres the query sphere overlaps, nearest first.
// @gow1 0016af80
s32 collision_mesh_hit_sphere(CollisionMesh* m, Vec4 c, f32 r) {
    if (u32(g_coll_query.flags) & kCollQuerySkipMesh) return 0;
    CollScratch& s = g_coll_scratch;
    u32 n = u32(m->num_spheres) & 0xff;
    Vec4* world = m->world_spheres;
    auto* report = g_coll_query.report.get();
    f32 cx = c.x, cy = c.y, cz = c.z, cw = c.w;
    s.count2 = 1;
    mesh_update_if_stale(m);

    u32 v = 0;
    for (u32 i = 0; i != n; ++i) {
        const Vec4& sp = world[u16(v)];
        if (is_zero(sp)) {
            v += m->group_count.get()[u16(i)];
            continue;
        }
        f32 dy = cy - f32(sp.y), dx = cx - f32(sp.x), dz = cz - f32(sp.z);
        f32 reach = r + f32(sp.w);
        f32 d2 = dz * dz + (dx * dx + dy * dy);
        ++v;
        if (!(reach * reach > d2)) continue;
        CollHeapEntry2 e;
        e.key = (std::sqrt(d2) - f32(sp.w)) / r;
        e.index = u16(i);
        e.sphere = u16(v - 1);
        e._08 = 0;   // the PS3 stores an uninitialized stack halfword here; nothing reads it
        s32 k = s.count2;
        s.e2[k] = e;
        for (s32 parent = k >> 1; parent > 0; parent >>= 1) {
            if (f32(s.e2[parent].key) <= f32(e.key)) break;
            s.e2[k] = s.e2[parent];
            s.e2[parent] = e;
            k = parent;
        }
        s.count2 = s32(s.count2) + 1;
    }

    for (;;) {
        CollHeapEntry2 top;
        u32 mat;
        for (;;) {
            if (s32(s.count2) <= 1) return 0;
            s32 count = s32(s.count2) - 1;
            s.count2 = count;
            top = s.e2[1];
            if (count != 1) {
                s.e2[1] = s.e2[count];
                s32 i = 1;
                for (s32 ch = 2; ch < s32(s.count2); ch = i * 2) {
                    if (ch + 1 < s32(s.count2) && !(f32(s.e2[ch].key) < f32(s.e2[ch + 1].key))) ++ch;
                    if (f32(s.e2[i].key) <= f32(s.e2[ch].key)) break;
                    CollHeapEntry2 t = s.e2[ch];
                    s.e2[ch] = s.e2[i];
                    s.e2[i] = t;
                    i = ch;
                }
            }
            mat = mesh_material(m, m->sphere_material, u16(top.sphere));
            if (mat == 0 || !material_ignored(mat)) break;
        }
        f32 key = top.key;
        const Vec4& sp = world[u16(top.sphere)];
        f32 rk = r * key;
        f32 t = rk / (f32(sp.w) + rk);
        f32 dy = cy - f32(sp.y), dz = cz - f32(sp.z), dx = cx - f32(sp.x);
        f32 len = std::sqrt(dz * dz + (dx * dx + dy * dy));
        CollHit& h = g_coll_hit;
        h.point.x = cx - dx * t;
        h.point.y = cy - dy * t;
        h.point.z = cz - dz * t;
        h.point.w = cw - (cw - f32(sp.w)) * t;
        if (len != 0.0f) {
            f32 inv = 1.0f / len;
            dz = dz * inv;
            dx = dx * inv;
            dy = dy * inv;
        }
        h.normal.x = dx;
        h.normal.y = dy;
        h.normal.z = dz;
        h.normal.w = 0.0f;
        h.t = key;
        h.material = mat;
        h.joint = m->sphere_joint.get()[u16(top.index)];
        h.part = m->sphere_part.get()[u16(top.index)];
        if (!report) return 1;
        s32 rr = g_coll_query.report();
        if (rr == kCollContinue) continue;
        return rr == kCollStop ? kCollStop : 1;
    }
}

// Every sphere of the mesh the query sphere touches is reported (in order); returns the count.
// @gow1 0016a6b4
s32 collision_mesh_touch_spheres(CollisionMesh* m, Vec4 c, f32 r) {
    if (u32(m->num_spheres) == 0) return 0;
    if (u64(m->stamp) != u64(g_xform_stamp)) {
        mesh_update_if_stale(m);
        if (u32(m->num_spheres) == 0) return 0;
    }
    f32 cx = c.x, cy = c.y, cz = c.z;
    s32 hits = 0;
    for (u32 i = 0; i < u32(m->num_spheres); ++i) {
        u32 k = u16(i);
        const Vec4& sp = m->world_spheres.get()[k];
        f32 sy = sp.y, sx = sp.x, sz = sp.z, sw = sp.w;
        f32 dy = cy - sy, dx = cx - sx, dz = cz - sz;
        f32 reach = sw + r;
        f32 d2 = dz * dz + (dx * dx + dy * dy);
        if (!(d2 < reach * reach)) continue;
        ++hits;
        auto* report = g_coll_query.report.get();
        if (!report) continue;
        f32 len = std::sqrt(d2);
        CollHit& h = g_coll_hit;
        h.point.x = sx;
        h.point.y = sy;
        h.point.z = sz;
        h.point.w = 1.0f;
        if (len != 0.0f) {
            f32 inv = 1.0f / len;
            dz = dz * inv;
            dx = dx * inv;
            dy = dy * inv;
        }
        h.normal.x = dx;
        h.normal.y = dy;
        h.normal.z = dz;
        h.normal.w = 0.0f;
        h.t = sw;
        h.joint = m->sphere_joint.get()[k];
        h.material = mesh_material(m, m->sphere_material, k);
        h.part = m->sphere_part.get()[k];
        if (report() == kCollStop) return hits;
    }
    return hits;
}

// Depth of a point inside a convex hull: the distance to the nearest face, or, for a material that is
// entered along one direction, how far along that direction the point went in (0..1 of the hull's span).
// @gow1 0016a924
f32 coll_hull_depth(Vec4 pt, const CollMaterial* mat, const Vec4* planes, u32 n) {
    f32 x = pt.x, y = pt.y, z = pt.z, w = pt.w;
    // the PS3 reads the flag through a null material too (never happens with real data)
    if (mat->directional == 0) {
        f32 best = 1e10f;
        for (u32 i = 0; i < n; ++i) {
            const Vec4& p = planes[i];
            f32 a = p.x, b = p.y, c = p.z, d = p.w;
            f32 dist = -((w * d + (z * c + (a * x + b * y))) / std::sqrt(c * c + (a * a + b * b)));
            if (!(best < dist)) best = dist;
        }
        return best;
    }
    f32 dy = f32(mat->dir[1]), dx = f32(mat->dir[0]), dz = f32(mat->dir[2]);
    f32 len = std::sqrt(dz * dz + (dx * dx + dy * dy));
    if (len != 0.0f) {
        f32 inv = 1.0f / len;
        dz = dz * inv;
        dx = dx * inv;
        dy = dy * inv;
    }
    f32 lo = -1e10f, hi = 1e10f;
    for (u32 i = 0; i < n; ++i) {
        const Vec4& p = planes[i];
        f32 a = p.x, b = p.y, c = p.z, d = p.w;
        f32 denom = d * 0.0f + (c * dz + (a * dx + b * dy));
        if (std::fabs(denom) < 1e-5f) continue;
        f32 t = (d * w + (c * z + (a * x + b * y))) / denom;
        if (t < 0.0f) {
            if (!(lo > t)) lo = t;
        } else {
            if (!(hi < t)) hi = t;
        }
    }
    if (lo > hi) return 0.0f;
    return hi / (hi - lo);
}

// Point query: is the point inside one of the spheres (or hulls, when the mesh has hulls)?
// @gow1 0016ab10
s32 collision_mesh_hit_point(CollisionMesh* m, Vec4 pt) {
    auto* report = g_coll_query.report.get();
    u32 n = m->num_groups;
    bool hulls = n != 0;
    u32 want_depth = u32(g_coll_query.flags) & kCollQueryDepth;
    Vec4* arr;
    if (hulls) {
        arr = m->world_planes;
    } else {
        n = reinterpret_cast<const u8*>(&m->num_spheres)[3];   // the low byte of the count
        arr = m->world_spheres;
    }
    f32 x = pt.x, y = pt.y, z = pt.z, w = pt.w;
    mesh_update_if_stale(m);
    n &= 0xff;
    if (n == 0) return 0;

    f32 depth = 0.0f;
    u32 e = 0;   // entry index
    for (u32 g = 0; g != n; ++g) {
        u32 ek = u16(e);
        const Vec4* p = &arr[ek];
        if (is_zero(*p)) {
            e += m->group_count.get()[u16(g)];
            continue;
        }
        u32 gk = u16(g);
        u32 count = m->group_count.get()[gk];
        u32 mat = 0;
        if (u32(m->num_materials) != 0) {
            mat = hulls ? mesh_material(m, m->group_material, ek) : mesh_material(m, m->sphere_material, ek);
            if (mat != 0 && material_ignored(mat)) {
                e = ek + count;
                continue;
            }
        }
        bool sphere = !hulls || count == 1;
        if (sphere) {
            u32 next = e + 1;
            f32 r = p->w;
            f32 dz = z - f32(p->z), dx = x - f32(p->x), dy = y - f32(p->y);
            f32 d2 = dz * dz + (dx * dx + dy * dy);
            e = next;
            if (!(d2 < r * r)) continue;
            if (want_depth) depth = r - std::sqrt(d2);
        } else {
            bool outside = false;
            u32 k = ek;
            for (u32 i = 0; i < count; ++i) {
                const Vec4& pl = arr[k];
                ++e;
                k = u16(e);
                if (0.0f < f32(pl.w) * w + (f32(pl.z) * z + (x * f32(pl.x) + y * f32(pl.y)))) {
                    outside = true;
                    break;
                }
            }
            if (outside) {
                e = ek + count;
                continue;
            }
            if (want_depth) depth = coll_hull_depth(pt, ptr<const CollMaterial>(mat), &arr[ek], count);
        }
        CollHit& h = g_coll_hit;
        h.normal.w = 0.0f;
        h.point.x = x;
        h.point.y = y;
        h.point.z = z;
        h.point.w = w;
        h.normal.x = 0.0f;
        h.normal.y = 0.0f;
        h.normal.z = 0.0f;
        h.t = depth;
        if (hulls) {
            h.material = mat;
            h.joint = m->group_joint.get()[gk];
            h.part = m->group_part.get()[gk];
        } else {
            h.material = mat;
            h.joint = m->sphere_joint.get()[gk];
            h.part = m->sphere_part.get()[gk];
        }
        if (!report) return 1;
        s32 r = g_coll_query.report();
        if (r != kCollContinue) return r == kCollStop ? kCollStop : 1;
    }
    return 0;
}

// ---------------------------------------------------------------------------------------------------------
// geometry helpers

// Skins the owner's model into the scratch buffer with the owner's matrix (no callers in this build).
// @gow1 001686d8
void collision_shape_skin_owner(CollShape* s) {
    Instance* in = s->owner->owner;
    Model* model = in->model;
    const Mat4* base = &model->root;   // the model's own matrix, or the bind matrix of its root joint
    if (skel_root_mode(model) < 0) base = &model->local_joints.get()[u16(model->root_joint)];
    const Mat4* m = &in->local;
    if (s16(in->joint) != -1) {
        if (u64(in->stamp) != u64(g_xform_stamp)) node_update_world(in, g_xform_stamp);
        m = &in->world;
    }
    Mat4 tmp;
    gowc::render::mat4_mul(&tmp, base, m);
    u8* buffer = g_coll_scratch.buffer;
    if (!buffer) {
        buffer = static_cast<u8*>(mem::heap_alloc(mem::heap_current(), 0x4000, 0x10));
        g_coll_scratch.buffer = buffer;
    }
    model_skin(model, reinterpret_cast<Mat4*>(buffer), &tmp);
}

// coll_segment_sphere 0x169768, coll_plane_plane 0x1698e4, coll_three_planes 0x169af4: moved to
// src/engine/engine/coll_prims.cpp (GOW2 0x25e4ec / 0x25e668 / 0x25e878)

// Reports the contact of sphere pair e (sphere_a of a touching sphere_b of b) to both sides' callbacks.
// Returns how many callbacks answered something other than kCollContinue (0..2).
// @gow1 0016a11c
s32 coll_report_sphere_pair(CollisionMesh* a, CollisionMesh* b, CollQuery* qa, CollQuery* qb, const CollSpherePair* e) {
    const Vec4& pa = a->world_spheres.get()[u16(e->sphere_a)];
    const Vec4& pb = b->world_spheres.get()[u16(e->sphere_b)];
    f32 dy = f32(pa.y) - f32(pb.y);
    f32 dx = f32(pa.x) - f32(pb.x);
    f32 dz = f32(pa.z) - f32(pb.z);
    const f32 ra = pa.w;
    const f32 len = std::sqrt(dz * dz + (dx * dx + dy * dy));
    if (len != 0.0f) {
        const f32 inv = 1.0f / len;
        dz = dz * inv;
        dx = dx * inv;
        dy = dy * inv;
    }
    const u32 mat_a = mesh_material(a, a->sphere_material, u16(e->sphere_a));
    const u32 mat_b = mesh_material(b, b->sphere_material, u16(e->sphere_b));
    CollHit& h = g_coll_hit;
    h.point.w = 1.0f;
    h.t = 0.0f;
    h.point.z = f32(pa.z) - dz * ra;
    h.point.x = f32(pa.x) - ra * dx;
    h.point.y = f32(pa.y) - ra * dy;
    const u16 joint_b = b->sphere_joint.get()[u16(e->joint_b)];
    const u16 joint_a = a->sphere_joint.get()[u16(e->joint_a)];
    s32 ra_res = 0;
    if (qa->report) {
        g_coll_query = *qa;
        store(h.normal, dx, dy, dz, 0.0f);
        h.instance = b->owner->owner.get();
        h.group = u32(b->owner->group);
        h.part = b->sphere_part.get()[u16(e->joint_b)];
        h.material = mat_b;
        h._30 = mat_a;
        h.joint = joint_b;
        h.joint2 = joint_a;
        ra_res = qa->report() != kCollContinue ? 1 : 0;
    }
    s32 rb_res = 0;
    if (qb->report) {
        g_coll_query = *qb;
        store(h.normal, -dx, -dy, -dz, -0.0f);
        h.instance = a->owner->owner.get();
        h.group = u32(a->owner->group);
        h.part = a->sphere_part.get()[u16(e->joint_a)];
        h.material = mat_a;
        h._30 = mat_b;
        h.joint = joint_a;
        h.joint2 = joint_b;
        rb_res = qb->report() != kCollContinue ? 1 : 0;
    }
    return ra_res + rb_res;
}

// Sphere set against sphere set: reports the first overlapping pair whose callbacks take it.
// @gow1 0016a4b8
s32 collide_spheres_spheres(CollisionMesh* a, CollisionMesh* b, CollQuery* qa, CollQuery* qb) {
    const u32 na = a->num_spheres;
    const u32 nb = b->num_spheres;
    const Vec4* wa = a->world_spheres;
    const Vec4* wb = b->world_spheres;
    for (u32 i = 0; i != na; ++i) {
        const Vec4& sa = wa[i];
        if (is_zero(sa) || nb == 0) continue;
        const f32 xa = sa.x, ya = sa.y, za = sa.z, ra = sa.w;
        for (u32 j = 0; j != nb; ++j) {
            const Vec4& sb = wb[j];
            if (is_zero(sb)) continue;
            const f32 dy = ya - f32(sb.y);
            const f32 dx = xa - f32(sb.x);
            const f32 rr = ra + f32(sb.w);
            const f32 dz = za - f32(sb.z);
            if (!(dz * dz + (dx * dx + dy * dy) - rr * rr <= 0.0f)) continue;
            CollSpherePair e;
            e.joint_b = u16(j);
            e.sphere_b = u16(j);
            e.joint_a = u16(i);
            e.sphere_a = u16(i);
            if (coll_report_sphere_pair(a, b, qa, qb, &e)) return 1;
        }
    }
    return 0;
}

// coll_segment_cylinder 0x16b5c4: moved to src/engine/engine/coll_prims.cpp (GOW2 0x25e268)

// Reports a sphere of a touching a hull (or hull sphere) of b to both sides' callbacks. Here e->joint_b is
// b's hull index (group_joint / group_part) and e->sphere_b the index into b's world planes and
// group_material. hit.t is the depth found by the caller, 0 below 2. Returns the callbacks that answered
// something other than kCollContinue (0..2).
// @gow1 00169c54
s32 coll_report_sphere_hull(CollisionMesh* a, CollisionMesh* b, CollQuery* qa, CollQuery* qb, const CollSpherePair* e) {
    f32 t = e->key;
    if (!(t >= 2.0f)) t = 0.0f;
    const Vec4& pa = a->world_spheres.get()[u16(e->sphere_a)];
    const Vec4& pb = b->world_planes.get()[u16(e->sphere_b)];
    f32 dy = f32(pa.y) - f32(pb.y);
    f32 dx = f32(pa.x) - f32(pb.x);
    f32 dz = f32(pa.z) - f32(pb.z);
    const f32 ra = pa.w;
    const f32 len = std::sqrt(dz * dz + (dx * dx + dy * dy));
    if (len != 0.0f) {
        const f32 inv = 1.0f / len;
        dz = dz * inv;
        dx = dx * inv;
        dy = dy * inv;
    }
    const f32 hz = f32(pa.z) - dz * ra;
    const f32 hx = f32(pa.x) - ra * dx;
    const f32 hy = f32(pa.y) - ra * dy;
    CollHit& h = g_coll_hit;
    s32 ra_res = 0;
    if (qa->report) {
        g_coll_query = *qa;
        h.point.w = 1.0f;
        store(h.normal, dx, dy, dz, 0.0f);
        h.t = t;
        h.instance = b->owner->owner.get();
        h.material = mesh_material(b, b->group_material, u16(e->sphere_b));
        h._30 = mesh_material(a, a->sphere_material, u16(e->sphere_a));
        h.joint = b->group_joint.get()[u16(e->joint_b)];
        h.joint2 = a->sphere_joint.get()[u16(e->joint_a)];
        h.group = u32(b->owner->group);
        h.part = b->group_part.get()[u16(e->joint_b)];
        h.point.x = hx;
        h.point.y = hy;
        h.point.z = hz;
        ra_res = qa->report() != kCollContinue ? 1 : 0;
    }
    s32 rb_res = 0;
    if (qb->report) {
        g_coll_query = *qb;
        store(h.point, hx, hy, hz, 1.0f);
        store(h.normal, -dx, -dy, -dz, -0.0f);
        h.t = t;
        h.instance = a->owner->owner.get();
        h.material = mesh_material(a, a->sphere_material, u16(e->sphere_a));
        h._30 = mesh_material(b, b->group_material, u16(e->sphere_b));
        h.joint = a->sphere_joint.get()[u16(e->joint_a)];
        h.joint2 = b->group_joint.get()[u16(e->joint_b)];
        h.group = u32(a->owner->group);
        h.part = a->sphere_part.get()[u16(e->joint_a)];
        rb_res = qb->report() != kCollContinue ? 1 : 0;
    }
    return ra_res + rb_res;
}

// @gow1 0016c868 @gow2-open 0025fe0c
s32 collide_meshes_swapped(CollisionMesh* a, CollisionMesh* b, CollQuery* qa, CollQuery* qb) {
    return collide_meshes(b, a, qb, qa);
}

// the smaller mesh (by bounding radius) goes first
// @gow1 0016c824 @gow2-open 0025fdc8
s32 collide_meshes_ordered(CollisionMesh* a, CollisionMesh* b, CollQuery* qa, CollQuery* qb) {
    if (f32(a->sphere.w) <= f32(b->sphere.w)) return collide_meshes(a, b, qa, qb);
    return collide_meshes(b, a, qb, qa);
}

// Reports a sphere of a resting on face e->plane of hull e->hull of b. The other faces of the hull must not
// separate the sphere; when one or two of them also cut it, the contact moves to that edge or corner (in
// this build those tests get a zero-length segment and always fail, so such contacts are dropped).
// Returns the callbacks that answered something other than kCollContinue (0..2).
// @gow1 0016b848
s32 coll_report_sphere_face(CollisionMesh* a, CollisionMesh* b, CollQuery* qa, CollQuery* qb, const CollHullContact* e) {
    const u16 face = e->plane;
    const Vec4* planes = b->world_planes;
    const Vec4& s = a->world_spheres.get()[u16(e->sphere_a)];
    const Vec4& fp = planes[face];
    f32 t = e->key;
    const f32 r = s.w;
    f32 sz = s.z, sy = s.y, sx = s.x;
    f32 nz = fp.z, ny = fp.y, nx = fp.x;
    if (!(t >= -2.0f)) t = 0.0f;
    f32 pw = 1.0f, nw = 0.0f;
    u32 count = b->group_count.get()[u16(e->hull)];
    if (count != 0) {
        u16 cut[2];
        s32 ncut = 0;
        u32 k = u16(e->first_plane);
        for (; count != 0; --count, ++k) {
            if (u16(k) == face) continue;
            const Vec4& q = planes[u16(k)];
            const f32 d = sz * f32(q.z) + (sx * f32(q.x) + sy * f32(q.y)) + f32(q.w) - r;
            if (d > 0.0f) return 0;   // outside another face
            if (d <= (nz * f32(q.z) + (nx * f32(q.x) + ny * f32(q.y)) - 1.0f) * r || ncut > 1) continue;
            cut[ncut++] = u16(k);
        }
        Vec4 sphere, zero;
        store(sphere, sx, sy, sz, 1.0f);
        store(zero, 0, 0, 0, 0);
        s32 hit;
        if (ncut == 1) {
            Vec4 pt, dir;
            if (!coll_plane_plane(fp, planes[cut[0]], &pt, &dir)) return 0;
            hit = coll_segment_cylinder(sphere, zero, pt, dir, r, 1);
        } else if (ncut == 2) {
            Vec4 pt;
            if (!coll_three_planes(fp, planes[cut[0]], planes[cut[1]], &pt)) return 0;
            hit = coll_segment_sphere(sphere, zero, pt, r, 1);
        } else {
            goto report;
        }
        if (!hit) return 0;
        const CollHit& h = g_coll_hit;
        sx = h.point.x;
        t = h.t;
        nz = h.normal.z;
        ny = h.normal.y;
        nx = h.normal.x;
        nw = h.normal.w;
        pw = h.point.w;
        sz = h.point.z;
        sy = h.point.y;
    }
report:
    const f32 hw = pw - nw * r;
    const f32 hy = sy - ny * r;
    const f32 hz = sz - nz * r;
    const f32 hx = sx - nx * r;
    CollHit& h = g_coll_hit;
    s32 ra_res = 0;
    if (qa->report) {
        g_coll_query = *qa;
        store(h.point, hx, hy, hz, hw);
        store(h.normal, nx, ny, nz, nw);
        h.t = t;
        h.instance = b->owner->owner.get();
        h.material = mesh_material(b, b->group_material, face);
        h._30 = mesh_material(a, a->sphere_material, u16(e->sphere_a));
        h.joint = b->group_joint.get()[u16(e->hull)];
        h.joint2 = a->sphere_joint.get()[u16(e->joint_a)];
        h.group = u32(b->owner->group);
        h.part = b->group_part.get()[u16(e->hull)];
        ra_res = qa->report() != kCollContinue ? 1 : 0;
    }
    s32 rb_res = 0;
    if (qb->report) {
        g_coll_query = *qb;
        store(h.point, hx, hy, hz, hw);
        store(h.normal, -nx, -ny, -nz, -nw);
        h.t = t;
        h.instance = a->owner->owner.get();
        h.material = mesh_material(a, a->sphere_material, u16(e->sphere_a));
        h._30 = mesh_material(b, b->group_material, face);
        h.joint = a->sphere_joint.get()[u16(e->joint_a)];
        h.joint2 = b->group_joint.get()[u16(e->hull)];
        h.group = u32(a->owner->group);
        h.part = a->sphere_part.get()[u16(e->joint_a)];
        rb_res = qb->report() != kCollContinue ? 1 : 0;
    }
    return ra_res + rb_res;
}

namespace {
// min-heap of g_coll_scratch.e3 on the key (entry 0 unused)
void hull_heap_push(const CollHullContact& e) {
    CollScratch& s = g_coll_scratch;
    s32 c = s.count3;
    s.e3[c] = e;
    for (s32 parent = c >> 1; parent > 0; parent >>= 1) {
        if (f32(s.e3[parent].key) <= f32(e.key)) break;
        s.e3[c] = s.e3[parent];
        s.e3[parent] = e;
        c = parent;
    }
    s.count3 = s32(s.count3) + 1;
}
}  // namespace

// Mesh against mesh: every sphere of a against every hull of b. Contacts are sorted by depth and offered
// to the callbacks, deepest first, until one takes it. (Sphere-shaped hulls are tested with a zero-length
// segment, which never hits, so in this build only faces of real hulls report.)
// @gow1 0016c02c
s32 collide_meshes(CollisionMesh* a, CollisionMesh* b, CollQuery* qa, CollQuery* qb) {
    constexpr f32 kFltMax = 3.40282347e+38f;   // numeric_limits<float>::max() (0x52bbe8)
    CollScratch& s = g_coll_scratch;
    CollHullContact cur{};   // reused between contacts: fields not set for one keep the last values
    s.count3 = 1;
    const s32 na = s32(u32(a->num_spheres));
    for (s32 i = 0; i < na; ++i) {
        const Vec4& sp = a->world_spheres.get()[u16(i)];
        const f32 x = sp.x, y = sp.y, z = sp.z, r = sp.w;
        if (x == 0.0f && y == 0.0f && z == 0.0f && r == 0.0f) continue;
        const s32 ng = s32(u32(b->num_groups));
        u32 p = 0;
        for (s32 g = 0; g < ng; ++g) {
            const u32 count = b->group_count.get()[u16(g)];
            if (count == 1) {   // a sphere
                const Vec4& c = b->world_planes.get()[u16(p)];
                ++p;
                if (is_zero(c)) continue;
                Vec4 from, zero;
                store(from, x, y, z, r);
                store(zero, 0, 0, 0, 0);
                if (!coll_segment_sphere(from, zero, c, f32(c.w) + r, 0)) continue;
                cur.key = f32(g_coll_hit.t);
                cur.joint_a = u16(i);
                cur.sphere_a = u16(i);
                cur.hull = u16(g);
                cur.plane = u16(p - 1);
                hull_heap_push(cur);
                continue;
            }
            // a hull: the sphere must cut every face; the contact face is the one it is least deep behind
            s32 inside = 0;
            f32 best = -kFltMax;
            f32 nan_best = -1.0f;
            u32 k = 0;
            for (u32 n = count; n != 0; --n, ++k, ++p) {
                const Vec4& pl = b->world_planes.get()[u16(p)];
                if (is_zero(pl)) continue;
                const f32 d = (f32(pl.w) - r) + (f32(pl.z) * z + (f32(pl.x) * x + f32(pl.y) * y));
                if (!(d < 0.0f)) {
                    if (d > 0.0f || d == 0.0f) continue;
                    const f32 q = d / (d - d);   // NaN distance
                    if (q <= nan_best) continue;
                    nan_best = q;
                    cur.key = q;
                } else {
                    ++inside;
                    if (d <= best) continue;
                    best = d;
                    cur.key = -kFltMax;
                }
                cur.first_plane = u16(p - k);
                cur.joint_a = u16(i);
                cur.sphere_a = u16(i);
                cur.hull = u16(g);
                cur.plane = u16(p);
            }
            if (nan_best >= 0.0f) hull_heap_push(cur);
            if (s32(u32(b->group_count.get()[u16(g)])) > inside) continue;
            hull_heap_push(cur);
        }
    }

    while (s32(s.count3) > 1) {
        const s32 n = s32(s.count3) - 1;
        cur = s.e3[1];
        s.count3 = n;
        if (n != 1) {   // move the last entry to the root and sift it down
            s.e3[1] = s.e3[n];
            if (n > 2) {
                s32 i = 1;
                for (s32 c = 2; c < n;) {
                    if (c + 1 < n && f32(s.e3[c + 1].key) < f32(s.e3[c].key)) ++c;
                    const s32 next = c * 2;
                    if (f32(s.e3[i].key) <= f32(s.e3[c].key)) break;
                    CollHullContact t = s.e3[c];
                    s.e3[c] = s.e3[i];
                    s.e3[i] = t;
                    i = c;
                    c = next;
                }
            }
        }
        s32 r;
        if (b->group_count.get()[u16(cur.hull)] == 1)
            r = coll_report_sphere_hull(a, b, qa, qb, reinterpret_cast<const CollSpherePair*>(&cur));
        else
            r = coll_report_sphere_face(a, b, qa, qb, &cur);
        if (r) return 1;
    }
    return 0;
}

namespace {
// min-heap of g_coll_scratch.e2 on the key (entry 0 unused)
void segment_heap_push(const CollHeapEntry2& e) {
    CollScratch& s = g_coll_scratch;
    s32 c = s.count2;
    s.e2[c] = e;
    for (s32 parent = c >> 1; parent > 0 && f32(e.key) < f32(s.e2[parent].key); parent >>= 1) {
        s.e2[c] = s.e2[parent];
        s.e2[parent] = e;
        c = parent;
    }
    s.count2 = s32(s.count2) + 1;
}
}  // namespace

// Segment from..to against the mesh: candidate hits (entering a sphere, or crossing into a hull face) are
// sorted by distance and reported nearest first. Returns 0 (no hit), 1, or kCollStop when the callback
// asks to stop.
// @gow1 00168bb8
s32 collision_mesh_hit_segment(CollisionMesh* m, Vec4 from, Vec4 to) {
    auto* report = g_coll_query.report.get();
    if (u32(g_coll_query.flags) & kCollQuerySkipMesh) return 0;
    const f32 x0 = from.x, y0 = from.y, z0 = from.z, w0 = from.w;
    const f32 x1 = to.x, y1 = to.y, z1 = to.z, w1 = to.w;
    const f32 dy = y1 - y0;
    const f32 oy = y0 - f32(m->sphere.y);
    const f32 dx = x1 - x0;
    const f32 ox = x0 - f32(m->sphere.x);
    const f32 dz = z1 - z0;
    const f32 oz = z0 - f32(m->sphere.z);
    const f32 dw = w1 - w0;
    // reject by the bounding sphere
    const f32 a = dz * dz + (dx * dx + dy * dy);
    const f32 b = dz * oz + (dx * ox + dy * oy);
    const f32 a4 = a * -4.0f;
    const f32 b2 = b + b;
    const f32 r = m->sphere.w;
    const f32 disc = b2 * b2 + (oz * oz + (ox * ox + oy * oy) - r * r) * a4;
    if (!(disc > 0.0f)) return 0;
    const f32 sq = std::sqrt(disc);
    const f32 a2 = a + a;
    if (!(-b2 - sq <= a2 && b2 <= sq)) return 0;

    const bool hulls = u32(m->num_groups) != 0;
    u32 count;
    const Vec4* elems;
    if (hulls) {
        count = m->num_groups;
        elems = m->world_planes;
    } else {
        count = u32(m->num_spheres) & 0xff;
        elems = m->world_spheres;
    }
    CollScratch& s = g_coll_scratch;
    s.count2 = 1;
    mesh_update_if_stale(m);

    CollHeapEntry2 cur{};   // reused: a sphere entry keeps the last hull's first-plane field
    u32 p = 0;
    for (u32 k = 0; k != (count & 0xff); ++k) {
        const Vec4& e = elems[u16(p)];
        if (is_zero(e)) {
            p += hulls ? u32(m->group_count.get()[k]) : 1;
            continue;
        }
        const u32 n = hulls ? u32(m->group_count.get()[k]) : 1;
        if (n != 1) {   // a hull: the last face the segment crosses into
            f32 best = -1.0f;
            for (u32 j = 0, left = n; left != 0; --left, ++j, ++p) {
                const Vec4& pl = elems[u16(p)];
                const f32 d0 = w0 * f32(pl.w) + (z0 * f32(pl.z) + (x0 * f32(pl.x) + y0 * f32(pl.y)));
                if (!(d0 >= 0.0f)) continue;
                const f32 d1 = w1 * f32(pl.w) + (z1 * f32(pl.z) + (x1 * f32(pl.x) + y1 * f32(pl.y)));
                if (!(d1 < 0.0f)) continue;
                const f32 t = d0 / (d0 - d1);
                if (t <= best) continue;
                best = t;
                cur.key = t;
                cur.index = u16(k);
                cur.sphere = u16(p);
                cur._08 = u16(p - j);
            }
            if (best >= 0.0f) segment_heap_push(cur);
            continue;
        }
        // a sphere
        ++p;
        const f32 ey = y0 - f32(e.y);
        const f32 ex = x0 - f32(e.x);
        const f32 ez = z0 - f32(e.z);
        const f32 c = ez * ez + (ex * ex + ey * ey) - f32(e.w) * f32(e.w);
        if (!(c >= 0.0f)) continue;   // starts inside
        const f32 eb = dz * ez + (dx * ex + dy * ey);
        const f32 eb2 = eb + eb;
        const f32 ed = eb2 * eb2 + a4 * c;
        if (!(ed > 0.0f)) continue;
        const f32 t = (-eb2 - std::sqrt(ed)) / a2;
        if (!(t >= 0.0f && t <= 1.0f)) continue;
        cur.key = t;
        cur.index = u16(k);
        cur.sphere = u16(p - 1);
        segment_heap_push(cur);
    }

    for (;;) {
        if (s32(s.count2) < 2) return 0;
        const CollHeapEntry2 top = s.e2[1];
        const s32 cnt = s32(s.count2) - 1;
        s.count2 = cnt;
        if (cnt != 1) {   // move the last entry to the root and sift it down
            s.e2[1] = s.e2[cnt];
            s32 i = 1;
            for (s32 ch = 2; ch < cnt;) {
                if (ch + 1 < cnt && f32(s.e2[ch + 1].key) <= f32(s.e2[ch].key)) ++ch;
                const s32 next = ch * 2;
                if (f32(s.e2[i].key) <= f32(s.e2[ch].key)) break;
                CollHeapEntry2 t = s.e2[ch];
                s.e2[ch] = s.e2[i];
                s.e2[i] = t;
                i = ch;
                ch = next;
            }
        }
        const f32 t = top.key;
        const u16 k = top.index;
        const u16 pi = top.sphere;
        u32 mat = 0;
        if (u32(m->num_materials) != 0) {
            mat = mesh_material(m, hulls ? m->group_material : m->sphere_material, pi);
            if (mat != 0 && material_ignored(mat)) continue;
        }
        const f32 x = dx * t + x0;
        const f32 y = dy * t + y0;
        const f32 z = dz * t + z0;
        const f32 w = dw * t + w0;
        CollHit& h = g_coll_hit;
        const Vec4& e = elems[pi];
        if (!hulls || m->group_count.get()[k] == 1) {   // a sphere: normal from its center
            store(h.point, x, y, z, w);
            f32 ny = y - f32(e.y);
            f32 nx = x - f32(e.x);
            f32 nz = z - f32(e.z);
            const f32 len = std::sqrt(nz * nz + (nx * nx + ny * ny));
            if (len != 0.0f) {
                const f32 inv = 1.0f / len;
                nz = nz * inv;
                nx = nx * inv;
                ny = ny * inv;
            }
            store(h.normal, nx, ny, nz, 0.0f);
            h.t = t;
            h.material = mat;
            if (hulls) {
                h.joint = m->group_joint.get()[k];
                h.part = m->group_part.get()[k];
            } else {
                h.joint = m->sphere_joint.get()[k];
                h.part = m->sphere_part.get()[k];
            }
        } else {   // a hull face: the point must not be outside the hull's other faces
            bool outside = false;
            u32 q = top._08;
            for (u32 left = m->group_count.get()[k]; left != 0; --left, ++q) {
                const Vec4& o = elems[u16(q)];
                if (u16(q) != pi && 0.001f < w * f32(o.w) + (z * f32(o.z) + (x * f32(o.x) + y * f32(o.y)))) {
                    outside = true;
                    break;
                }
            }
            if (outside) continue;
            store(h.point, x, y, z, w);
            f32 ny = e.y, nx = e.x, nz = e.z;
            const f32 len = std::sqrt(nz * nz + (nx * nx + ny * ny));
            if (len != 0.0f) {
                const f32 inv = 1.0f / len;
                nz = nz * inv;
                nx = nx * inv;
                ny = ny * inv;
            }
            store(h.normal, nx, ny, nz, 0.0f);
            h.t = t;
            h.material = mat;
            h.joint = m->group_joint.get()[k];
            h.part = m->group_part.get()[k];
        }
        if (!report) return 1;
        const s32 res = report();
        if (res == kCollContinue) continue;
        return res == kCollStop ? kCollStop : 1;
    }
}

// ---------------------------------------------------------------------------------------------------------
// vtables

namespace {
u32 pure_type(CollShape* s) { pure_virtual(s); }
s32 pure_segment(CollShape* s, Vec4, Vec4) { pure_virtual(s); }
s32 pure_sphere(CollShape* s, Vec4, f32) { pure_virtual(s); }
s32 pure_sphere2(CollShape* s, Vec4, Vec4) { pure_virtual(s); }
s32 pure_point(CollShape* s, Vec4) { pure_virtual(s); }
s32 pure_collide(CollShape* s, CollShape*, CollQuery*, CollQuery*) { pure_virtual(s); }

void vt_dtor(CollShape* s) { collision_mesh_destruct(static_cast<CollisionMesh*>(s)); }
void vt_destroy(CollShape* s) { collision_mesh_destroy(static_cast<CollisionMesh*>(s)); }
bool vt_bounds(CollShape* s, Vec4* o) { return collision_mesh_bounds(static_cast<CollisionMesh*>(s), o); }
s32 vt_segment(CollShape* s, Vec4 a, Vec4 b) { return collision_mesh_hit_segment(static_cast<CollisionMesh*>(s), a, b); }
s32 vt_sphere(CollShape* s, Vec4 c, f32 r) { return collision_mesh_hit_sphere(static_cast<CollisionMesh*>(s), c, r); }
s32 vt_point(CollShape* s, Vec4 p) { return collision_mesh_hit_point(static_cast<CollisionMesh*>(s), p); }
s32 vt_collide(CollShape* s, CollShape* o, CollQuery* a, CollQuery* b) {
    return collision_mesh_collide(static_cast<CollisionMesh*>(s), o, a, b);
}
s32 vt_touch(CollShape* s, Vec4 c, f32 r) { return collision_mesh_touch_spheres(static_cast<CollisionMesh*>(s), c, r); }
}  // namespace

// the base class's view passes do nothing
// @gow1 00388ed8
void shape_view_begin(CollShape*) {}
// shape_view_pass (0x388edc) and shape_view_at (0x388ee4): moved to src/engine/engine/coll_shape_slots.cpp
void shape_view_pass(CollShape*, u32);
void shape_view_at(CollShape*, Vec4, u32);

// ---- the shape base class's own functions (0x388e9c..0x388f30)

// @gow1 00388f30 @gow2-twin 00421660
void shape_destruct(CollShape* s) { s->vt = &g_coll_shape_vt; }

// @gow1 00388f00 @gow2-twin 00421630
void shape_destroy(CollShape* s) {
    s->vt = &g_coll_shape_vt;
    mem::free(s);
}

// @gow1 00388e9c  (no bounds)
bool shape_no_bounds(CollShape*, Vec4*) { return false; }

// @gow1 00388ea4
u32 shape_no_joint(CollShape*) { return 0; }

// collision_mesh_kind (0x388ef0), collision_mesh_joint (0x388ef8) and shape_nop (0x388eb8..): moved to
// src/engine/engine/coll_shape_slots.cpp
void shape_nop(CollShape*);
// @gow1 00388eac  query_begin (slot 0x2c): a no-op that spills its arguments
void shape_query_nop(CollShape*, Vec4, f32) {}

// the base class's functions live with the generic shape code (0x388e9c..0x388f30)
const CollShapeVt g_coll_shape_vt = {   // @gow1 004d51a8 @gow2-twin 00515f40
    shape_destruct, shape_destroy, pure_type, shape_no_bounds, shape_no_joint, pure_segment, pure_sphere, pure_sphere2,
    pure_point, pure_collide, pure_sphere,
    shape_query_nop, shape_nop, {shape_nop, shape_nop, shape_nop, shape_nop, shape_nop, shape_nop},
    shape_view_begin, shape_view_pass, shape_view_pass, shape_view_at,
};

const CollShapeVt g_coll_mesh_vt = {   // @gow1 004d5100
    vt_dtor, vt_destroy, collision_mesh_kind, vt_bounds, collision_mesh_joint, vt_segment, vt_sphere, collision_mesh_hit_sphere2,
    vt_point, vt_collide, vt_touch,
    shape_query_nop, shape_nop, {shape_nop, shape_nop, shape_nop, shape_nop, shape_nop, shape_nop},
    shape_view_begin, shape_view_pass, shape_view_pass, shape_view_at,
};

const CollPairFn g_coll_pair[4][4] = {   // @gow1 004d5160
    {nullptr, nullptr, nullptr, nullptr},
    {nullptr, collide_spheres_spheres, collide_meshes, collide_meshes},
    {nullptr, collide_meshes_swapped, collide_bounds_bounds, collide_meshes_swapped},
    {nullptr, collide_meshes_swapped, collide_meshes, collide_meshes_ordered},
};

}  // namespace gowc::engine
