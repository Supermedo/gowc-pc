// SuperMedo God of War Collection PC - a native MPEG-2 video decoder (ISO/IEC 13818-2), written for the
// port's cellVdec (src/sdk/vdec.cpp). Own code from the standard; no third-party decoder.
//
// What GOW1's movies need (every /_movies/*.m2v in gow1.psarc checked, see HANDOFF):
// Main Profile @ Main Level, 640x480, 4:2:0, progressive_sequence = 1, frame pictures only, frame_pred_
// frame_dct = 1, I/P/B pictures, intra_dc_precision 9, q_scale_type 0 or 1, intra_vlc_format 0 or 1,
// zigzag scan. The decoder implements the whole frame-picture / frame-prediction path of Main Profile
// (both scans, both quantiser scales, both intra VLC tables, quantiser matrices, concealment vectors,
// skipped macroblocks); field pictures, field prediction / field DCT and dual prime are not implemented
// and are reported once in the log (the picture is still output, those macroblocks predicted as frame).
//
// Use: feed access units in decode order; pictures come out in display order (an I/P picture is held
// until the next I/P picture or flush, a B picture comes out at once).
#pragma once

#include <memory>
#include <vector>

#include "gowc/types.h"

namespace gowc::sdk::mpeg2 {

struct Picture {
    u16 width = 0, height = 0;          // horizontal_size / vertical_size (the visible part)
    u16 mb_width = 0, mb_height = 0;    // in macroblocks (the planes are 16 * mb_width wide)
    u8 aspect_ratio = 0;                // aspect_ratio_information
    u8 frame_rate_code = 0;
    u8 progressive_sequence = 0;
    u8 picture_coding_type = 0;         // 1 I, 2 P, 3 B
    u8 top_field_first = 0, repeat_first_field = 0, progressive_frame = 0;
    u16 temporal_reference = 0;
    u32 bit_rate = 0;                   // in 400 bit/s units (with the extension)
    u64 tag = 0;                        // the caller's value given with the access unit that held it
    std::vector<u8> y, cb, cr;          // planes: luma pitch 16 * mb_width, chroma pitch 8 * mb_width

    u32 y_pitch() const { return u32(mb_width) * 16; }
    u32 c_pitch() const { return u32(mb_width) * 8; }
};

using PicturePtr = std::shared_ptr<const Picture>;

class Decoder {
public:
    Decoder();
    ~Decoder();
    Decoder(const Decoder&) = delete;
    Decoder& operator=(const Decoder&) = delete;

    // decodes every picture that starts in data (headers are kept between calls); pictures that are
    // complete in display order are appended to out, each carrying the tag of the call that held it
    void decode(const u8* data, size_t size, u64 tag, std::vector<PicturePtr>& out);
    // the end of the sequence: the held reference picture comes out
    void flush(std::vector<PicturePtr>& out);
    // forget everything (headers and pictures)
    void reset();

    // the last sequence header's values (0 before one was seen)
    u16 width() const;
    u16 height() const;
    u8 frame_rate_code() const;
    // slices that broke off on a code the tables do not know (a damaged stream, or a decoder bug)
    u32 errors() const;

private:
    struct State;
    std::unique_ptr<State> s_;
};

enum ColorMatrix : int { kBt601 = 0, kBt709 = 1 };

// the picture's visible width x height as 32-bit pixels: rgba_order puts the bytes R,G,B,A, otherwise
// A,R,G,B; studio-range Y'CbCr through the given matrix; chroma by nearest sample
void to_rgba32(const Picture& p, u8* out, u32 out_pitch, bool rgba_order, u8 alpha, ColorMatrix matrix);

}  // namespace gowc::sdk::mpeg2
