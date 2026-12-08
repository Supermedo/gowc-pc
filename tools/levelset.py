"""SuperMedo GoW Collection decomp: drafts a level-set class manager (the 0x4d17c8 template) from its
constructor, for src/gow1/engine/level_sets.cpp.

usage: levelset.py <class-index> <ctor-addr> <name>
Prints the C++ (externs, the default level's table and maker, the set's table, the constructor). Lines of
the constructor past the template are printed as // ?? comments to translate by hand.
"""
import os
import re
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ps3elf import Elf  # noqa: E402

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
GC = os.path.join(ROOT, 'work', 'gow1', 'ghidra_c')
TOC = 0x502968
e = Elf(os.path.join(ROOT, 'work', 'bin', 'GOW1.elf'))

KNOWN = {
    0x35086c: 'level_base_register', 0x351ef8: 'level_base_update_all', 0x350740: 'obj_class_shutdown',
    0x34ff58: 'obj_class_create', 0x35004c: 'obj_class_activate', 0x34fc88: 'obj_class_update',
    0x3509c0: 'obj_class_deactivate', 0x350208: 'obj_class_destroy', 0x3502a0: 'obj_class_slot_2c',
    0x3506fc: 'obj_class_pause_all', 0x35082c: 'obj_class_resume_all', 0x34fc94: 'obj_class_slot_3c',
    0x34fc98: 'obj_class_slot_40', 0x34fc9c: 'obj_class_slot_44', 0x34fca4: 'obj_class_slot_48',
    0x3502a4: 'obj_class_slot_50', 0x35097c: 'level_base_find_existing', 0x3501e8: 'obj_class_alloc',
    0x35029c: 'obj_class_free', 0x3503b4: 'reinterpret_cast<void (*)(ObjClass*, ObjHdr*)>(level_base_make_def)', 0x3502c0: 'obj_class_slot_28', 0x34fc8c: 'obj_class_slot_38',
    0x35051c: 'level_base_slot_38', 0x351a28: 'level_base_construct_obj',
    0x3512c0: 'reinterpret_cast<bool (*)(ObjClass*)>(level_base_can_free)', 0x35166c: 'level_base_can_deactivate',
    0x351570: 'level_base_can_activate',
}
C, H, D = 'gowc::engine::ObjClass*', 'gowc::engine::ObjHdr*', 'const gowc::engine::ObjDef*'
SIG = {0: f'void %s({C})', 1: f'void %s({C})', 2: f'void %s({C})', 3: f'void %s({C})', 4: f'void %s({C})',
       5: f'{H} %s({C}, {D})', 6: f'bool %s({C}, {H})', 7: f'void %s({C}, {H})', 8: f'bool %s({C}, {H})',
       9: f'void %s({C}, {H})', 10: f'void %s({C}, {H})', 11: f'void %s({C})', 12: f'void %s({C})',
       13: f'void %s({C})', 14: f'gowc::u32 %s({C})', 15: f'void %s({C})', 16: f'void %s({C}, {H})',
       17: f'gowc::u32 %s({C})', 18: f'gowc::u32 %s({C})', 19: f'{H} %s({C}, {D})',
       20: f'void* %s({C}, {H})', 21: f'void %s({C}, {H})', 22: f'bool %s({C}, {H}, {D})',
       23: f'bool %s({C})', 24: f'bool %s({C}, {H})', 25: f'bool %s({C}, {H})', 26: f'{H} %s({C}, {D})'}


def toc(off):
    return e.u32(TOC - off)


def vt_slots(vt, n=27):
    out = []
    for i in range(n):
        w = e.u32(vt + 4 * i)
        out.append(e.u32(w) if w else 0)
    return out


def ghidra(addr):
    with open(os.path.join(GC, '%08x.c' % addr), encoding='utf-8', errors='replace') as f:
        return f.read()


def toc_refs(src):
    # ppuVarN[-0xNNN] (TOC entry index) or *(iVar + -0xNNNN) (byte offset)
    out = []
    for m in re.finditer(r'\[-0x([0-9a-f]+)\]|\+ -0x([0-9a-f]+)\)', src):
        if m.group(1):
            out.append(toc(4 * int(m.group(1), 16)))
        else:
            out.append(toc(int(m.group(2), 16)))
    return out


RET = {'void': '', 'bool': ' return %s;', 'gowc::u32': ' return %s;', 'void*': ' return nullptr;',
       'gowc::engine::ObjHdr*': ' return nullptr;'}


def trivial(addr):
    """'' / '0' / '1' when the function only returns (that value), else None"""
    try:
        body = [l.strip() for l in ghidra(addr).splitlines() if l.strip() and not l.startswith('//')]
    except OSError:
        return None
    inner = body[2:-1] if len(body) >= 3 else []
    if inner == ['return;']:
        return ''
    if len(inner) == 1:
        m = re.fullmatch(r'return (0|1|0x0|0x1);', inner[0])
        if m:
            return str(int(m.group(1), 0))
    return None


def define_trivial(i, a, val):
    ret, rest = SIG[i].split(' %s', 1)
    ret = ret.replace('gowc::engine::', '')
    rest = rest.replace('gowc::engine::', '')
    n = 'slot_%08x' % a
    params = ', '.join(p.strip() for p in rest.strip('()').split(','))
    if ret == 'bool':
        body = ' return %s; ' % ('true' if val == '1' else 'false')
    elif ret == 'void':
        body = ''
    elif ret in ('void*', 'ObjHdr*'):
        body = ' return nullptr; '
    else:
        body = ' return %s; ' % (val or '0')
    return n, '// @gow1 %08x\n%s %s(%s) {%s}' % (a, ret, n, params, body)


