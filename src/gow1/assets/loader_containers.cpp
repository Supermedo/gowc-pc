// SuperMedo God of War Collection PC - decompiled GOW1: the package loader's container instantiations
// (0x41b278-0x41dc98 in the PS3 code): the out-of-line library templates for its two maps (assets by name,
// dependency lists by package) and the dependency vector<std::string>. Each is a small typed function over
// the library algorithm (sdk/ps3std tree / vector / string, render/dinkum_tree.h, render/dinkum_vector.h).
#include "gow1/assets/asset_manager.h"
#include "gow1/assets/loader_containers.h"

#include "gow1/render/dinkum_tree.h"
#include "gow1/render/dinkum_vector.h"
#include "sdk/ps3std/exception.h"

namespace gowc::assets {

// ---------------------------------------------------------------------------------------------- vector<string>

// @gow1 0041b798 @gow2 0046a6d0  vector<std::string>::_Xlen
void deps_vec_xlen() { ps3std::throw_length_error("vector<T> too long"); }

// @gow1 0041b278 @gow2 0046a1b0  vector<std::string>::_Tidy: the strings destroyed, the buffer freed, all three pointers zero
void deps_vec_tidy(ps3std::vector<ps3std::string>* v) { render::dinkum::tidy(v); }

// @gow1 0041b308 @gow2 0046a240  std::string::assign(right, roff, count) (this unit's copy of the library member)
ps3std::string* deps_string_assign(ps3std::string* s, const ps3std::string* right, u32 roff, u32 count) {
    return &s->assign(*right, roff, count);
}

// @gow1 0041d760 @gow2 0046c698  @gow1 00372d98 @gow2 003ff260  vector<std::string>::_Insert_n(where, count, val) (two copies)
void deps_vec_insert_n(ps3std::vector<ps3std::string>* v, ps3std::string* where, u32 count,
                       const ps3std::string* val) {
    render::dinkum::insert_n(v, where, count, *val, deps_vec_xlen);
}

// push_back as the loader inlines it (in place while there is room, else _Insert_n(end(), 1, val))
void deps_vec_push_back(ps3std::vector<ps3std::string>* v, const ps3std::string* val) {
    render::dinkum::push_back(v, *val, deps_vec_insert_n);
}

// ---------------------------------------------------------------------------------------------- dependency map

// @gow1 0041c998 @gow2 0046b8d0  map<string, vector<string>>::_Erase(subtree): each pair destroyed, every node freed
void deps_map_erase_subtree(PackageDepsMap* m, PackageDepsMap::Node* n) { m->erase_subtree(n); }

// @gow1 0041c1d0 @gow2 0046b108  map<string, vector<string>>::_Insert(addleft, where, value): a new red node with a copy of
// the pair, linked and rebalanced; *out = the new node
void deps_map_insert_at(PackageDepsMap::Node** out, PackageDepsMap* m, bool addleft, PackageDepsMap::Node* where,
                        const PackageDeps* value) {
    *out = m->insert_at(addleft, where, *value);
}

PackageDepsMap::Node* deps_map_insert(PackageDepsMap* m, const PackageDeps* value) {
    return render::dinkum::tree_insert_unique_less(
        m, value->name, value, AssetNameLess{},
        [](PackageDepsMap* t, bool addleft, PackageDepsMap::Node* where, const PackageDeps* v) {
            PackageDepsMap::Node* n;
            deps_map_insert_at(&n, t, addleft, where, v);
            return n;
        });
}

// ---------------------------------------------------------------------------------------------- asset map

// @gow1 0041bad0 @gow2 0046aa08  map<string, AssetHandle>::_Insert(addleft, where, value); *out = the new node
void name_map_insert_at(AssetNameMap::Node** out, AssetNameMap* m, bool addleft, AssetNameMap::Node* where,
                        const AssetNameEntry* value) {
    *out = m->insert_at(addleft, where, *value);
}

AssetNameMap::Node* name_map_insert(AssetNameMap* m, const AssetNameEntry* value) {
    return render::dinkum::tree_insert_unique_less(
        m, value->name, value, AssetNameLess{},
        [](AssetNameMap* t, bool addleft, AssetNameMap::Node* where, const AssetNameEntry* v) {
            AssetNameMap::Node* n;
            name_map_insert_at(&n, t, addleft, where, v);
            return n;
        });
}

// ~map as the loader's destructor inlines it: _Erase(root), the head relinked to itself and freed
template <class Tr, class EraseFn>
static void loader_map_destruct(Tr* m, EraseFn erase_subtree) {
    erase_subtree(m, m->head->parent.get());
    typename Tr::Node* h = m->head.get();
    m->size = 0;
    h->parent = h;
    h->left = h;
    h->right = h;
    ps3std::deallocate(m->head.get());
    m->size = 0;
    m->head = nullptr;
}

void deps_map_destruct(PackageDepsMap* m) { loader_map_destruct(m, deps_map_erase_subtree); }
void name_map_destruct(AssetNameMap* m) { loader_map_destruct(m, name_map_erase_subtree); }

}  // namespace gowc::assets
