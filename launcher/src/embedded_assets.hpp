#pragma once

#include <cctype>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>

namespace gowc {

struct EmbeddedAsset {
    const uint8_t* data = nullptr;
    size_t size = 0;

    bool empty() const { return !data || size == 0; }
    std::span<const uint8_t> bytes() const { return {data, size}; }
};

namespace detail {

extern "C" {
extern const uint8_t gowc_asset_cinzel_ttf_start[];
extern const uint8_t gowc_asset_cinzel_ttf_end[];
extern const uint8_t gowc_asset_backdrop_png_start[];
extern const uint8_t gowc_asset_backdrop_png_end[];
extern const uint8_t gowc_asset_gamesel_png_start[];
extern const uint8_t gowc_asset_gamesel_png_end[];
extern const uint8_t gowc_asset_gow1_png_start[];
extern const uint8_t gowc_asset_gow1_png_end[];
extern const uint8_t gowc_asset_gow2_png_start[];
extern const uint8_t gowc_asset_gow2_png_end[];
}

inline EmbeddedAsset make_asset(const uint8_t* start, const uint8_t* end) {
    const uintptr_t s = reinterpret_cast<uintptr_t>(start);
    const uintptr_t e = reinterpret_cast<uintptr_t>(end);
    return {start, e >= s ? static_cast<size_t>(e - s) : 0u};
}

}  // namespace detail

inline EmbeddedAsset embedded_cinzel_ttf() {
    return detail::make_asset(detail::gowc_asset_cinzel_ttf_start, detail::gowc_asset_cinzel_ttf_end);
}

inline EmbeddedAsset embedded_backdrop_png() {
    return detail::make_asset(detail::gowc_asset_backdrop_png_start, detail::gowc_asset_backdrop_png_end);
}

inline EmbeddedAsset embedded_gamesel_icon_png() {
    return detail::make_asset(detail::gowc_asset_gamesel_png_start, detail::gowc_asset_gamesel_png_end);
}

inline EmbeddedAsset embedded_gow1_icon_png() {
    return detail::make_asset(detail::gowc_asset_gow1_png_start, detail::gowc_asset_gow1_png_end);
}

inline EmbeddedAsset embedded_gow2_icon_png() {
    return detail::make_asset(detail::gowc_asset_gow2_png_start, detail::gowc_asset_gow2_png_end);
}

inline EmbeddedAsset embedded_icon_for_name(const char* name_or_stem) {
    if (!name_or_stem || !*name_or_stem) return embedded_gamesel_icon_png();
    std::string low;
    for (const char* p = name_or_stem; *p; ++p) {
        low.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(*p))));
    }
    if (low == "gow1" || low == "gow1_256" || low == "gow1_256.png" || low == "god of war") {
        return embedded_gow1_icon_png();
    }
    if (low == "gow2" || low == "gow2_256" || low == "gow2_256.png" || low == "god of war ii") {
        return embedded_gow2_icon_png();
    }
    return embedded_gamesel_icon_png();
}

}  // namespace gowc
