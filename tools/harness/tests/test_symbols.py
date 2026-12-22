"""Unit tests for tools/harness/gowc_harness/symbols.py."""
from __future__ import annotations

import io
import json
import os
import random
import shutil
import struct
import subprocess
import sys
import tempfile
import time
import unittest
from contextlib import redirect_stdout
from typing import Dict, List, Optional, Sequence, Tuple

# Ensure tools/harness is importable regardless of cwd
_TESTS_DIR = os.path.dirname(os.path.abspath(__file__))
_HARNESS_DIR = os.path.dirname(_TESTS_DIR)
_REPO_ROOT = os.path.dirname(os.path.dirname(_HARNESS_DIR))
if _HARNESS_DIR not in sys.path:
    sys.path.insert(0, _HARNESS_DIR)

from gowc_harness import symbols  # noqa: E402


# a real gow1.exe to check the parser against (read only): $GOWC_TEST_GOW1_EXE, else the installed copy
REAL_GOW1_EXE = os.environ.get("GOWC_TEST_GOW1_EXE") or os.path.expanduser("~/.local/share/gowc-pc/game/gow1.exe")
SRC_ROOT = os.path.join(_REPO_ROOT, "src")


# ---------------------------------------------------------------------------
# Synthetic PE builder helper
# ---------------------------------------------------------------------------

def _build_synthetic_pe(
    *,
    pe32_plus: bool = True,
    image_base: int = 0x10000000,
    size_of_image: int = 0x10000,
    sections: Sequence[Tuple[str, int, int, int]] = (
        (".text", 0x1000, 0x1000, 0x1000),
        (".rdata", 0x2000, 0x800, 0x800),
        (".data", 0x3000, 0x2000, 0x1000),
    ),
    # Each raw symbol: (name_or_bytes, value, sec_num, sym_type, storage_class, aux_records_list)
    raw_symbols: Sequence[Tuple[str, int, int, int, int, Sequence[bytes]]] = (),
) -> bytes:
    """Build a minimal valid PE32 or PE32+ executable with COFF symbol & string tables."""
    # Build COFF string table (starts with 4-byte total size placeholder)
    str_chunks: List[bytes] = []
    str_offset = 4
    str_offsets: Dict[str, int] = {}

    def intern(s: str) -> int:
        nonlocal str_offset
        if s not in str_offsets:
            encoded = s.encode("utf-8") + b"\x00"
            str_offsets[s] = str_offset
            str_chunks.append(encoded)
            str_offset += len(encoded)
        return str_offsets[s]

    # Prepare section headers (long names > 8 bytes use /<offset> in COFF string table)
    sec_hdrs = bytearray()
    for name, vaddr, vsize, rsize in sections:
        nb = name.encode("utf-8")
        if len(nb) <= 8:
            raw_name = nb.ljust(8, b"\x00")
        else:
            off = intern(name)
            raw_name = f"/{off}".encode("ascii").ljust(8, b"\x00")
        sec_hdrs += struct.pack(
            "<8sIIIIIIHHI",
            raw_name,
            vsize,
            vaddr,
            rsize,
            0,  # PointerToRawData
            0,  # PointerToRelocations
            0,  # PointerToLinenumbers
            0,  # NumberOfRelocations
            0,  # NumberOfLinenumbers
            0x60000020 if name == ".text" else 0xC0000040,
        )

    # Prepare COFF symbol table
    sym_table = bytearray()
    total_sym_records = 0
    for name, value, sec_num, sym_type, storage_class, aux_records in raw_symbols:
        nb = name.encode("utf-8")
        if len(nb) <= 8:
            raw_name = nb.ljust(8, b"\x00")
        else:
            off = intern(name)
            raw_name = struct.pack("<II", 0, off)
        num_aux = len(aux_records)
        sym_table += raw_name
        sym_table += struct.pack("<IhHBB", value, sec_num, sym_type, storage_class, num_aux)
        total_sym_records += 1
        for aux in aux_records:
            assert len(aux) == 18
            sym_table += aux
            total_sym_records += 1

    str_table = struct.pack("<I", str_offset) + b"".join(str_chunks)

    # DOS header (64 bytes), PE header at 0x40
    pe_off = 0x40
    dos_hdr = bytearray(pe_off)
    dos_hdr[0:2] = b"MZ"
    struct.pack_into("<I", dos_hdr, 0x3C, pe_off)

    # Optional header
    if pe32_plus:
        opt_size = 240
        opt_hdr = bytearray(opt_size)
        struct.pack_into("<H", opt_hdr, 0, 0x20B)
        struct.pack_into("<Q", opt_hdr, 24, image_base)
        struct.pack_into("<I", opt_hdr, 56, size_of_image)
        machine = 0x8664
    else:
        opt_size = 224
        opt_hdr = bytearray(opt_size)
        struct.pack_into("<H", opt_hdr, 0, 0x10B)
        struct.pack_into("<I", opt_hdr, 28, image_base)
        struct.pack_into("<I", opt_hdr, 56, size_of_image)
        machine = 0x014C

    sym_table_off = pe_off + 24 + opt_size + len(sec_hdrs)
    coff_hdr = struct.pack(
        "<HHIIIHH",
        machine,
        len(sections),
        0,
        sym_table_off if total_sym_records else 0,
        total_sym_records,
        opt_size,
        0x0002,  # IMAGE_FILE_EXECUTABLE_IMAGE
    )

    return bytes(dos_hdr) + b"PE\x00\x00" + coff_hdr + bytes(opt_hdr) + bytes(sec_hdrs) + bytes(sym_table) + str_table


