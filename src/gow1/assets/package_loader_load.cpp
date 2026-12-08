// SuperMedo God of War Collection PC - decompiled GOW1: PackageLoader::load_dependencies (vtable 0x4d9930
// slot 0x0c): a package's list of dependencies, read once from "<name>.assets"
// (<PackageAssets><Asset cookedAsset="..." [packageOnly="..."]/>...), each dependency loaded in turn.
#include <memory>
#include "gow1/sound/scoped_timer.h"
#include <new>

#include "gow1/assets/asset_path.h"
#include "gow1/assets/asset_manager.h"
#include "gow1/assets/loader_containers.h"
#include "gow1/engine/stopwatch.h"
#include "gow1/fx/fx_tail.h"
#include "gow1/game/std_string.h"
#include "gow1/xml/tinyxml.h"
#include "gow1/xpath/xpath.h"

extern "C" {
extern gowc::engine::Stopwatch g_00810348;   // the asset timing stopwatch (engine/stopwatch.cpp)
// not decompiled yet
}

namespace gowc::xpath {
void processor_construct(XPathProcessor* self, TiXmlNode* root, const char* xpath);   // 0x309cd4
u32 processor_compute_node_set_size(XPathProcessor* self);                           // 0x30f324
void* processor_result_node_at(XPathProcessor* self, u32 index);                     // 0x3080a0
}  // namespace gowc::xpath
namespace gowc::ps3std {
void processor_destruct(xpath::XPathProcessor* self);   // 0x444838 ~xpath_processor
}

namespace gowc::assets {

// std::pair<const std::string, std::vector<std::string>> copy: the vector gets a buffer of exactly size()
PackageDeps::PackageDeps(const PackageDeps& o) {
    game::copy_construct(&name, &o.name);
    deps.construct();
    const u32 n = o.deps.size();
    if (o.deps.first && n != 0) {
        if (ps3std::max_size<ps3std::string>() < n) deps_vec_xlen();
        ps3std::string* buf = ps3std::allocate<ps3std::string>(n);
        deps.first = buf;
        deps.last = buf;
        deps.end = buf + n;
        for (const ps3std::string* s = o.deps.first.get(); s != o.deps.last.get(); ++s, ++buf)
            ps3std::construct(buf, *s);
        deps.last = buf;
    }
}

PackageDeps::~PackageDeps() {
    deps_vec_tidy(&deps);
    game::destruct(&name);
}

namespace {

// storage for an object constructed and destroyed by hand (a by-value result, a stack object)
template <class T>
struct Slot {
    alignas(T) u8 storage[sizeof(T)];
    T* get() { return reinterpret_cast<T*>(storage); }
};

}  // namespace

// @gow1 002c5a04 @gow2 0032abd4  The dependency list of package `name`. A package already in the map returns its list as
// it is. Otherwise an empty list is entered, "<platform path>.assets" is read and parsed, every
// /PackageAssets/Asset without a packageOnly attribute adds its cookedAsset name, and the loader's
// load_dependencies (this function through the vtable) runs for each name. Asset log level 2 prints the
// start time and the time taken.
ps3std::vector<ps3std::string>* package_loader_load_dependencies(PackageLoader* self,
                                                                 const game::StdString* name) {
    const f64 t0 = sound::stopwatch_seconds(&g_00810348);
    if (fx::asset_log_level() == 2)
        debug_log("%s - 1_StartGetChildDependencies: %0.3f\n", name->myptr(), t0);

    auto& map = self->assets;
    auto* found = map.find(*name);
    if (found != map.head.get()) return &found->value.deps;

    // assets.insert(value_type(std::string(name), std::vector<std::string>()))
    ps3std::TreeNode<PackageDeps>* node;
    {
        game::StdString key;
        game::copy_construct(&key, name);
        Slot<PackageDeps> value;
        game::copy_construct(&value.get()->name, &key);
        value.get()->deps.construct();
        node = deps_map_insert(&map, value.get());
        std::destroy_at(value.get());
        game::destruct(&key);
    }
    ps3std::vector<ps3std::string>* deps = &node->value.deps;

    Slot<ps3std::string> file;
    {
        Slot<ps3std::string> path;
        asset_platform_path(path.get(), reinterpret_cast<const ps3std::string*>(name));
        string_printf(file.get(), "%s.assets", path.get()->c_str());
        std::destroy_at(path.get());
    }
    Slot<ps3std::string> body_slot;
    ps3std::string& body = *new (body_slot.get()) ps3std::string();
    if (load_file_as_string(file.get()->c_str(), &body) >= 1) {
        xml::TiXmlDocument doc;
        xml::document_construct(&doc);
        xml::document_parse(&doc, body.c_str(), nullptr, xml::TiXmlEncoding(0));
        xml::TiXmlElement* root = xml::node_first_child_element(static_cast<xml::TiXmlNode*>(&doc));

        Slot<xpath::XPathProcessor> xp;
        xpath::processor_construct(xp.get(), root, "/PackageAssets/Asset");
        const u32 n = xpath::processor_compute_node_set_size(xp.get());
        deps->reserve(n);
        if (s32(n) > 0) {
            for (u32 i = 0; i != n; ++i) {
                auto* asset = static_cast<xml::TiXmlNode*>(xpath::processor_result_node_at(xp.get(), i));
                auto* vt = static_cast<const xml::TiXmlNodeVt*>(asset->vt.get());
                xml::TiXmlElement* e = vt->to_element(asset);
                if (xml::element_attribute(e, "packageOnly") == nullptr) {
                    ps3std::string dep(xml::element_attribute(e, "cookedAsset"));
                    deps_vec_push_back(deps, &dep);
                }
            }
        }
        ps3std::processor_destruct(xp.get());

        // ~TiXmlDocument: the error text, then ~TiXmlNode
        doc.vt = &xml::g_document_vt;
        game::destruct(reinterpret_cast<game::StdString*>(&doc.errorDesc));
        xml::node_destruct(&doc);
    }

    for (ps3std::string* dep = deps->first.get(); dep != deps->last.get(); ++dep)
        self->vt->load_dependencies(self, reinterpret_cast<const game::StdString*>(dep));

    if (fx::asset_log_level() == 2) {
        const f64 t1 = sound::stopwatch_seconds(&g_00810348);
        debug_log("%s - 2_EndGetChildDependencies: %0.3f : %0.3fms\n", name->myptr(), t1,
                    (t1 - t0) * f64(1000.0f));
    }
    std::destroy_at(&body);
    std::destroy_at(file.get());
    return deps;
}

}  // namespace gowc::assets
