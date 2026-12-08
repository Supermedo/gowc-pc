// SuperMedo God of War Collection PC - PC feature test aid: renders the PC button icons (src/platform/pc_icons.cpp)
// at one size into a raw premultiplied BGRA picture for work/k1_icons_sheet.py:
//   pc_icon_sheet <out.raw> <icon height px>
// row 1: the Xbox icons; row 2: sample key caps and the WASD cluster; row 3: compact caps. The file: "w h\n" then w*h*4 bytes.
#include <cstdio>
#include <cstdlib>
#include <vector>

#include "platform/input_bindings.h"
#include "platform/pc_ui.h"

namespace bd = gowc::platform::bindings;
namespace ui = gowc::platform::ui;

int main(int argc, char** argv) {
    if (argc < 3) return 2;
    const float h = float(std::atof(argv[2]));
    const int W = int(h * 26.0f), H = int(h * 4.6f);
    std::vector<uint32_t> px(size_t(W) * H, 0);
    ui::Canvas c{px.data(), W, H, W};
    const uint8_t pads[] = {bd::kPadA, bd::kPadB, bd::kPadX, bd::kPadY, bd::kPadLB, bd::kPadRB, bd::kPadLT,
                            bd::kPadRT, bd::kPadView, bd::kPadMenu, bd::kPadUp, bd::kPadDown, bd::kPadLeft,
                            bd::kPadRight, bd::kPadLS, bd::kPadRS, bd::kPadLsUp, bd::kPadRsRight};
    float x = h * 0.4f;
    for (uint8_t p : pads) {
        const float w = (p == bd::kPadLB || p == bd::kPadRB) ? h * 1.52f : h;
        ui::pad_icon(c, x + w * 0.5f, h * 0.75f, h, p, 1.0f);
        x += w + h * 0.3f;
    }
    // L3 (the pressed-in stick) through its action
    ui::action_icon(c, x + h * 0.5f, h * 0.75f, h, bd::kL3, 1, 1.0f);
    const char* keys[] = {"W", "A", "S", "D", "Space", "Enter", "Esc", "Shift", "Q", "E", "F1", "Up", "Left"};
    x = h * 0.4f;
    for (const char* k : keys) {
        const float w = ui::key_icon_width(k, h);
        ui::key_icon(c, x + w * 0.5f, h * 2.25f, h, k, 1.0f);
        x += w + h * 0.3f;
    }
    // the left stick as keys (default W A S D)
    const float w = ui::action_icon_width(-1, 2, h);
    ui::action_icon(c, x + w * 0.5f, h * 2.25f, h, -1, 2, 1.0f);
    // row 3: the compact caps the games' prompts use (one button wide; key-top signs), through a bound action
    // (this changes the tool's own settings.ini beside it, not the games')
    const char* compact[] = {"Space", "Enter", "Shift", "Bksp", "Tab", "Esc", "PgUp", "Num+", "Ctrl"};
    x = h * 0.4f;
    for (const char* k : compact) {
        bd::Binding b = bd::get(bd::kCross);
        b.key[0] = bd::key_from_name(k);
        bd::set(bd::kCross, b);
        const float cw = ui::action_icon_width(bd::kCross, 2, h, true);
        ui::action_icon(c, x + cw * 0.5f, h * 3.65f, h, bd::kCross, 2, 1.0f, true);
        x += cw + h * 0.3f;
    }
    FILE* f = std::fopen(argv[1], "wb");
    if (!f) return 1;
    std::fprintf(f, "%d %d\n", W, H);
    std::fwrite(px.data(), 4, px.size(), f);
    std::fclose(f);
    return 0;
}