# ---------------------------------------------------------------------------
# 1. Synthetic PE tests
# ---------------------------------------------------------------------------

class TestSyntheticPE(unittest.TestCase):
    def _write_temp(self, data: bytes) -> str:
        fd, path = tempfile.mkstemp(suffix=".exe")
        os.close(fd)
        with open(path, "wb") as fp:
            fp.write(data)
        self.addCleanup(lambda p=path: os.path.exists(p) and os.unlink(p))
        return path

    def test_pe32plus_symbols_lookup_find_nearest(self) -> None:
        aux_zero = b"\x00" * 18
        aux_file = b"main.cpp".ljust(18, b"\x00")
        pe_bytes = _build_synthetic_pe(
            pe32_plus=True,
            image_base=0x10000000,
            size_of_image=0x10000,
            sections=(
                (".text", 0x1000, 0x1000, 0x1000),
                (".data", 0x3000, 0x2000, 0x1000),
                (".long_section_name", 0x5000, 0x400, 0x400),
            ),
            raw_symbols=(
                # Should be skipped: file symbol with 2 aux records
                (".file", 0, -2, 0, 103, [aux_file, aux_zero]),
                # Should be skipped: section symbol with 1 aux record
                (".text", 0, 1, 0, 3, [aux_zero]),
                # Should be skipped: undefined symbol
                ("undef_ext", 0, 0, 0x20, 2, []),
                # Should be skipped: debug symbol
                ("dbg_sym", 0x12, -2, 0, 2, []),
                # Absolute symbol: kept with address == value, not in nearest()
                ("__abs_flag", 0x100, -1, 0, 2, []),
                # Short-name function in .text
                ("foo", 0x20, 1, 0x20, 2, []),
                # Long string-table mangled function in .text
                ("_ZN4gowc6engine14classes_updateEv", 0x100, 1, 0x20, 2, []),
                # Two distinct functions sharing the same last component ("dup_fn")
                ("_ZN4gowc3foo6dup_fnEv", 0x200, 1, 0x20, 2, []),
                ("_ZN4gowc3bar6dup_fnEv", 0x280, 1, 0x20, 2, []),
                # Short-name global in .data
                ("g_count", 0x40, 2, 0, 2, []),
                # Long-name global in .data
                ("g_0053aaa4", 0x120, 2, 0, 2, []),
                # Symbol inside long-named section
                ("g_extra", 0x10, 3, 0, 3, []),
            ),
        )
        path = self._write_temp(pe_bytes)

        for use_ext in (False, True):
            with self.subTest(use_external_demangler=use_ext):
                tbl = symbols.load(path, use_external_demangler=use_ext)
                self.assertEqual(tbl.image_base, 0x10000000)
                self.assertEqual(tbl.size_of_image, 0x10000)
                self.assertEqual(len(tbl.sections), 3)
                self.assertEqual(tbl.sections[2].name, ".long_section_name")

                syms = tbl.symbols()
                sym_by_raw = {s.name: s for s in syms}
                # Skipped symbols must not appear
                self.assertNotIn(".file", sym_by_raw)
                self.assertNotIn(".text", sym_by_raw)
                self.assertNotIn("undef_ext", sym_by_raw)
                self.assertNotIn("dbg_sym", sym_by_raw)
                self.assertEqual(len(syms), 8)

                # Check addresses & metadata
                self.assertEqual(sym_by_raw["__abs_flag"].address, 0x100)
                self.assertEqual(sym_by_raw["__abs_flag"].section, "ABS")
                self.assertEqual(sym_by_raw["foo"].address, 0x10001020)
                self.assertTrue(sym_by_raw["foo"].is_function)
                self.assertEqual(sym_by_raw["foo"].storage_class, 2)
                self.assertEqual(sym_by_raw["g_count"].address, 0x10003040)
                self.assertFalse(sym_by_raw["g_count"].is_function)
                self.assertEqual(sym_by_raw["g_extra"].address, 0x10005010)
                self.assertEqual(sym_by_raw["g_extra"].section, ".long_section_name")
                self.assertEqual(sym_by_raw["g_extra"].storage_class, 3)

                # lookup(): exact raw, exact demangled, unique last component, ambiguous, missing
                self.assertEqual(tbl.lookup("_ZN4gowc6engine14classes_updateEv"), 0x10001100)
                self.assertEqual(tbl.lookup("gowc::engine::classes_update"), 0x10001100)
                self.assertEqual(tbl.lookup("gowc::engine::classes_update()"), 0x10001100)
                self.assertEqual(tbl.lookup("classes_update"), 0x10001100)
                self.assertEqual(tbl.lookup("g_0053aaa4"), 0x10003120)
                self.assertEqual(tbl.lookup("gowc::foo::dup_fn"), 0x10001200)
                self.assertEqual(tbl.lookup("gowc::bar::dup_fn"), 0x10001280)
                self.assertIsNone(tbl.lookup("dup_fn"))  # ambiguous last component
                self.assertIsNone(tbl.lookup("does_not_exist"))

                # find(): case-insensitive, sorted by demangled name, respects limit
                found = tbl.find("DUP_FN")
                self.assertEqual(
                    found,
                    [("gowc::bar::dup_fn", 0x10001280), ("gowc::foo::dup_fn", 0x10001200)],
                )
                self.assertEqual(tbl.find("dup_fn", limit=1), [("gowc::bar::dup_fn", 0x10001280)])

                # nearest(): exact, positive offset, module-relative offset, section boundaries
                self.assertEqual(tbl.nearest(0x10001100), ("gowc::engine::classes_update", 0))
                self.assertEqual(tbl.nearest(0x10001135), ("gowc::engine::classes_update", 0x35))
                self.assertEqual(tbl.nearest(0x1135), ("gowc::engine::classes_update", 0x35))
                # Before first symbol in .text -> None
                self.assertIsNone(tbl.nearest(0x10001010))
                # Before first symbol in .data -> None (must not cross from .text)
                self.assertIsNone(tbl.nearest(0x10003010))
                self.assertEqual(tbl.nearest(0x10003044), ("g_count", 4))
                # Outside all sections (including ABS value 0x100) -> None
                self.assertIsNone(tbl.nearest(0x100))
                self.assertIsNone(tbl.nearest(0x20000000))
                self.assertIsNone(tbl.nearest(-1))

    def test_pe32_32bit_parsing(self) -> None:
        pe_bytes = _build_synthetic_pe(
            pe32_plus=False,
            image_base=0x00400000,
            size_of_image=0x8000,
            sections=(
                (".text", 0x1000, 0x1000, 0x1000),
                (".data", 0x2000, 0x1000, 0x1000),
            ),
            raw_symbols=(
                ("_Z3bari", 0x50, 1, 0x20, 2, []),
                ("g_val", 0x10, 2, 0, 2, []),
            ),
        )
        path = self._write_temp(pe_bytes)
        tbl = symbols.load(path, use_external_demangler=False)
        self.assertEqual(tbl.image_base, 0x00400000)
        self.assertEqual(tbl.lookup("bar"), 0x00401050)
        self.assertEqual(tbl.lookup("g_val"), 0x00402010)
        self.assertEqual(tbl.nearest(0x1060), ("bar", 0x10))

    def test_cli_json_output(self) -> None:
        pe_bytes = _build_synthetic_pe(
            raw_symbols=(
                ("_ZN4gowc6engine14classes_updateEv", 0x100, 1, 0x20, 2, []),
                ("g_0053aaa4", 0x40, 3, 0, 2, []),
            )
        )
        path = self._write_temp(pe_bytes)

        buf = io.StringIO()
        with redirect_stdout(buf):
            rc = symbols.main([path, "classes_update"])
        self.assertEqual(rc, 0)
        self.assertEqual(json.loads(buf.getvalue())["address"], "0x10001100")

        buf = io.StringIO()
        with redirect_stdout(buf):
            rc = symbols.main([path, "--addr", "gow1.exe+0x1120"])
        self.assertEqual(rc, 0)
        payload = json.loads(buf.getvalue())
        self.assertEqual(payload["symbol"], "gowc::engine::classes_update")
        self.assertEqual(payload["offset"], 0x20)

        buf = io.StringIO()
        with redirect_stdout(buf):
            rc = symbols.main([path, "--find", "classes"])
        self.assertEqual(rc, 0)
        self.assertEqual(json.loads(buf.getvalue())["count"], 1)

        # Finding #22: numeric base+offset must add both instead of discarding base.
        buf = io.StringIO()
        with redirect_stdout(buf):
            rc = symbols.main([path, "--addr", "0x10001100+0x20"])
        self.assertEqual(rc, 0)
        payload2 = json.loads(buf.getvalue())
        self.assertEqual(payload2["symbol"], "gowc::engine::classes_update")
        self.assertEqual(payload2["offset"], 0x20)

    def test_parse_and_resolve_address_spec(self) -> None:
        # Numeric forms
        self.assertEqual(symbols.parse_address_spec(0x10A4F000), (0x10A4F000, 0))
        self.assertEqual(symbols.parse_address_spec("0x10a4f000"), (0x10A4F000, 0))
        self.assertEqual(symbols.parse_address_spec("1234"), (1234, 0))
        self.assertEqual(symbols.parse_address_spec("0x10a4f000+0x10"), (0x10A4F000, 0x10))
        self.assertEqual(symbols.parse_address_spec("0x10a4f000 - 4"), (0x10A4F000, -4))

        # Symbolic forms
        self.assertEqual(symbols.parse_address_spec("g_0053aaa4"), ("g_0053aaa4", 0))
        self.assertEqual(symbols.parse_address_spec("g_0053aaa4+0x5c"), ("g_0053aaa4", 0x5C))
        self.assertEqual(symbols.parse_address_spec("symbol-4"), ("symbol", -4))
        self.assertEqual(symbols.parse_address_spec("ns::symbol+8"), ("ns::symbol", 8))
        self.assertEqual(symbols.parse_address_spec("$base+0x10"), ("$base", 0x10))

        # Malformed or negative specs raise ValueError
        for bad in (True, False, -1, "", "   ", "-4", "-0x10", "0x10-0x20", "0xZZZ", "123abc", None):
            with self.subTest(bad=bad):
                with self.assertRaises(ValueError):
                    symbols.parse_address_spec(bad)  # type: ignore[arg-type]

        # resolve_address lazily invokes get_table only for symbolic specs
        table_calls = 0

        class _StubTable:
            def lookup(self, name: str) -> Optional[int]:
                return {
                    "g_0053aaa4": 0x106B03C0,
                    "ns::symbol": 0x10001000,
                    "low_sym": 0x10,
                }.get(name)

        def _get_table() -> _StubTable:
            nonlocal table_calls
            table_calls += 1
            return _StubTable()

        self.assertEqual(symbols.resolve_address(0x10A4F000, _get_table), 0x10A4F000)
        self.assertEqual(symbols.resolve_address("0x10a4f000+0x10", _get_table), 0x10A4F010)
        self.assertEqual(symbols.resolve_address("1234", _get_table), 1234)
        self.assertEqual(table_calls, 0)

        self.assertEqual(symbols.resolve_address("g_0053aaa4", _get_table), 0x106B03C0)
        self.assertEqual(symbols.resolve_address("g_0053aaa4+0x5c", _get_table), 0x106B041C)
        self.assertEqual(symbols.resolve_address("ns::symbol+8", _get_table), 0x10001008)
        self.assertEqual(symbols.resolve_address("ns::symbol-4", _get_table), 0x10000FFC)
        self.assertEqual(table_calls, 4)

        with self.assertRaises(LookupError) as ctx:
            symbols.resolve_address("no_such_sym+0x10", _get_table)
        self.assertEqual(str(ctx.exception), "unknown symbol: no_such_sym")

        # Unicode superscript '²' must not crash with uncaught int() error
        with self.assertRaises(LookupError) as ctx_uni:
            symbols.resolve_address("²", _get_table)
        self.assertEqual(str(ctx_uni.exception), "unknown symbol: ²")

        # Negative resolved symbol+offset raises ValueError
        with self.assertRaises(ValueError):
            symbols.resolve_address("low_sym-0x20", _get_table)

    def test_parse_addr_arg_numeric_base_plus_offset(self) -> None:
        self.assertEqual(symbols._parse_addr_arg("0x10100000+0x40"), 0x10100040)
        self.assertEqual(symbols._parse_addr_arg("0x10100000-0x40"), 0x100FFFC0)
        self.assertEqual(symbols._parse_addr_arg("gow1.exe+0x40"), 0x40)
        self.assertEqual(symbols._parse_addr_arg("0x10001120"), 0x10001120)
        with self.assertRaises(ValueError):
            symbols._parse_addr_arg("0x10-0x20")