def main():
    cls, name = int(sys.argv[1], 0), sys.argv[3]
    if sys.argv[2].startswith('vt='):   # an inlined constructor (a case of 0x1bbf84): table, child slot
        final = int(sys.argv[2][3:], 16)
        child = sys.argv[4] if len(sys.argv) > 4 and sys.argv[4] != '-' else None
        ctor, extra = None, []
    else:
        ctor = int(sys.argv[2], 16)
        src = ghidra(ctor)
        refs = toc_refs(src)
        final = refs[-1] if refs else None
        # the vt after 0x4d17c8 in the source order
        vts = [r for r in refs if 0x4d0000 <= r < 0x4e0000]
        own = [v for v in vts if v not in (0x4d1770, 0x4d1830, 0x4d17c8, 0x4d5480)]
        if len(own) == 1:
            final = own[0]
        elif 0x4d17c8 in vts and vts.index(0x4d17c8) + 1 < len(vts):
            final = vts[vts.index(0x4d17c8) + 1]
        slot_m = re.search(r'fn_0015d558\((0x[0-9a-f]+|\d+)\)', src)
        child = slot_m.group(1) if slot_m else None
        tail = src[src.index('fn_0015d558'):] if 'fn_0015d558' in src else ''
        extra = [l.strip() for l in tail.split('\n')[1:] if l.strip() not in ('', 'return;', '}')]

    sv = vt_slots(final)
    ext = []
    upd = 'world_update_all' if sv[3] in (0x350158, 0x39124c, 0x390f80) else 'fn_%08x' % sv[3]
    if upd.startswith('fn_'):
        ext.append(SIG[3] % upd + ';')
    mk = sv[22]
    msrc = ghidra(mk)
    mrefs = [r for r in toc_refs(msrc) if 0x4d0000 <= r < 0x4e0000]
    if not mrefs:   # the level built by a constructor call (0x3c bytes, a definition on the stack)
        for c in re.findall(r'fn_([0-9a-f]{8})\(', msrc):
            if c not in ('0016d964', '0016dfe4'):
                mrefs = [int(x, 16) for x in re.findall(r'PTR_PTR_fn_([0-9a-f]{8})', ghidra(int(c, 16)))]
    lvl_vt = mrefs[-1]
    const_id = re.search(r'puVar\d+\[1\] = (0x[0-9a-f]+);', msrc)
    idexpr = const_id.group(1) if const_id else '(type << 16) | type | 0x40000000'
    lv = vt_slots(lvl_vt)
    names = []
    defs = []
    for i, a in enumerate(lv):
        if i in (0, 1):
            names.append('level_base_dtor' if i == 0 else 'level_base_destroy_self')
            continue
        if a in KNOWN:
            names.append(KNOWN[a])
        elif trivial(a) is not None:
            n, d = define_trivial(i, a, trivial(a))
            names.append(n)
            defs.append(d)
        else:
            n = 'fn_%08x' % a
            names.append(n)
            ext.append(SIG[i] % n + ';')
    o = []
    o.append('// ==== class %d, %s (0x%x over 0x4d17c8)' % (cls, name, final))
    o.append('extern "C" {')
    o += sorted(set(ext))
    o.append('}')
    o.append('namespace gowc::engine {')
    o += defs
    o.append('const ObjClassVt g_%s_level_vt = {   // @gow1 %08x' % (name, lvl_vt))
    o.append('    ' + ', '.join(names) + ',')
    o.append('};')
    o.append('// @gow1 %08x  @gow1 %08x  @gow1 %08x (the destructors are the level base\'s)' % (lv[0], lv[1], mk))
    o.append('ObjClass* %s_make_default(ObjClass* c) {' % name)
    if 'type' in idexpr:
        o.append('    const u32 type = obj_type(c->hdr.id);')
    o.append('    return make_default_level(c, %s, &g_%s_level_vt);' % (idexpr, name))
    o.append('}')
    o.append('// @gow1 %08x  @gow1 %08x (the class set\'s)' % (sv[0], sv[1]))
    o.append('void %s_set_destroy_self(ObjClass* c) {' % name)
    o.append('    set_dtor(c);')
    o.append('    mem::free_checked(c);')
    o.append('}')
    o.append('const ObjClassVt g_%s_set_vt = GOWC_LEVEL_SET_VT(set_dtor, %s_set_destroy_self, %s, %s_make_default);   // @gow1 %08x'
             % (name, name, upd, name, final))
    if ctor:
        o.append('// @gow1 %08x  (class %d in 0x1bbf84)' % (ctor, cls))
        o.append('void %s_set_construct(void* obj, const ObjDef* def) {' % name)
        o.append('    auto* w = static_cast<LevelSet*>(obj);')
    else:
        o.append('// (class %d, inlined in 0x1bbf84)' % cls)
        o.append('ObjHdr* %s_set_alloc(const ObjDef* def) {' % name)
        o.append('    auto* w = static_cast<LevelSet*>(mem::alloc(sizeof(LevelSet)));')
    o.append('    level_set_construct(w, def, &g_%s_set_vt);' % name)
    if child:
        o.append('    child_slot_assign(%s);' % child)
    for l in extra:
        o.append('    // ?? ' + l)
    if not ctor:
        o.append('    return &w->hdr;')
    o.append('}')
    o.append('}  // namespace gowc::engine')
    print('\n'.join(o))


main()
