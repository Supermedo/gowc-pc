// SuperMedo God of War Collection PC - decompiled GOW1: asset-name normalisation and the "$/..." data-root
// path the asset loaders open.
#include "gow1/assets/asset_path.h"

#include <cstring>
#include <new>

#include "gow1/assets/c_ctype.h"
#include "gow1/platform/media.h"

namespace gowc::assets {

// @gow1 001101f8 @gow2 00206638  a copy of name with every run of '/' and '\\' made one '/', and lower-cased (the "C"
// locale table)
string* asset_name_normalize(string* out, const string* name) {
    new (out) string(*name);
    u32 i = 0;
    s64 prev_sep = -2;   // index of the last separator written
    while (i < out->size()) {
        char* p = out->myptr() + i;
        if (*p == '/' || *p == '\\') {
            if (s64(i) - 1 == prev_sep) {   // a second separator in a row: dropped
                out->erase(i, 1);
                continue;
            }
            *p = '/';
            prev_sep = i;
        }
        *p = char(c_tolower(u8(*p)));
        ++i;
    }
    return out;
}

// @gow1 00108de4 @gow2 001e9bfc  (no callers) the other way: a host path as a "$" data path. The normalised path, unless it
// already starts with '$' (then the name as it was) or is no longer than the data root: with a drive
// letter ("x:...") "$" + what follows the data root's length, otherwise "$/" + the path
string* asset_data_path(string* out, const string* name) {
    asset_name_normalize(out, name);
    if (out->size() != 0 && out->data()[0] == '$') {
        out->assign(*name);
        return out;
    }
    const u32 root = u32(std::strlen(media::data_root()));
    if (out->size() <= root) return out;
    if (out->data()[1] == ':') {
        string rest(*out, root, string::npos);
        string t("$");
        t.append(rest);
        out->assign(t);
    } else {
        string t("$/");
        t.append(*out);
        out->assign(t);
    }
    return out;
}

// @gow1 00109c98 @gow2 001eaab0  the path an asset name is opened by: the normalised name, and when that starts with '$'
// the data root (media::data_root, "/app_home/bp" until set) + '/' + the name from its third character
// ("$/x" -> "<root>/x")
string* asset_platform_path(string* out, const string* name) {
    asset_name_normalize(out, name);
    if (out->size() == 0 || out->data()[0] != '$') return out;
    const string root(media::data_root());
    const string with_sep = root + "/";
    const string head = with_sep;
    const string tail = out->substr(2);
    const string full = head + tail;
    *out = full;
    return out;
}

}  // namespace gowc::assets