# ---------------------------------------------------------------------------
# 2. Demangler cases (40 real mangled names from gow1.exe)
# ---------------------------------------------------------------------------

REAL_DEMANGLE_CASES: List[Tuple[str, str]] = [
    ("_ZN4gowc6engine14classes_updateEv", "gowc::engine::classes_update"),
    ("_ZN4gowc3mem9heap_pushEPNS0_4HeapE", "gowc::mem::heap_push"),
    ("_ZN4gowc3mem7g_heapsE", "gowc::mem::g_heaps"),
    ("_ZN4gowc6engine12_GLOBAL__N_19pose_bufsEPhj", "gowc::engine::(anonymous namespace)::pose_bufs"),
    (
        "_ZN4gowc6engine12_GLOBAL__N_112_GLOBAL__N_111blend_firstEPhjPNS_2beIiEEPKNS4_ItEE",
        "gowc::engine::(anonymous namespace)::(anonymous namespace)::blend_first",
    ),
    (
        "_ZN12_GLOBAL__N_120obj_class_alloc_noneEPN4gowc6engine8ObjClassEPNS1_6ObjHdrE",
        "(anonymous namespace)::obj_class_alloc_none",
    ),
    (
        "_ZZN4gowc6engine20level_listeners_callEPNS0_8ObjClassEPvE2ll",
        "gowc::engine::level_listeners_call::ll",
    ),
    (
        "_ZZN4gowc6engine12_GLOBAL__N_19pose_bufsEPhjE4ones",
        "gowc::engine::(anonymous namespace)::pose_bufs::ones",
    ),
    ("_ZZ14cellPadGetDataE11script_only", "cellPadGetData::script_only"),
    ("_ZZ4mainE4argv", "main::argv"),
    (
        "_ZZZN4gowc4game12trigger_fireEPNS0_14LevelScriptObjEPNS0_12ScriptEntityEENK3$_0clEiE3buf",
        "gowc::game::trigger_fire::$_0::operator()::buf",
    ),
    (
        "_ZGVZN4gowc6engine20level_listeners_callEPNS0_8ObjClassEPvE2ll",
        "guard variable for gowc::engine::level_listeners_call::ll",
    ),
    (
        "_ZGVZN4gowc6engine12_GLOBAL__N_19pose_bufsEPhjE6filled",
        "guard variable for gowc::engine::(anonymous namespace)::pose_bufs::filled",
    ),
    ("_ZN4gowc6assets14DirectoryEntryC1ERKS1_", "gowc::assets::DirectoryEntry::DirectoryEntry"),
    ("_ZNSt12length_errorC2B9nqe220108EPKc", "std::length_error::length_error[abi:nqe220108]"),
    ("_ZNSt12length_errorD0Ev", "std::length_error::~length_error"),
    ("_ZN4gowc6assets14DirectoryEntryD1Ev", "gowc::assets::DirectoryEntry::~DirectoryEntry"),
    ("_ZN4gowc6ps3std12basic_stringIcED2Ev", "gowc::ps3std::basic_string<char>::~basic_string"),
    (
        "_ZNK4gowc6assets13AssetNameLessclERKNS_4game9StdStringES5_",
        "gowc::assets::AssetNameLess::operator()",
    ),
    ("_Znwy", "operator new"),
    ("_Znay", "operator new[]"),
    ("_ZdlPv", "operator delete"),
    ("_ZdaPv", "operator delete[]"),
    (
        "_ZN4gowc6assets12_GLOBAL__N_110BaseHandleaSERKS2_",
        "gowc::assets::(anonymous namespace)::BaseHandle::operator=",
    ),
    ("_ZTVSt12length_error", "vtable for std::length_error"),
    ("_ZTVN10__cxxabiv120__si_class_type_infoE", "vtable for __cxxabiv1::__si_class_type_info"),
    ("_ZTISt9exception", "typeinfo for std::exception"),
    ("_ZTSSt12length_error", "typeinfo name for std::length_error"),
    (
        "_ZTTNSt3__114basic_ifstreamIcNS_11char_traitsIcEEEE",
        "VTT for std::__1::basic_ifstream<char, std::__1::char_traits<char>>",
    ),
    (
        "_ZTCNSt3__114basic_ifstreamIcNS_11char_traitsIcEEEE0_NS_13basic_istreamIcS2_EE",
        "construction vtable for std::__1::basic_istream<char, std::__1::char_traits<char>>"
        "-in-std::__1::basic_ifstream<char, std::__1::char_traits<char>>",
    ),
    (
        "_ZThn16_NSt3__113basic_fstreamIcNS_11char_traitsIcEEED1Ev",
        "non-virtual thunk to std::__1::basic_fstream<char, std::__1::char_traits<char>>::~basic_fstream",
    ),
    (
        "_ZTv0_n24_NSt3__114basic_ifstreamIcNS_11char_traitsIcEEED1Ev",
        "virtual thunk to std::__1::basic_ifstream<char, std::__1::char_traits<char>>::~basic_ifstream",
    ),
    ("_ZNK4gowc6ps3std12basic_stringIcE4findERKS2_j", "gowc::ps3std::basic_string<char>::find"),
    (
        "_ZNK4gowc6ps3std4TreeINS_6assets14AssetNameEntryENS2_14AssetNameKeyOfENS2_13AssetNameLessEE4findERKNS_4game9StdStringE",
        "gowc::ps3std::Tree<gowc::assets::AssetNameEntry, gowc::assets::AssetNameKeyOf, gowc::assets::AssetNameLess>::find",
    ),
    (
        "_ZNSt3__112__hash_tableINS_17__hash_value_typeIjiEENS_22__unordered_map_hasherIjNS_4pairIKjiEENS_4hashIjEENS_8equal_toIjEEEENS_21__unordered_map_equalIjS6_SA_S8_EENS_9allocatorIS6_EEE11__do_rehashILb1EEEvy",
        "std::__1::__hash_table<std::__1::__hash_value_type<unsigned int, int>, "
        "std::__1::__unordered_map_hasher<unsigned int, std::__1::pair<unsigned int const, int>, "
        "std::__1::hash<unsigned int>, std::__1::equal_to<unsigned int>>, "
        "std::__1::__unordered_map_equal<unsigned int, std::__1::pair<unsigned int const, int>, "
        "std::__1::equal_to<unsigned int>, std::__1::hash<unsigned int>>, "
        "std::__1::allocator<std::__1::pair<unsigned int const, int>>>::__do_rehash<true>",
    ),
    ("_ZSt9terminatev", "std::terminate"),
    ("_ZL21ffxApiGetResourceDX12P14ID3D12Resourcejj", "ffxApiGetResourceDX12"),
    ("_ZN4gowc6assetsL16k_def_multi_collE.rel", "gowc::assets::k_def_multi_coll.rel"),
    ("_ZN4gowc6engine12_GLOBAL__N_16g_coinE.0", "gowc::engine::(anonymous namespace)::g_coin.0"),
    ("_Z25cellGcmSetDrawInlineArrayPN4gowc3ps318CellGcmContextDataEhjPKv", "cellGcmSetDrawInlineArray"),
]


