// SuperMedo God of War Collection PC - PC feature: the games' own PS3 trophies (see trophies.h).
#include "platform/trophies.h"

#include <zlib.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <deque>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <string>
#include <system_error>
#include <vector>

#include "gowc/arena.h"
#include "platform/pc_sound.h"
#include "sdk/ps3_api.h"

namespace gowc::ps3 {
std::filesystem::path user_data_root();   // (sdk/cellfs.cpp) the folder /dev_hdd0 is kept in: userdata next to the exe
}

namespace gowc::platform::trophies {
namespace {

namespace fs = std::filesystem;
using Clock = std::chrono::steady_clock;

struct Entry {
    int id = 0, pid = -1;   // pid: the platinum it counts toward (-1 none)
    char grade = 'B';
    bool hidden = false;
    std::string name, detail;
    std::vector<uint32_t> icon;   // premultiplied BGRA
    int iw = 0, ih = 0;
    bool unlocked = false;   // (g_lock)
    int64_t time = 0;        // (g_lock)
};
struct Set {
    std::string comm;    // "NPWR00950_00"
    std::string title;
    std::vector<Entry> list;   // in id order
};

std::mutex g_load_lock;
std::atomic<bool> g_loaded{false};
std::mutex g_lock;   // the unlocks and the pop-ups
Set g_set;           // (whole once g_loaded: only `unlocked` and `time` change, under g_lock)

// the pop-ups: indices into g_set.list, shown one after the other
constexpr float kIn = 0.30f, kHold = 4.5f, kOut = 0.45f, kGap = 0.25f;   // seconds
std::deque<int> g_queue;
int g_cur = -1;
Clock::time_point g_start, g_ended;
float g_alpha = 0.0f, g_slide = 0.0f;

uint32_t be32(const uint8_t* p) { return uint32_t(p[0]) << 24 | uint32_t(p[1]) << 16 | uint32_t(p[2]) << 8 | p[3]; }
uint64_t be64(const uint8_t* p) { return uint64_t(be32(p)) << 32 | be32(p + 4); }

// a file of the game copy, whole (through cellFs: a folder copy or a disc image)
bool read_disc(const std::string& path, std::vector<uint8_t>& out) {
    be<s32> fd;
    if (::cellFsOpen(path.c_str(), 0, &fd, nullptr, 0) != 0) return false;
    out.clear();
    std::vector<uint8_t> buf(1u << 20);
    bool ok = true;
    for (;;) {
        be<u64> got;
        if (::cellFsRead(fd, buf.data(), buf.size(), &got) != 0) {
            ok = false;
            break;
        }
        const uint64_t n = got;
        if (!n) break;
        out.insert(out.end(), buf.data(), buf.data() + n);
        if (out.size() > (64u << 20)) {   // (no trophy pack is this big)
            ok = false;
            break;
        }
    }
    ::cellFsClose(fd);
    return ok;
}

// an 8-bit RGBA or RGB PNG (not interlaced: the trophy icons) as premultiplied BGRA
bool decode_png(const uint8_t* p, size_t n, std::vector<uint32_t>& out, int& w, int& h) {
    static const uint8_t kSig[8] = {0x89, 'P', 'N', 'G', 0x0d, 0x0a, 0x1a, 0x0a};
    if (n < 33 || std::memcmp(p, kSig, 8) != 0) return false;
    int depth = 0, type = -1, interlace = 0;
    w = h = 0;
    std::vector<uint8_t> z;
    for (size_t at = 8; at + 12 <= n;) {
        const uint32_t len = be32(p + at);
        if (len > n - at - 12) return false;
        const uint8_t* t = p + at + 4;
        const uint8_t* d = p + at + 8;
        if (std::memcmp(t, "IHDR", 4) == 0 && len >= 13) {
            w = int(be32(d));
            h = int(be32(d + 4));
            depth = d[8];
            type = d[9];
            interlace = d[12];
        } else if (std::memcmp(t, "IDAT", 4) == 0) {
            z.insert(z.end(), d, d + len);
        } else if (std::memcmp(t, "IEND", 4) == 0) {
            break;
        }
        at += 12 + size_t(len);
    }
    if (w <= 0 || h <= 0 || w > 2048 || h > 2048 || depth != 8 || (type != 6 && type != 2) || interlace) return false;
    const size_t bpp = type == 6 ? 4 : 3, stride = size_t(w) * bpp;
    std::vector<uint8_t> raw((stride + 1) * size_t(h));
    uLongf got = uLongf(raw.size());
    if (uncompress(raw.data(), &got, z.data(), uLong(z.size())) != Z_OK || got != raw.size()) return false;
    std::vector<uint8_t> prev(stride, 0), cur(stride, 0);
    out.assign(size_t(w) * h, 0);
    for (int y = 0; y < h; ++y) {
        const uint8_t* s = &raw[size_t(y) * (stride + 1)];
        const uint8_t f = *s++;
        for (size_t i = 0; i < stride; ++i) {
            const int a = i >= bpp ? cur[i - bpp] : 0, b = prev[i], c = i >= bpp ? prev[i - bpp] : 0;
            int v = s[i];
            switch (f) {
            case 0: break;
            case 1: v += a; break;
            case 2: v += b; break;
            case 3: v += (a + b) >> 1; break;
            case 4: {
                const int q = a + b - c, pa = std::abs(q - a), pb = std::abs(q - b), pc = std::abs(q - c);
                v += pa <= pb && pa <= pc ? a : pb <= pc ? b : c;
                break;
            }
            default: return false;
            }
            cur[i] = uint8_t(v);
        }
        for (int x = 0; x < w; ++x) {
            const uint8_t* q = &cur[size_t(x) * bpp];
            const uint32_t al = bpp == 4 ? q[3] : 255;
            const uint32_t r = (q[0] * al + 127) / 255, g = (q[1] * al + 127) / 255, b = (q[2] * al + 127) / 255;
            out[size_t(y) * w + x] = b | g << 8 | r << 16 | al << 24;
        }
        std::swap(prev, cur);
    }
    return true;
}

// XML text (UTF-8, with entities) as one line of Latin-1, what pc_ui text draws: quotes and dashes outside Latin-1 as
// their plain ASCII ones
void put_cp(std::string& out, uint32_t cp) {
    switch (cp) {
    case '\n': case '\r': case '\t': cp = ' '; break;
    case 0x2018: case 0x2019: case 0x201b: case 0x2032: case 0x91: case 0x92: out += '\''; return;
    case 0x201c: case 0x201d: case 0x93: case 0x94: out += '"'; return;
    case 0x2013: case 0x2014: case 0x96: case 0x97: out += '-'; return;
    case 0x2026: case 0x85: out += "..."; return;
    case 0x2122: case 0x99: out += "(TM)"; return;
    default: break;
    }
    if (cp == ' ' && (out.empty() || out.back() == ' ')) return;   // (one space between words)
    if (cp < 0x80 || (cp >= 0xa0 && cp < 0x100)) out += char(cp);
    else out += '?';
}
std::string latin1(const std::string& s) {
    std::string out;
    for (size_t i = 0; i < s.size();) {
        const unsigned char c = static_cast<unsigned char>(s[i]);
        if (c == '&') {
            static const struct { const char* e; char ch; } kEnt[] = {
                {"&amp;", '&'}, {"&lt;", '<'}, {"&gt;", '>'}, {"&quot;", '"'}, {"&apos;", '\''}};
            bool done = false;
            for (const auto& e : kEnt)
                if (s.compare(i, std::strlen(e.e), e.e) == 0) {
                    put_cp(out, uint8_t(e.ch));
                    i += std::strlen(e.e);
                    done = true;
                    break;
                }
            if (done) continue;
            const size_t semi = s.find(';', i);
            if (s.compare(i, 2, "&#") == 0 && semi != std::string::npos && semi - i < 12) {
                const bool hex = i + 2 < s.size() && (s[i + 2] == 'x' || s[i + 2] == 'X');
                put_cp(out, uint32_t(std::strtoul(s.c_str() + i + (hex ? 3 : 2), nullptr, hex ? 16 : 10)));
                i = semi + 1;
                continue;
            }
        }
        uint32_t cp = c;
        int len = 1;
        if (c >= 0xc0 && c < 0xe0) { cp = c & 0x1f; len = 2; }
        else if (c >= 0xe0 && c < 0xf0) { cp = c & 0x0f; len = 3; }
        else if (c >= 0xf0 && c < 0xf8) { cp = c & 0x07; len = 4; }
        bool utf8 = len > 1 && i + size_t(len) <= s.size();
        for (int k = 1; utf8 && k < len; ++k) utf8 = (static_cast<unsigned char>(s[i + k]) & 0xc0) == 0x80;
        if (!utf8) {   // (not UTF-8: the byte as Windows-1252 / Latin-1)
            put_cp(out, c);
            ++i;
            continue;
        }
        for (int k = 1; k < len; ++k) cp = cp << 6 | (static_cast<unsigned char>(s[i + k]) & 0x3f);
        i += size_t(len);
        put_cp(out, cp);
    }
    while (!out.empty() && out.back() == ' ') out.pop_back();
    return out;
}

std::string attr(const std::string& tag, const char* name) {
    const std::string k = std::string(" ") + name + "=\"";
    size_t a = tag.find(k);
    if (a == std::string::npos) return {};
    a += k.size();
    const size_t b = tag.find('"', a);
    return b == std::string::npos ? std::string() : tag.substr(a, b - a);
}
// the text between <el> and </el> in s[from, to)
std::string element(const std::string& s, size_t from, size_t to, const char* el) {
    const std::string open = std::string("<") + el + ">", close = std::string("</") + el + ">";
    const size_t a = s.find(open, from);
    if (a == std::string::npos || a >= to) return {};
    const size_t b = s.find(close, a);
    if (b == std::string::npos || b > to) return {};
    return s.substr(a + open.size(), b - a - open.size());
}
// each <trophy ...> tag of an SFM: fn(the tag, where the element ends)
template <class Fn>
void each_trophy(const std::string& s, Fn fn) {
    for (size_t at = s.find("<trophy "); at != std::string::npos; at = s.find("<trophy ", at + 1)) {
        const size_t end = s.find('>', at);
        if (end == std::string::npos) break;
        size_t close = s.find("</trophy>", end);
        if (s[end - 1] == '/' || close == std::string::npos) close = end;
        fn(s.substr(at, end + 1 - at), end + 1, close);
    }
}

bool load_trp(const std::string& comm, Set& set) {
    std::vector<uint8_t> d;
    const std::string path = "/dev_bdvd/PS3_GAME/TROPDIR/" + comm + "/TROPHY.TRP";
    if (!read_disc(path, d)) {
        gowc::log("[trophies] %s is not in the game copy: no trophies\n", path.c_str());
        return false;
    }
    if (d.size() < 0x40 || be32(d.data()) != 0xdca24d00u) {
        gowc::log("[trophies] %s is not a trophy pack\n", path.c_str());
        return false;
    }
    const uint32_t count = be32(&d[0x10]), esize = be32(&d[0x14]);
    struct File { const uint8_t* p; size_t n; };
    auto find = [&](const char* name) -> File {
        for (uint32_t i = 0; i < count && esize >= 0x30; ++i) {
            const size_t e = 0x40 + size_t(i) * esize;
            if (e + 0x30 > d.size()) break;
            char nm[33] = {};
            std::memcpy(nm, &d[e], 32);
            if (std::strcmp(nm, name) != 0) continue;
            const uint64_t off = be64(&d[e + 0x20]), size = be64(&d[e + 0x28]);
            if (off > d.size() || size > d.size() - off) return {nullptr, 0};
            return {d.data() + off, size_t(size)};
        }
        return {nullptr, 0};
    };
    const File conf_f = find("TROPCONF.SFM"), trop_f = find("TROP.SFM");
    if (!conf_f.p || !trop_f.p) {
        gowc::log("[trophies] %s has no TROPCONF.SFM / TROP.SFM\n", path.c_str());
        return false;
    }
    const std::string conf(reinterpret_cast<const char*>(conf_f.p), conf_f.n);
    const std::string trop(reinterpret_cast<const char*>(trop_f.p), trop_f.n);
    set.comm = comm;
    set.title = latin1(element(trop, 0, trop.size(), "title-name"));
    each_trophy(conf, [&](const std::string& tag, size_t, size_t) {
        const std::string id = attr(tag, "id");
        if (id.empty()) return;
        Entry e;
        e.id = std::atoi(id.c_str());
        e.hidden = attr(tag, "hidden") == "yes";
        const std::string t = attr(tag, "ttype");
        e.grade = t.empty() ? 'B' : char(std::toupper(static_cast<unsigned char>(t[0])));
        const std::string pid = attr(tag, "pid");
        e.pid = pid.empty() ? -1 : std::atoi(pid.c_str());
        set.list.push_back(std::move(e));
    });
    each_trophy(trop, [&](const std::string& tag, size_t from, size_t to) {
        const std::string id = attr(tag, "id");
        if (id.empty()) return;
        const int n = std::atoi(id.c_str());
        for (Entry& e : set.list)
            if (e.id == n) {
                e.name = latin1(element(trop, from, to, "name"));
                e.detail = latin1(element(trop, from, to, "detail"));
            }
    });
    std::sort(set.list.begin(), set.list.end(), [](const Entry& a, const Entry& b) { return a.id < b.id; });
    int icons = 0;
    for (Entry& e : set.list) {
        char nm[32];
        std::snprintf(nm, sizeof nm, "TROP%03d.PNG", e.id);
        const File f = find(nm);
        if (f.p && decode_png(f.p, f.n, e.icon, e.iw, e.ih)) ++icons;
        else e.icon.clear();
        if (e.name.empty()) e.name = "Trophy " + std::to_string(e.id);
    }
    gowc::log("[trophies] %s: \"%s\", %d trophies, %d icons\n", comm.c_str(), set.title.c_str(), int(set.list.size()), icons);
    return !set.list.empty();
}

fs::path saved_file(const std::string& comm) { return gowc::ps3::user_data_root() / "trophies" / (comm + ".txt"); }

void load_saved(Set& set) {
    std::ifstream f(saved_file(set.comm));
    std::string line;
    int n = 0;
    while (std::getline(f, line)) {
        if (line.empty() || line[0] == '#') continue;
        int id = -1;
        long long t = 0;
        if (std::sscanf(line.c_str(), "%d %lld", &id, &t) < 1) continue;
        for (Entry& e : set.list)
            if (e.id == id && !e.unlocked) {
                e.unlocked = true;
                e.time = t;
                ++n;
            }
    }
    if (n) gowc::log("[trophies] %d unlocked before\n", n);
}

// (g_lock) the unlocks into the file: written beside it, then put in its place
void save_locked() {
    const fs::path file = saved_file(g_set.comm), tmp = fs::path(file).concat(".new");
    std::error_code ec;
    fs::create_directories(file.parent_path(), ec);
    {
        std::ofstream f(tmp, std::ios::binary | std::ios::trunc);
        if (!f) {
            gowc::log("[trophies] cannot write %s\n", tmp.string().c_str());
            return;
        }
        f << "# God of War Collection PC: " << g_set.title << " unlocked (trophy id, unix time)\n";
        for (const Entry& e : g_set.list)
            if (e.unlocked) f << e.id << ' ' << static_cast<long long>(e.time) << '\n';
        if (!f.flush()) return;
    }
    fs::rename(tmp, file, ec);
    if (ec) {   // (a rename that does not replace)
        fs::remove(file, ec);
        fs::rename(tmp, file, ec);
    }
}

int index_of(int id) {
    for (size_t i = 0; i < g_set.list.size(); ++i)
        if (g_set.list[i].id == id) return int(i);
    return -1;
}

float secs(Clock::duration d) { return std::chrono::duration<float>(d).count(); }

}  // namespace

void open_set(const char* comm_id, int num) {
    if (g_loaded.load(std::memory_order_acquire) || !comm_id) return;
    std::lock_guard ll(g_load_lock);
    if (g_loaded.load(std::memory_order_acquire)) return;
    char comm[24];
    std::snprintf(comm, sizeof comm, "%.9s_%02d", comm_id, num);
    Set s;
    if (!load_trp(comm, s)) return;
    load_saved(s);
    {
        std::lock_guard lk(g_lock);
        g_set = std::move(s);
    }
    g_loaded.store(true, std::memory_order_release);
}

int unlock(int id) {
    if (!loaded()) return -1;
    std::lock_guard lk(g_lock);
    const int i = index_of(id);
    if (i < 0 || g_set.list[size_t(i)].unlocked) return -1;
    Entry& e = g_set.list[size_t(i)];
    e.unlocked = true;
    e.time = int64_t(std::time(nullptr));
    g_queue.push_back(i);
    gowc::log("[trophies] unlocked %d \"%s\"\n", id, e.name.c_str());
    // the platinum: once every trophy under it is unlocked
    int plat = -1;
    for (size_t p = 0; p < g_set.list.size(); ++p) {
        Entry& pe = g_set.list[p];
        if (pe.grade != 'P' || pe.unlocked) continue;
        int under = 0;
        bool all = true;
        for (const Entry& o : g_set.list)
            if (o.pid == pe.id && &o != &pe) {
                ++under;
                all &= o.unlocked;
            }
        if (!under || !all) continue;
        pe.unlocked = true;
        pe.time = e.time;
        g_queue.push_back(int(p));
        plat = pe.id;
        gowc::log("[trophies] unlocked %d \"%s\" (platinum)\n", pe.id, pe.name.c_str());
    }
    save_locked();
    return plat;
}

bool loaded() { return g_loaded.load(std::memory_order_acquire); }
const char* set_title() { return loaded() ? g_set.title.c_str() : ""; }
int count() { return loaded() ? int(g_set.list.size()) : 0; }
int unlocked_count() {
    if (!loaded()) return 0;
    std::lock_guard lk(g_lock);
    int n = 0;
    for (const Entry& e : g_set.list) n += e.unlocked;
    return n;
}

bool info(int index, Info& out) {
    if (!loaded() || index < 0 || index >= int(g_set.list.size())) return false;
    const Entry& e = g_set.list[size_t(index)];
    out.id = e.id;
    out.grade = e.grade;
    out.hidden = e.hidden;
    out.name = e.name.c_str();
    out.detail = e.detail.c_str();
    out.icon = e.icon.empty() ? nullptr : e.icon.data();
    out.icon_w = e.iw;
    out.icon_h = e.ih;
    std::lock_guard lk(g_lock);
    out.unlocked = e.unlocked;
    out.time = e.time;
    return true;
}

const char* grade_name(char grade) {
    switch (grade) {
    case 'P': return "Platinum";
    case 'G': return "Gold";
    case 'S': return "Silver";
    default: return "Bronze";
    }
}
ui::Rgba grade_colour(char grade) {
    switch (grade) {
    case 'P': return {0.80f, 0.88f, 1.00f, 1.0f};
    case 'G': return {1.00f, 0.80f, 0.30f, 1.0f};
    case 'S': return {0.82f, 0.84f, 0.88f, 1.0f};
    default: return {0.82f, 0.52f, 0.28f, 1.0f};
    }
}

void grade_gem(ui::Canvas& c, float cx, float cy, float r, char grade, float alpha) {
    const ui::Rgba col = grade_colour(grade);
    const int rows = int(std::ceil(r)) + 1;
    for (int pass = 0; pass < 2; ++pass) {   // a dark edge, then the gem (lighter at the top)
        const float rr = pass ? r : r + std::max(1.0f, r * 0.2f);
        for (int i = -rows - 1; i <= rows + 1; ++i) {
            const float half = rr - std::fabs(float(i));
            if (half <= 0.0f) continue;
            ui::Rgba k = pass ? col : ui::Rgba{0.07f, 0.04f, 0.02f, 1.0f};
            if (pass && i < 0) {
                const float t = 0.35f * float(-i) / rr;
                k = {k.r + (1 - k.r) * t, k.g + (1 - k.g) * t, k.b + (1 - k.b) * t, 1.0f};
            }
            k.a = alpha;
            ui::fill(c, cx - half, cy + float(i) - 0.5f, cx + half, cy + float(i) + 0.5f, k);
        }
    }
}

bool popup_tick() {
    if (!loaded()) return false;
    std::lock_guard lk(g_lock);
    const Clock::time_point now = Clock::now();
    if (g_cur >= 0 && secs(now - g_start) > kIn + kHold + kOut) {
        g_cur = -1;
        g_ended = now;
    }
    if (g_cur < 0 && !g_queue.empty() && secs(now - g_ended) >= kGap) {
        g_cur = g_queue.front();
        g_queue.pop_front();
        g_start = now;
        pc_sound::trophy_chime();   // (issue #97) the port's own chime (settings TrophySound)
    }
    if (g_cur < 0) return false;
    const float t = secs(now - g_start);
    g_alpha = t < kIn ? t / kIn : t > kIn + kHold ? std::max(0.0f, 1.0f - (t - kIn - kHold) / kOut) : 1.0f;
    const float u = std::min(1.0f, t / kIn);
    g_slide = (1.0f - u) * (1.0f - u) * (1.0f - u);
    return true;
}

void draw_popup(ui::Canvas& c) {
    int cur;
    float alpha, slide;
    {
        std::lock_guard lk(g_lock);
        cur = g_cur;
        alpha = g_alpha;
        slide = g_slide;
    }
    if (cur < 0 || !loaded()) return;
    const Entry& e = g_set.list[size_t(cur)];
    const float k = float(c.h) / 720.0f;
    char line1[48];
    std::snprintf(line1, sizeof line1, "%s trophy unlocked", grade_name(e.grade));
    // the size: the icon, then the two lines; a long name gets smaller letters
    const float icon = 62 * k, tx = 12 * k + icon + 14 * k, l1px = 14 * k;
    float npx = 21 * k;
    const float maxw = 640 * k;
    const float nw = ui::text_width(e.name.c_str(), npx);
    if (tx + nw + 22 * k > maxw) npx *= (maxw - tx - 22 * k) / nw;
    const float tw = std::max(18 * k + ui::text_width(line1, l1px), ui::text_width(e.name.c_str(), npx));
    const float W = std::max(330 * k, tx + tw + 22 * k), H = 86 * k;
    const int pad = int(std::ceil(4 * k));
    const int pw = int(std::ceil(W)) + 2 * pad, ph = int(std::ceil(H)) + 2 * pad;
    // the picture: drawn once for the trophy and the size, then laid over the game at the fade's strength
    static std::vector<uint32_t> pic;
    static int pic_for = -1, pic_w = 0, pic_h = 0;
    if (!c.sig && (pic_for != cur || pic_w != pw || pic_h != ph)) {
        pic.assign(size_t(pw) * ph, 0);
        ui::Canvas pc{pic.data(), pw, ph, pw};
        const float x0 = float(pad), y0 = float(pad);
        ui::panel(pc, x0, y0, x0 + W, y0 + H);
        const float ix = x0 + 12 * k, iy = y0 + (H - icon) * 0.5f;
        ui::fill(pc, ix - 2 * k, iy - 2 * k, ix + icon + 2 * k, iy + icon + 2 * k, grade_colour(e.grade));
        ui::fill(pc, ix - 1 * k, iy - 1 * k, ix + icon + 1 * k, iy + icon + 1 * k, ui::Rgba{0.05f, 0.03f, 0.02f, 1.0f});
        if (!e.icon.empty()) ui::image(pc, ix, iy, ix + icon, iy + icon, e.icon.data(), e.iw, e.ih, 1.0f, 0);
        grade_gem(pc, x0 + tx + 6 * k, y0 + H * 0.33f, 6 * k, e.grade);
        ui::text(pc, x0 + tx + 18 * k, y0 + H * 0.33f, line1, l1px, ui::kTitle, 0);
        ui::text(pc, x0 + tx, y0 + H * 0.66f, e.name.c_str(), npx, ui::kSelected, 0);
        pic_for = cur;
        pic_w = pw;
        pic_h = ph;
    }
    const float x = std::round(float(c.w) - 26 * k - W + slide * 60 * k) - float(pad), y = std::round(26 * k) - float(pad);
    ui::image(c, x, y, x + float(pw), y + float(ph), pic.data(), pw, ph, alpha, uint64_t(cur + 1) << 32 | uint32_t(pw) << 16 | uint32_t(ph));
}

}  // namespace gowc::platform::trophies