class TestDemangler(unittest.TestCase):
    def test_pure_python_demangler_cases(self) -> None:
        self.assertGreaterEqual(len(REAL_DEMANGLE_CASES), 30)
        for mangled, expected in REAL_DEMANGLE_CASES:
            with self.subTest(mangled=mangled):
                self.assertEqual(symbols.demangle_itanium(mangled), expected)

    def test_batch_pure_python_and_external_paths(self) -> None:
        mangled_list = [m for m, _ in REAL_DEMANGLE_CASES]
        expected_list = [e for _, e in REAL_DEMANGLE_CASES]

        # Pure-Python batch path
        py_out = symbols.demangle_batch(mangled_list, use_external=False)
        self.assertEqual(py_out, expected_list)

        # External cxxfilt batch path (or fallback if no cxxfilt on PATH)
        ext_out = symbols.demangle_batch(mangled_list, use_external=True)
        self.assertEqual(ext_out, expected_list)

    def test_demangler_never_raises_on_malformed_inputs(self) -> None:
        bad_inputs = [
            "",
            "plain_c_symbol",
            "_Z",
            "__Z",
            "_ZN",
            "_ZN9999999abc",
            "_ZNS9999999_",
            "_ZN4gowc" + "I" * 100,
            "_Z" + "P" * 200 + "i",
            "_ZZ",
            "_ZTC",
            "_ZTh",
            "_ZTv",
            "_ZN4gowc6engineE",
            "_Z0",
            "_ZN-1fooE",
            "__Z3fooi",  # double underscore prefix (valid PE32 Itanium)
        ]
        for s in bad_inputs:
            res = symbols.demangle_itanium(s)
            self.assertIsInstance(res, str)
        self.assertEqual(symbols.demangle_itanium("__Z3fooi"), "foo")
        self.assertEqual(symbols.demangle_itanium("plain_c_symbol"), "plain_c_symbol")


# ---------------------------------------------------------------------------
# 3. Real gow1.exe tests
# ---------------------------------------------------------------------------

def _parse_nm_output(text: str) -> Dict[str, List[int]]:
    out: Dict[str, List[int]] = {}
    for line in text.splitlines():
        parts = line.strip().split(None, 2)
        if len(parts) == 3:
            try:
                addr = int(parts[0], 16)
            except ValueError:
                continue
            out.setdefault(parts[2], []).append(addr)
    return out


@unittest.skipUnless(os.path.isfile(REAL_GOW1_EXE), f"{REAL_GOW1_EXE} not present")
class TestRealExe(unittest.TestCase):
    @classmethod
    def setUpClass(cls) -> None:
        t0 = time.perf_counter()
        cls.table = symbols.load(REAL_GOW1_EXE, use_external_demangler=True)
        cls.load_seconds = time.perf_counter() - t0
        cls.table_py = symbols.load(REAL_GOW1_EXE, use_external_demangler=False)

    def test_basic_header_and_count(self) -> None:
        self.assertEqual(self.table.image_base, 0x10000000)
        self.assertGreater(len(self.table), 20000)
        self.assertLess(self.load_seconds, 1.0)

    def test_known_global_and_function_in_sections(self) -> None:
        sec_ranges = {
            s.name: (self.table.image_base + s.virtual_address, self.table.image_base + s.virtual_address + s.span)
            for s in self.table.sections
        }
        for tbl in (self.table, self.table_py):
            g_addr = tbl.lookup("g_0053aaa4")
            self.assertIsNotNone(g_addr)
            assert g_addr is not None
            d_lo, d_hi = sec_ranges[".data"]
            self.assertTrue(d_lo <= g_addr < d_hi, f"g_0053aaa4 0x{g_addr:x} not in .data")

            f_addr = tbl.lookup("gowc::engine::classes_update")
            self.assertIsNotNone(f_addr)
            assert f_addr is not None
            self.assertEqual(tbl.lookup("classes_update"), f_addr)
            self.assertEqual(tbl.lookup("_ZN4gowc6engine14classes_updateEv"), f_addr)
            t_lo, t_hi = sec_ranges[".text"]
            self.assertTrue(t_lo <= f_addr < t_hi, f"classes_update 0x{f_addr:x} not in .text")

    def test_nearest_round_trip(self) -> None:
        addr = self.table.lookup("gowc::engine::classes_update")
        self.assertIsNotNone(addr)
        assert addr is not None
        # Exact address
        self.assertEqual(self.table.nearest(addr), ("gowc::engine::classes_update", 0))
        # Small positive offset, absolute and module-relative
        self.assertEqual(self.table.nearest(addr + 7), ("gowc::engine::classes_update", 7))
        rel = (addr - self.table.image_base) + 7
        self.assertEqual(self.table.nearest(rel), ("gowc::engine::classes_update", 7))

    def _cross_check_against_nm_map(self, nm_map: Dict[str, List[int]]) -> None:
        syms = [s for s in self.table.symbols() if s.section != "ABS" and s.name in nm_map]
        self.assertGreater(len(syms), 1000)
        rng = random.Random(42)
        sample = rng.sample(syms, 25)
        for sym in sample:
            self.assertIn(
                sym.address,
                nm_map[sym.name],
                f"Address mismatch for {sym.name}: got 0x{sym.address:x}, nm={nm_map[sym.name]}",
            )

    def test_cross_check_llvm_nm_podman(self) -> None:
        podman = shutil.which("podman")
        if not podman:
            self.skipTest("podman not installed")
        exe_dir = os.path.dirname(REAL_GOW1_EXE)
        exe_name = os.path.basename(REAL_GOW1_EXE)
        try:
            proc = subprocess.run(
                [
                    podman,
                    "run",
                    "--rm",
                    "-v",
                    f"{exe_dir}:/mnt/game:ro",
                    "localhost/gowc-cpp-builder",
                    "/opt/llvm-mingw/bin/llvm-nm",
                    f"/mnt/game/{exe_name}",
                ],
                text=True,
                capture_output=True,
                timeout=30,
                check=False,
            )
        except (OSError, subprocess.SubprocessError) as exc:
            self.skipTest(f"podman llvm-nm unavailable: {exc}")
        if proc.returncode != 0 or not proc.stdout.strip():
            self.skipTest(f"podman llvm-nm not runnable here (rc={proc.returncode}): {proc.stderr.strip()[:120]}")
        self._cross_check_against_nm_map(_parse_nm_output(proc.stdout))

    def test_cross_check_host_nm(self) -> None:
        nm_bin = shutil.which("llvm-nm") or shutil.which("nm")
        if not nm_bin:
            self.skipTest("no host nm / llvm-nm on PATH")
        proc = subprocess.run(
            [nm_bin, REAL_GOW1_EXE],
            text=True,
            capture_output=True,
            timeout=30,
            check=False,
        )
        if proc.returncode != 0 or not proc.stdout.strip():
            self.skipTest(f"{nm_bin} could not read PE (rc={proc.returncode})")
        self._cross_check_against_nm_map(_parse_nm_output(proc.stdout))


# ---------------------------------------------------------------------------
# 4. Real src/ tag scanning tests
# ---------------------------------------------------------------------------

@unittest.skipUnless(os.path.isdir(SRC_ROOT), f"{SRC_ROOT} not present")
class TestScanTags(unittest.TestCase):
    @classmethod
    def setUpClass(cls) -> None:
        t0 = time.perf_counter()
        cls.tags = symbols.scan_tags(SRC_ROOT)
        cls.scan_seconds = time.perf_counter() - t0

    def test_total_count_and_speed(self) -> None:
        self.assertGreater(len(self.tags), 10000)
        self.assertLess(self.scan_seconds, 5.0)

    def test_known_main_loop_tags(self) -> None:
        e1 = self.tags.by_ps3("gow1", 0x001BD760)
        e2 = self.tags.by_ps3("gow2", "002b2274")
        self.assertTrue(any(e.function == "classes_update" and e.qualified_name == "gowc::engine::classes_update" for e in e1))
        self.assertTrue(any(e.function == "classes_update" and e.qualified_name == "gowc::engine::classes_update" for e in e2))
        by_fn = self.tags.by_function("classes_update")
        games = {e.game for e in by_fn}
        self.assertTrue({"gow1", "gow2"}.issubset(games))

    def test_known_libm_tags(self) -> None:
        e1 = self.tags.by_ps3("gow1", 0x00234128)
        e2 = self.tags.by_ps3("gow2", 0x002EEAF8)
        self.assertTrue(any(e.function == "raise" and e.tag_name == "fegetenv" and e.kind == "lib" for e in e1))
        self.assertTrue(any(e.function == "raise" and e.tag_name == "fegetenv" and e.kind == "lib" for e in e2))

    def test_known_sdk_pad_tags(self) -> None:
        entries = self.tags.by_function("cellPadInit")
        self.assertTrue(any(e.game == "sdk" and e.function == "cellPadInit" and e.file.endswith("pad.cpp") for e in entries))
        self.assertTrue(any(e.function == "cellPadInit" for e in self.tags.by_sdk("cellPadInit")))

    def test_known_boot_main_tag(self) -> None:
        entries = self.tags.by_ps3("gow1", 0x0016670C)
        self.assertTrue(any(e.function == "game_main" and e.qualified_name == "gowc::boot::game_main" for e in entries))

    @unittest.skipUnless(os.path.isfile(REAL_GOW1_EXE), f"{REAL_GOW1_EXE} not present")
    def test_ps3_to_native_combines_tags_and_symbols(self) -> None:
        tbl = symbols.load(REAL_GOW1_EXE)
        native = symbols.ps3_to_native(self.tags, tbl, "gow1", 0x001BD760)
        self.assertIsNotNone(native)
        self.assertEqual(native, tbl.lookup("gowc::engine::classes_update"))
        # Placeholder global fallback
        self.assertEqual(symbols.ps3_to_native(self.tags, tbl, "gow1", 0x0053AAA4), tbl.lookup("g_0053aaa4"))
        # Unknown address returns None
        self.assertIsNone(symbols.ps3_to_native(self.tags, tbl, "gow1", 0xDEADBEEF))


# ---------------------------------------------------------------------------
# Synthetic ELF64 builder & native Linux symbol tests
# ---------------------------------------------------------------------------

def _build_synthetic_elf64(
    *,
    raw_symbols: Sequence[Tuple[str, int, int, int, int]] = (),
    build_id: bytes | None = None,
) -> bytes:
    """Build a minimal valid little-endian ELF64 binary with .text/.data/.symtab/.strtab/.shstrtab."""
    # Sections: 0=NULL, 1=.text, 2=.data, 3=.symtab, 4=.strtab, 5=.shstrtab, [6=.note.gnu.build-id]
    shstr_chunks = [b"\x00"]
    shstr_off: Dict[str, int] = {}

    def intern_sh(name: str) -> int:
        if name not in shstr_off:
            shstr_off[name] = sum(len(c) for c in shstr_chunks)
            shstr_chunks.append(name.encode("ascii") + b"\x00")
        return shstr_off[name]

    str_chunks = [b"\x00"]
    str_off: Dict[str, int] = {}

    def intern_str(name: str) -> int:
        if name not in str_off:
            str_off[name] = sum(len(c) for c in str_chunks)
            str_chunks.append(name.encode("utf-8") + b"\x00")
        return str_off[name]

    for nm in (".text", ".data", ".symtab", ".strtab", ".shstrtab"):
        intern_sh(nm)
    if build_id is not None:
        intern_sh(".note.gnu.build-id")

    # Symbol table: entry 0 is STN_UNDEF
    sym_entries = [struct.pack("<IBBHQQ", 0, 0, 0, 0, 0, 0)]
    for name, st_value, st_size, st_info, st_shndx in raw_symbols:
        sym_entries.append(struct.pack("<IBBHQQ", intern_str(name), st_info, 0, st_shndx, st_value, st_size))
    symtab_bytes = b"".join(sym_entries)
    strtab_bytes = b"".join(str_chunks)
    shstrtab_bytes = b"".join(shstr_chunks)

    note_bytes = b""
    if build_id is not None:
        name_b = b"GNU\x00"
        desc_pad = (-len(build_id)) & 3
        note_bytes = struct.pack("<III", len(name_b), len(build_id), 3) + name_b + build_id + (b"\x00" * desc_pad)

    ehdr_size = 64
    text_off = ehdr_size
    text_bytes = b"\x90" * 0x100
    data_off = text_off + len(text_bytes)
    data_bytes = b"\x00" * 0x100
    symtab_off = data_off + len(data_bytes)
    strtab_off = symtab_off + len(symtab_bytes)
    shstrtab_off = strtab_off + len(strtab_bytes)
    note_off = shstrtab_off + len(shstrtab_bytes)
    shdr_off = note_off + len(note_bytes)

    # SHT_NULL=0, SHT_PROGBITS=1, SHT_SYMTAB=2, SHT_STRTAB=3, SHT_NOTE=7
    # SHF_WRITE=1, SHF_ALLOC=2, SHF_EXECINSTR=4
    shdrs = [
        struct.pack("<IIQQQQIIQQ", 0, 0, 0, 0, 0, 0, 0, 0, 0, 0),
        struct.pack("<IIQQQQIIQQ", shstr_off[".text"], 1, 2 | 4, 0x401000, text_off, len(text_bytes), 0, 0, 16, 0),
        struct.pack("<IIQQQQIIQQ", shstr_off[".data"], 1, 2 | 1, 0x402000, data_off, len(data_bytes), 0, 0, 8, 0),
        struct.pack("<IIQQQQIIQQ", shstr_off[".symtab"], 2, 0, 0, symtab_off, len(symtab_bytes), 4, 1, 8, 24),
        struct.pack("<IIQQQQIIQQ", shstr_off[".strtab"], 3, 0, 0, strtab_off, len(strtab_bytes), 0, 0, 1, 0),
        struct.pack("<IIQQQQIIQQ", shstr_off[".shstrtab"], 3, 0, 0, shstrtab_off, len(shstrtab_bytes), 0, 0, 1, 0),
    ]
    if build_id is not None:
        shdrs.append(
            struct.pack("<IIQQQQIIQQ", shstr_off[".note.gnu.build-id"], 7, 2, 0x400200, note_off, len(note_bytes), 0, 0, 4, 0)
        )

    ehdr = struct.pack(
        "<16sHHIQQQIHHHHHH",
        b"\x7fELF\x02\x01\x01" + b"\x00" * 9,  # ELF64 little-endian v1
        3,              # ET_DYN (PIE)
        62,             # EM_X86_64
        1,              # EV_CURRENT
        0x401000,       # e_entry
        0,              # e_phoff
        shdr_off,       # e_shoff
        0,              # e_flags
        ehdr_size,      # e_ehsize
        56,             # e_phentsize
        0,              # e_phnum
        64,             # e_shentsize
        len(shdrs),     # e_shnum
        5,              # e_shstrndx
    )
    return ehdr + text_bytes + data_bytes + symtab_bytes + strtab_bytes + shstrtab_bytes + note_bytes + b"".join(shdrs)


REAL_LINUX_GOW1 = os.path.join(_REPO_ROOT, "build", "linux", "gow1")


class TestElf64Symbols(unittest.TestCase):
    def test_synthetic_elf64_load_lookup_find_nearest(self) -> None:
        # STT_OBJECT=1, STT_FUNC=2, STB_GLOBAL=1 => st_info = (bind<<4)|type
        raw_syms = [
            ("_ZN4gowc6engine10game_frameEv", 0x401010, 0x40, (1 << 4) | 2, 1),
            ("g_0053aaa4", 0x402008, 4, (1 << 4) | 1, 2),
            ("helper_fn", 0x401060, 0x20, (0 << 4) | 2, 1),
            ("undef_sym", 0, 0, (1 << 4) | 2, 0),  # SHN_UNDEF must be ignored
        ]
        blob = _build_synthetic_elf64(raw_symbols=raw_syms)
        with tempfile.TemporaryDirectory(prefix="gowc_elf_sym_") as tmp:
            path = os.path.join(tmp, "gow1")
            with open(path, "wb") as fp:
                fp.write(blob)
            tbl = symbols.load(path, use_external_demangler=False)

        self.assertEqual(tbl.image_base, 0)
        self.assertEqual(tbl.lookup("gowc::engine::game_frame"), 0x401010)
        self.assertEqual(tbl.lookup("_ZN4gowc6engine10game_frameEv"), 0x401010)
        self.assertEqual(tbl.lookup("g_0053aaa4"), 0x402008)
        self.assertEqual(tbl.lookup("helper_fn"), 0x401060)
        self.assertIsNone(tbl.lookup("undef_sym"))

        found = tbl.find("game_frame")
        self.assertEqual(len(found), 1)
        self.assertEqual(found[0], ("gowc::engine::game_frame", 0x401010))

        hit = tbl.nearest(0x401028)
        self.assertIsNotNone(hit)
        assert hit is not None
        name, off = hit
        self.assertEqual(name, "gowc::engine::game_frame")
        self.assertEqual(off, 0x18)

        sec_names = [s.name for s in tbl.sections]
        self.assertIn(".text", sec_names)
        self.assertIn(".data", sec_names)

    @unittest.skipUnless(os.path.isfile(REAL_LINUX_GOW1), f"{REAL_LINUX_GOW1} not present")
    def test_real_native_linux_gow1_elf(self) -> None:
        tbl = symbols.load(REAL_LINUX_GOW1, use_external_demangler=False)
        self.assertEqual(tbl.image_base, 0)
        self.assertGreater(len(tbl), 1000)
        va = tbl.lookup("g_0053aaa4")
        self.assertIsNotNone(va)
        self.assertGreater(va or 0, 0)
        tags = symbols.scan_tags(SRC_ROOT)
        self.assertEqual(symbols.ps3_to_native(tags, tbl, "gow1", 0x0053AAA4), va)


if __name__ == "__main__":
    unittest.main()
