"""COFF/PE symbol table reader, Itanium C++ demangler, and PS3 address tag scanner.

Standard library only; compatible with Python 3.9+ on Linux and Windows.
See docs/AGENT_HARNESS_PROTOCOL.md section 7 for the module contract.
"""
from __future__ import annotations

import argparse
import bisect
from dataclasses import dataclass
import json
import os
import re
import shutil
import struct
import subprocess
import sys
from typing import Callable, Dict, Iterable, List, Optional, Sequence, Tuple, Union


# ---------------------------------------------------------------------------
# PE / COFF constants
# ---------------------------------------------------------------------------

_PE32_MAGIC = 0x10B
_PE32PLUS_MAGIC = 0x20B

_IMAGE_SYM_UNDEFINED = 0
_IMAGE_SYM_ABSOLUTE = -1
_IMAGE_SYM_DEBUG = -2

_IMAGE_SYM_CLASS_EXTERNAL = 2
_IMAGE_SYM_CLASS_STATIC = 3
_IMAGE_SYM_CLASS_BLOCK = 100
_IMAGE_SYM_CLASS_FUNCTION = 101
_IMAGE_SYM_CLASS_FILE = 103
_IMAGE_SYM_CLASS_SECTION = 104
_IMAGE_SYM_CLASS_CLR_TOKEN = 107
_IMAGE_SYM_CLASS_END_OF_FUNCTION = 255

_SKIP_STORAGE_CLASSES = frozenset((
    _IMAGE_SYM_CLASS_BLOCK,
    _IMAGE_SYM_CLASS_FUNCTION,
    _IMAGE_SYM_CLASS_FILE,
    _IMAGE_SYM_CLASS_SECTION,
    _IMAGE_SYM_CLASS_CLR_TOKEN,
    _IMAGE_SYM_CLASS_END_OF_FUNCTION,
))

_IMAGE_SYM_DTYPE_MASK = 0x30
_IMAGE_SYM_DTYPE_FUNCTION = 0x20

_UNPACK_COFF_HDR = struct.Struct("<HHIIIHH").unpack_from
_UNPACK_SEC_HDR = struct.Struct("<8sIIIIIIHHI").unpack_from
_UNPACK_SYM_TAIL = struct.Struct("<IhHBB").unpack_from
_UNPACK_U32 = struct.Struct("<I").unpack_from


# ---------------------------------------------------------------------------
# Data classes
# ---------------------------------------------------------------------------

@dataclass(frozen=True)
class Section:
    """A PE section header entry."""

    index: int            # 1-based COFF section number
    name: str
    virtual_address: int
    virtual_size: int
    raw_size: int
    characteristics: int

    @property
    def span(self) -> int:
        return max(self.virtual_size, self.raw_size)


@dataclass(frozen=True)
class Symbol:
    """A resolved COFF symbol."""

    name: str
    demangled: str
    address: int
    section: str
    section_number: int
    value: int
    is_function: bool
    storage_class: int


# ---------------------------------------------------------------------------
# Pure-Python pragmatic Itanium C++ demangler
# ---------------------------------------------------------------------------

_BUILTIN_TYPES: Dict[str, str] = {
    "v": "void",
    "w": "wchar_t",
    "b": "bool",
    "c": "char",
    "a": "signed char",
    "h": "unsigned char",
    "s": "short",
    "t": "unsigned short",
    "i": "int",
    "j": "unsigned int",
    "l": "long",
    "m": "unsigned long",
    "x": "long long",
    "y": "unsigned long long",
    "n": "__int128",
    "o": "unsigned __int128",
    "f": "float",
    "d": "double",
    "e": "long double",
    "g": "__float128",
    "z": "...",
}

_EXTENDED_BUILTIN_TYPES: Dict[str, str] = {
    "Dn": "std::nullptr_t",
    "Da": "auto",
    "Dc": "decltype(auto)",
    "Dd": "decimal64",
    "De": "decimal128",
    "Df": "decimal32",
    "Dh": "half",
    "Di": "char32_t",
    "Ds": "char16_t",
    "Du": "char8_t",
}

_STD_ABBREVS: Dict[str, str] = {
    "St": "std",
    "Sa": "std::allocator",
    "Sb": "std::basic_string",
    "Ss": "std::string",
    "Si": "std::istream",
    "So": "std::ostream",
    "Sd": "std::iostream",
}

_OPERATORS: Dict[str, str] = {
    "nw": "operator new",
    "na": "operator new[]",
    "dl": "operator delete",
    "da": "operator delete[]",
    "aw": "operator co_await",
    "ps": "operator+",
    "ng": "operator-",
    "ad": "operator&",
    "de": "operator*",
    "co": "operator~",
    "pl": "operator+",
    "mi": "operator-",
    "ml": "operator*",
    "dv": "operator/",
    "rm": "operator%",
    "an": "operator&",
    "or": "operator|",
    "eo": "operator^",
    "aS": "operator=",
    "pL": "operator+=",
    "mI": "operator-=",
    "mL": "operator*=",
    "dV": "operator/=",
    "rM": "operator%=",
    "aN": "operator&=",
    "oR": "operator|=",
    "eO": "operator^=",
    "ls": "operator<<",
    "rs": "operator>>",
    "lS": "operator<<=",
    "rS": "operator>>=",
    "eq": "operator==",
    "ne": "operator!=",
    "lt": "operator<",
    "gt": "operator>",
    "le": "operator<=",
    "ge": "operator>=",
    "ss": "operator<=>",
    "nt": "operator!",
    "aa": "operator&&",
    "oo": "operator||",
    "pp": "operator++",
    "mm": "operator--",
    "cm": "operator,",
    "pm": "operator->*",
    "pt": "operator->",
    "cl": "operator()",
    "ix": "operator[]",
    "qu": "operator?",
}

_SPECIAL_PREFIXES = (
    "vtable for ",
    "VTT for ",
    "typeinfo for ",
    "typeinfo name for ",
    "construction vtable for ",
    "guard variable for ",
    "reference temporary for ",
    "non-virtual thunk to ",
    "virtual thunk to ",
    "covariant return thunk to ",
)


class _ParseError(Exception):
    pass


def _strip_template_args(component: str) -> str:
    """Return a component name without trailing <...> template args or [abi:...] tags."""
    out = component
    if "[" in out:
        idx = out.find("[")
        out = out[:idx]
    if "<" in out:
        idx = out.find("<")
        out = out[:idx]
    return out


class _ItaniumParser:
    """Pragmatic recursive-descent parser for Itanium C++ ABI mangled names.

    Produces qualified names with function parameter lists omitted.
    """

    _MAX_DEPTH = 64

    def __init__(self, text: str) -> None:
        self.s = text
        self.n = len(text)
        self.pos = 0
        self.subs: List[str] = []
        self.tparams: List[str] = []
        self.depth = 0

    def _enter(self) -> None:
        self.depth += 1
        if self.depth > self._MAX_DEPTH:
            raise _ParseError("max recursion depth exceeded")

    def _leave(self) -> None:
        self.depth -= 1

    def peek(self, k: int = 0) -> str:
        idx = self.pos + k
        return self.s[idx] if idx < self.n else ""

    def peek2(self) -> str:
        return self.s[self.pos : self.pos + 2]

    def eof(self) -> bool:
        return self.pos >= self.n

    def _add_sub(self, val: str) -> None:
        if val:
            self.subs.append(val)

    def _parse_number(self) -> int:
        neg = False
        if self.peek() == "n":
            neg = True
            self.pos += 1
        start = self.pos
        while self.pos < self.n and self.s[self.pos].isdigit():
            self.pos += 1
        if self.pos == start:
            raise _ParseError("expected number")
        val = int(self.s[start : self.pos])
        return -val if neg else val

    def _parse_seq_id(self) -> int:
        """Parse base-36 seq-id before '_' (empty -> 0, '0' -> 1, ...)."""
        start = self.pos
        while self.pos < self.n and self.s[self.pos] != "_":
            ch = self.s[self.pos]
            if not (ch.isdigit() or ("A" <= ch <= "Z")):
                raise _ParseError("bad seq-id")
            self.pos += 1
        if self.peek() != "_":
            raise _ParseError("missing '_' in seq-id")
        raw = self.s[start : self.pos]
        self.pos += 1
        if not raw:
            return 0
        return int(raw, 36) + 1

    def _parse_abi_tags(self) -> str:
        tags: List[str] = []
        while self.peek() == "B" and self.pos + 1 < self.n and self.s[self.pos + 1].isdigit():
            self.pos += 1
            tags.append(self._parse_source_name_raw())
        if not tags:
            return ""
        return "".join(f"[abi:{t}]" for t in tags)

    def _parse_source_name_raw(self) -> str:
        if not self.peek().isdigit():
            raise _ParseError("expected source-name length")
        start = self.pos
        while self.pos < self.n and self.s[self.pos].isdigit():
            self.pos += 1
        length = int(self.s[start : self.pos])
        if length <= 0 or self.pos + length > self.n:
            raise _ParseError("invalid source-name length")
        ident = self.s[self.pos : self.pos + length]
        self.pos += length
        return ident

    def _parse_source_name(self) -> str:
        ident = self._parse_source_name_raw()
        if ident == "_GLOBAL__N_1" or ident.startswith("_GLOBAL__N_"):
            return "(anonymous namespace)"
        return ident

    def _parse_call_offset(self) -> None:
        ch = self.peek()
        if ch == "h":
            self.pos += 1
            self._parse_number()
            if self.peek() != "_":
                raise _ParseError("bad nv-offset")
            self.pos += 1
        elif ch == "v":
            self.pos += 1
            self._parse_number()
            if self.peek() != "_":
                raise _ParseError("bad v-offset")
            self.pos += 1
            self._parse_number()
            if self.peek() != "_":
                raise _ParseError("bad v-call-offset")
            self.pos += 1
        else:
            raise _ParseError("expected call-offset")

    def _parse_substitution(self) -> Tuple[str, bool]:
        """Parse S... returning (text, is_std_abbrev)."""
        if self.peek() != "S":
            raise _ParseError("expected S")
        two = self.peek2()
        if two in _STD_ABBREVS:
            self.pos += 2
            return _STD_ABBREVS[two], True
        self.pos += 1
        idx = self._parse_seq_id()
        if idx < len(self.subs):
            return self.subs[idx], False
        return f"S{idx}_", False

    def _parse_template_param(self) -> str:
        if self.peek() != "T":
            raise _ParseError("expected T")
        self.pos += 1
        idx = self._parse_seq_id()
        if idx < len(self.tparams):
            val = self.tparams[idx]
        else:
            val = f"T{idx}"
        self._add_sub(val)
        return val

    def _parse_unqualified_name(self, last_class: str = "") -> str:
        self._enter()
        try:
            if self.peek() == "L":
                self.pos += 1
            ch = self.peek()
            if ch.isdigit():
                name = self._parse_source_name()
                name += self._parse_abi_tags()
                return name
            two = self.peek2()
            # Constructors
            if two in ("C1", "C2", "C3"):
                self.pos += 2
                cls = _strip_template_args(last_class) if last_class else "ctor"
                return cls + self._parse_abi_tags()
            if two == "CI" and self.peek(2) in ("1", "2"):
                self.pos += 3
                base = self._parse_type()
                cls = _strip_template_args(last_class) if last_class else base
                return cls + self._parse_abi_tags()
            # Destructors
            if two in ("D0", "D1", "D2"):
                self.pos += 2
                cls = _strip_template_args(last_class) if last_class else "dtor"
                return "~" + cls + self._parse_abi_tags()
            # Conversion operator: cv <type>
            if two == "cv":
                self.pos += 2
                ty = self._parse_type()
                return f"operator {ty}" + self._parse_abi_tags()
            # User-defined literal: li <source-name>
            if two == "li":
                self.pos += 2
                lit = self._parse_source_name_raw()
                return f'operator"" {lit}' + self._parse_abi_tags()
            # Lambda / unnamed type
            if two == "Ul":
                self.pos += 2
                while not self.eof() and self.peek() != "E":
                    self._parse_type()
                if self.peek() == "E":
                    self.pos += 1
                num = ""
                while self.pos < self.n and self.s[self.pos] != "_":
                    num += self.s[self.pos]
                    self.pos += 1
                if self.peek() == "_":
                    self.pos += 1
                return f"(lambda#{num})" if num else "(lambda)"
            if two == "Ut":
                self.pos += 2
                num = ""
                while self.pos < self.n and self.s[self.pos] != "_":
                    num += self.s[self.pos]
                    self.pos += 1
                if self.peek() == "_":
                    self.pos += 1
                return f"(unnamed type#{num})" if num else "(unnamed type)"
            # Standard two-letter operators
            if two in _OPERATORS:
                self.pos += 2
                return _OPERATORS[two] + self._parse_abi_tags()
            # Vendor operator v<digit><source-name>
            if ch == "v" and self.peek(1).isdigit():
                self.pos += 2
                op = self._parse_source_name_raw()
                return f"operator {op}" + self._parse_abi_tags()
            # Data member / structured binding DC <source-name>+ E
            if two == "DC":
                self.pos += 2
                names: List[str] = []
                while not self.eof() and self.peek() != "E":
                    names.append(self._parse_source_name_raw())
                if self.peek() == "E":
                    self.pos += 1
                return "[" + ", ".join(names) + "]"
            raise _ParseError(f"unexpected unqualified-name at {self.pos}: {self.s[self.pos:self.pos+6]!r}")
        finally:
            self._leave()

    def _parse_expr_primary(self) -> str:
        """Parse L <type> <value> E."""
        if self.peek() != "L":
            raise _ParseError("expected L")
        self.pos += 1
        if self.peek2() == "_Z":
            self.pos += 2
            enc = self._parse_encoding(until_e=True)
            if self.peek() == "E":
                self.pos += 1
            return enc
        ty = self._parse_type()
        start = self.pos
        while self.pos < self.n and self.s[self.pos] != "E":
            self.pos += 1
        raw_val = self.s[start : self.pos]
        if self.peek() == "E":
            self.pos += 1
        if ty == "bool":
            if raw_val == "0":
                return "false"
            if raw_val == "1":
                return "true"
        if raw_val.startswith("n") and raw_val[1:].isdigit():
            val = "-" + raw_val[1:]
        else:
            val = raw_val
        if ty in ("int", "unsigned int", "long", "unsigned long", "long long", "unsigned long long",
                  "short", "unsigned short", "char", "signed char", "unsigned char"):
            return val or "0"
        return f"({ty}){val}" if val else f"({ty})0"

    def _skip_balanced_expr(self) -> str:
        """Parse a template expression inside X ... E (best effort)."""
        self._enter()
        try:
            if self.peek() == "L":
                return self._parse_expr_primary()
            # Best-effort scan to matching E for complex C++20 SFINAE expressions
            # while still handling common sub-constructs.
            ch = self.peek()
            if ch == "T":
                return self._parse_template_param()
            two = self.peek2()
            # Unary operators
            if two in ("nt", "ng", "ps", "co", "de", "ad", "st", "sz"):
                self.pos += 2
                if two == "st":
                    ty = self._parse_type()
                    return f"sizeof({ty})"
                sub = self._skip_balanced_expr()
                sym = {"nt": "!", "ng": "-", "ps": "+", "co": "~", "de": "*", "ad": "&", "sz": "sizeof"}.get(two, two)
                return f"{sym}({sub})"
            # Binary operators
            if two in ("aa", "oo", "eq", "ne", "lt", "gt", "le", "ge", "pl", "mi", "ml", "dv", "rm", "an", "or", "eo", "ls", "rs"):
                self.pos += 2
                lhs = self._skip_balanced_expr()
                rhs = self._skip_balanced_expr()
                op = _OPERATORS.get(two, two).replace("operator", "")
                return f"({lhs} {op} {rhs})"
            # Scope resolution: sr <type> <unqualified-name> [<template-args>]
            if two == "sr":
                self.pos += 2
                ty = self._parse_type()
                member = self._parse_unqualified_name()
                if self.peek() == "I":
                    args = self._parse_template_args()
                    member += args
                return f"{ty}::{member}"
            # Cast: cv <type> <expr>
            if two == "cv":
                self.pos += 2
                ty = self._parse_type()
                if self.peek() == "_":
                    self.pos += 1
                    args_l: List[str] = []
                    while not self.eof() and self.peek() != "E":
                        args_l.append(self._skip_balanced_expr())
                    if self.peek() == "E":
                        self.pos += 1
                    return f"{ty}({', '.join(args_l)})"
                sub = self._skip_balanced_expr()
                return f"({ty})({sub})"
            # Vendor trait expression u<source-name><args...>
            if ch == "u":
                self.pos += 1
                trait = self._parse_source_name_raw()
                t1 = self._parse_type()
                if not self.eof() and self.peek() != "E":
                    t2 = self._parse_type()
                    return f"{trait}({t1}, {t2})"
                return f"{trait}({t1})"
            # Sizeof pack sZ <template-param>
            if two == "sZ":
                self.pos += 2
                tp = self._parse_template_param()
                return f"sizeof...({tp})"
            # Name reference (variable / function template in expr)
            if ch.isdigit() or ch in ("N", "S", "Z"):
                return self._parse_name()[0]
            raise _ParseError(f"unsupported expr at {self.pos}")
        finally:
            self._leave()

    def _parse_template_arg(self) -> str:
        self._enter()
        try:
            ch = self.peek()
            if ch == "X":
                self.pos += 1
                try:
                    expr = self._skip_balanced_expr()
                    if self.peek() == "E":
                        self.pos += 1
                        return expr
                except _ParseError:
                    pass
                # Fallback: bail out so outer template-args can degrade gracefully
                raise _ParseError("complex template expression")
            if ch == "L":
                return self._parse_expr_primary()
            if ch == "J":
                self.pos += 1
                pack: List[str] = []
                while not self.eof() and self.peek() != "E":
                    pack.append(self._parse_template_arg())
                if self.peek() != "E":
                    raise _ParseError("unterminated pack")
                self.pos += 1
                return ", ".join(pack)
            # C++20 non-type template parameter with explicit type: Tn <type> <template-arg>
            if self.peek2() == "Tn":
                self.pos += 2
                self._parse_type()
                return self._parse_template_arg()
            return self._parse_type()
        finally:
            self._leave()

    def _parse_template_args(self) -> str:
        if self.peek() != "I":
            raise _ParseError("expected I")
        self.pos += 1
        args: List[str] = []
        while not self.eof() and self.peek() != "E":
            arg = self._parse_template_arg()
            if arg:
                args.append(arg)
        if self.peek() != "E":
            raise _ParseError("unterminated template args")
        self.pos += 1
        return "<" + ", ".join(args) + ">"

    def _parse_nested_name(self) -> Tuple[str, bool]:
        """Parse N [cv] [ref] <prefix> <unqualified-name> E. Returns (name, is_template)."""
        self._enter()
        try:
            if self.peek() != "N":
                raise _ParseError("expected N")
            self.pos += 1
            # Optional CV-qualifiers and ref-qualifiers on member function
            while self.peek() in ("r", "V", "K"):
                self.pos += 1
            if self.peek() in ("R", "O"):
                self.pos += 1

            parts: List[str] = []
            is_template = False
            while not self.eof() and self.peek() != "E":
                is_template = False
                ch = self.peek()
                if ch == "S":
                    sub_str, is_std = self._parse_substitution()
                    parts.append(sub_str)
                    if not is_std:
                        pass
                elif ch == "T":
                    tp = self._parse_template_param()
                    parts.append(tp)
                elif ch == "I":
                    if not parts:
                        raise _ParseError("template args without prefix")
                    # In Itanium ABI, the prefix BEFORE template args is already a substitution,
                    # and the prefix WITH template args becomes a substitution unless it is the final component.
                    targs = self._parse_template_args()
                    parts[-1] = parts[-1] + targs
                    is_template = True
                    if self.peek() != "E":
                        self._add_sub("::".join(parts))
                    continue
                elif ch == "D" and self.peek(1) in ("t", "T"):
                    self.pos += 2
                    expr = self._skip_balanced_expr()
                    if self.peek() == "E":
                        self.pos += 1
                    parts.append(f"decltype({expr})")
                    if self.peek() != "E":
                        self._add_sub("::".join(parts))
                    continue
                else:
                    last_cls = parts[-1] if parts else ""
                    u = self._parse_unqualified_name(last_cls)
                    parts.append(u)
                    # Register prefix as substitution if not the final component
                    # (Wait: if followed by 'I', the un-templated prefix IS registered before 'I'!)
                    if self.peek() != "E":
                        self._add_sub("::".join(parts))
                    continue
                # For S/T: standard abbrevs like St don't get re-added alone,
                # except Sa/Sb/Ss/Si/So/Sd when followed by template args
                if ch == "S" and len(parts) > 1 and self.peek() != "E":
                    self._add_sub("::".join(parts))

            if self.peek() != "E":
                raise _ParseError("unterminated nested-name")
            self.pos += 1
            if not parts:
                raise _ParseError("empty nested-name")
            return "::".join(parts), is_template
        finally:
            self._leave()

    def _parse_local_name(self) -> Tuple[str, bool]:
        """Parse Z <function-encoding> E <entity-name> [<discriminator>]."""
        self._enter()
        try:
            if self.peek() != "Z":
                raise _ParseError("expected Z")
            self.pos += 1
            func_name = self._parse_encoding(until_e=True)
            if self.peek() != "E":
                raise _ParseError("missing E in local-name")
            self.pos += 1
            if self.peek() == "s":
                self.pos += 1
                entity = "string literal"
            elif self.peek() == "d":
                self.pos += 1
                while self.pos < self.n and self.s[self.pos] != "_":
                    self.pos += 1
                if self.peek() == "_":
                    self.pos += 1
                entity, _ = self._parse_name()
            else:
                entity, _ = self._parse_name()
            # Optional discriminator: _ <digit> or _ _ <digits> _
            if self.peek() == "_":
                if self.peek(1) == "_":
                    p = self.pos + 2
                    while p < self.n and self.s[p].isdigit():
                        p += 1
                    if p < self.n and self.s[p] == "_":
                        self.pos = p + 1
                elif self.peek(1).isdigit():
                    self.pos += 2
            return f"{func_name}::{entity}", False
        finally:
            self._leave()

    def _parse_name(self) -> Tuple[str, bool]:
        """Return (qualified_name, is_template_name)."""
        self._enter()
        try:
            ch = self.peek()
            if ch == "N":
                return self._parse_nested_name()
            if ch == "Z":
                return self._parse_local_name()
            if self.peek2() == "St":
                self.pos += 2
                u = self._parse_unqualified_name()
                name = f"std::{u}"
                if self.peek() == "I":
                    self._add_sub(name)
                    targs = self._parse_template_args()
                    return name + targs, True
                return name, False
            u = self._parse_unqualified_name()
            if self.peek() == "I":
                self._add_sub(u)
                targs = self._parse_template_args()
                return u + targs, True
            return u, False
        finally:
            self._leave()

    def _parse_type(self) -> str:
        self._enter()
        try:
            ch = self.peek()
            if not ch:
                raise _ParseError("unexpected EOF in type")
            if ch in _BUILTIN_TYPES:
                self.pos += 1
                return _BUILTIN_TYPES[ch]
            two = self.peek2()
            if two in _EXTENDED_BUILTIN_TYPES:
                self.pos += 2
                return _EXTENDED_BUILTIN_TYPES[two]
            if ch == "u":
                self.pos += 1
                name = self._parse_source_name_raw()
                if self.peek() == "I":
                    name += self._parse_template_args()
                self._add_sub(name)
                return name
            # CV-qualifiers
            if ch in ("r", "V", "K"):
                quals: List[str] = []
                while self.peek() in ("r", "V", "K"):
                    q = self.peek()
                    self.pos += 1
                    quals.append({"r": "restrict", "V": "volatile", "K": "const"}[q])
                base = self._parse_type()
                res = f"{base} {' '.join(quals)}"
                self._add_sub(res)
                return res
            # Pointer / reference / rvalue ref / complex / imaginary
            if ch in ("P", "R", "O", "C", "G"):
                self.pos += 1
                base = self._parse_type()
                suffix = {"P": "*", "R": "&", "O": "&&", "C": " _Complex", "G": " _Imaginary"}[ch]
                res = base + suffix
                self._add_sub(res)
                return res
            # Pack expansion: Dp <type>
            if two == "Dp":
                self.pos += 2
                base = self._parse_type()
                res = base + "..."
                self._add_sub(res)
                return res
            # Function type: F [Y] <ret> <params>* [ref-qual] E
            if ch == "F":
                self.pos += 1
                if self.peek() == "Y":
                    self.pos += 1
                ret = self._parse_type()
                params: List[str] = []
                while not self.eof() and self.peek() != "E":
                    if self.peek() in ("R", "O") and self.peek(1) == "E":
                        self.pos += 1
                        break
                    p = self._parse_type()
                    if p != "void" or params:
                        params.append(p)
                if self.peek() != "E":
                    raise _ParseError("unterminated function type")
                self.pos += 1
                res = f"{ret}({', '.join(params)})"
                self._add_sub(res)
                return res
            # Array type: A <dim> _ <elem>
            if ch == "A":
                self.pos += 1
                dim_start = self.pos
                while self.pos < self.n and self.s[self.pos] != "_":
                    self.pos += 1
                dim = self.s[dim_start : self.pos]
                if self.peek() != "_":
                    raise _ParseError("bad array type")
                self.pos += 1
                elem = self._parse_type()
                res = f"{elem}[{dim}]"
                self._add_sub(res)
                return res
            # Pointer to member: M <class> <member>
            if ch == "M":
                self.pos += 1
                cls = self._parse_type()
                mem = self._parse_type()
                res = f"{mem} {cls}::*"
                self._add_sub(res)
                return res
            # Decltype: Dt/DT <expr> E
            if two in ("Dt", "DT"):
                self.pos += 2
                expr = self._skip_balanced_expr()
                if self.peek() == "E":
                    self.pos += 1
                res = f"decltype({expr})"
                self._add_sub(res)
                return res
            # Substitutions (note: 'St' introduces a std:: <name>, not a standalone type)
            if ch == "S" and two != "St":
                sub_str, is_std = self._parse_substitution()
                if self.peek() == "I":
                    targs = self._parse_template_args()
                    res = sub_str + targs
                    self._add_sub(res)
                    return res
                return sub_str
            # Template parameter
            if ch == "T":
                tp = self._parse_template_param()
                if self.peek() == "I":
                    targs = self._parse_template_args()
                    res = tp + targs
                    self._add_sub(res)
                    return res
                return tp
            # Class / enum / typedef name
            name, _ = self._parse_name()
            self._add_sub(name)
            return name
        finally:
            self._leave()

    def _parse_encoding(self, until_e: bool = False) -> str:
        self._enter()
        try:
            two = self.peek2()
            # Special names
            if two == "TV":
                self.pos += 2
                return "vtable for " + self._parse_type()
            if two == "TT":
                self.pos += 2
                return "VTT for " + self._parse_type()
            if two == "TI":
                self.pos += 2
                return "typeinfo for " + self._parse_type()
            if two == "TS":
                self.pos += 2
                return "typeinfo name for " + self._parse_type()
            if two == "TC":
                self.pos += 2
                derived = self._parse_type()
                self._parse_number()
                if self.peek() == "_":
                    self.pos += 1
                base = self._parse_type()
                return f"construction vtable for {base}-in-{derived}"
            if two == "GV":
                self.pos += 2
                name, _ = self._parse_name()
                return "guard variable for " + name
            if two == "GR":
                self.pos += 2
                name, _ = self._parse_name()
                return "reference temporary for " + name
            if two == "Th":
                self.pos += 1
                self._parse_call_offset()
                return "non-virtual thunk to " + self._parse_encoding(until_e=until_e)
            if two == "Tv":
                self.pos += 1
                self._parse_call_offset()
                return "virtual thunk to " + self._parse_encoding(until_e=until_e)
            if two == "Tc":
                self.pos += 2
                self._parse_call_offset()
                self._parse_call_offset()
                return "covariant return thunk to " + self._parse_encoding(until_e=until_e)

            name, _ = self._parse_name()
            if until_e:
                # Skip bare-function-type (return + parameter types) until the enclosing 'E'
                while not self.eof() and self.peek() != "E":
                    self._parse_type()
            return name
        finally:
            self._leave()

    def parse(self) -> str:
        return self._parse_encoding(until_e=False)


def _split_dot_suffix(raw: str) -> Tuple[str, str]:
    """Split LLVM/GCC clone suffix like '.0', '.rel', '.part.0', '.llvm.123'."""
    dot = raw.find(".")
    if dot > 2:
        return raw[:dot], raw[dot:]
    return raw, ""


def _demangle_itanium_fallback_nested(body: str) -> Optional[str]:
    """Best-effort fallback for complex C++20 templates where _ItaniumParser bailed on an expression.

    Walks top-level nested-name components and renders any unparseable template-arg block as '<...>'.
    """
    if not body.startswith("N"):
        return None
    i = 1
    n = len(body)
    while i < n and body[i] in ("r", "V", "K"):
        i += 1
    if i < n and body[i] in ("R", "O"):
        i += 1
    parts: List[str] = []
    while i < n and body[i] != "E":
        two = body[i : i + 2]
        if two in _STD_ABBREVS:
            parts.append(_STD_ABBREVS[two])
            i += 2
        elif body[i] == "L" and i + 1 < n and body[i + 1].isdigit():
            i += 1
        elif body[i].isdigit():
            j = i
            while j < n and body[j].isdigit():
                j += 1
            length = int(body[i:j])
            if length <= 0 or j + length > n:
                return None
            ident = body[j : j + length]
            i = j + length
            if ident == "_GLOBAL__N_1" or ident.startswith("_GLOBAL__N_"):
                ident = "(anonymous namespace)"
            while i < n and body[i] == "B" and i + 1 < n and body[i + 1].isdigit():
                k = i + 1
                while k < n and body[k].isdigit():
                    k += 1
                tlen = int(body[i + 1 : k])
                if tlen <= 0 or k + tlen > n:
                    return None
                ident += f"[abi:{body[k : k + tlen]}]"
                i = k + tlen
            parts.append(ident)
        elif two in ("C1", "C2", "C3"):
            cls = _strip_template_args(parts[-1]) if parts else "ctor"
            i += 2
            while i < n and body[i] == "B" and i + 1 < n and body[i + 1].isdigit():
                k = i + 1
                while k < n and body[k].isdigit():
                    k += 1
                tlen = int(body[i + 1 : k])
                if tlen <= 0 or k + tlen > n:
                    return None
                cls += f"[abi:{body[k : k + tlen]}]"
                i = k + tlen
            parts.append(cls)
        elif two in ("D0", "D1", "D2"):
            cls = _strip_template_args(parts[-1]) if parts else "dtor"
            i += 2
            parts.append("~" + cls)
        elif two in _OPERATORS:
            op = _OPERATORS[two]
            i += 2
            while i < n and body[i] == "B" and i + 1 < n and body[i + 1].isdigit():
                k = i + 1
                while k < n and body[k].isdigit():
                    k += 1
                tlen = int(body[i + 1 : k])
                if tlen <= 0 or k + tlen > n:
                    return None
                op += f"[abi:{body[k : k + tlen]}]"
                i = k + tlen
            parts.append(op)
        elif body[i] == "I":
            # Skip balanced I/N/Z/X/L/J/F...E block approximately
            depth = 1
            i += 1
            while i < n and depth > 0:
                c = body[i]
                if c.isdigit():
                    j = i
                    while j < n and body[j].isdigit():
                        j += 1
                    length = int(body[i:j])
                    if j + length > n:
                        return None
                    i = j + length
                    continue
                if c in ("I", "N", "Z", "X", "L", "J", "F"):
                    depth += 1
                elif c == "E":
                    depth -= 1
                i += 1
            if depth != 0 or not parts:
                return None
            parts[-1] = parts[-1] + "<...>"
        else:
            return None
    if not parts or i >= n or body[i] != "E":
        return None
    return "::".join(parts)


def demangle_itanium(name: str) -> str:
    """Demangle an Itanium C++ ABI name in pure Python (parameters dropped).

    Never raises; returns ``name`` unchanged if it is not a recognized mangled name.
    """
    if not name:
        return name
    if name.startswith("__Z"):
        prefix_len = 3
    elif name.startswith("_Z"):
        prefix_len = 2
    else:
        return name

    base, dot_suffix = _split_dot_suffix(name)
    body = base[prefix_len:]
    if not body:
        return name
    try:
        parser = _ItaniumParser(body)
        result = parser.parse()
        if not result:
            return name
        return result + dot_suffix
    except Exception:
        try:
            approx = _demangle_itanium_fallback_nested(body)
            if approx:
                return approx + dot_suffix
        except Exception:
            pass
        return name


# ---------------------------------------------------------------------------
# Parameter stripping / external cxxfilt batch helper
# ---------------------------------------------------------------------------

def _strip_params_from_demangled(text: str) -> str:
    """Normalize output from c++filt / llvm-cxxfilt to a qualified name without params/return type."""
    s = text.strip()
    if not s:
        return s

    # Preserve special leading prefixes ("vtable for ", "guard variable for ", etc.)
    prefix = ""
    for sp in _SPECIAL_PREFIXES:
        if s.startswith(sp):
            prefix = sp
            s = s[len(sp) :]
            break

    # Strip trailing qualifiers like " const", " volatile", " &", " &&", " noexcept"
    while True:
        changed = False
        for tail in (" const", " volatile", " noexcept", " &&", " &"):
            if s.endswith(tail):
                s = s[: -len(tail)]
                changed = True
        if not changed:
            break

    # Strip trailing parameter list "(...)" while preserving "operator()"
    if s.endswith(")") and not s.endswith("operator()"):
        depth = 0
        i = len(s) - 1
        while i >= 0:
            ch = s[i]
            if ch == ")":
                depth += 1
            elif ch == "(":
                depth -= 1
                if depth == 0:
                    s = s[:i].rstrip()
                    break
            i -= 1

    # Strip parameter lists inside local-static scopes: "foo(int, char*)::bar" -> "foo::bar"
    # while keeping "(anonymous namespace)", "(lambda...)", and "operator()".
    if "(" in s and "::" in s:
        out: List[str] = []
        i = 0
        n = len(s)
        angle = 0
        while i < n:
            ch = s[i]
            if ch == "<":
                angle += 1
                out.append(ch)
                i += 1
            elif ch == ">" and angle > 0:
                angle -= 1
                out.append(ch)
                i += 1
            elif ch == "(" and angle == 0:
                # Check if this is "(anonymous namespace)" or "(lambda...)" or "operator()"
                prev = "".join(out)
                if prev.endswith("operator"):
                    out.append(ch)
                    i += 1
                    continue
                if s[i:].startswith("(anonymous namespace)") or s[i:].startswith("(lambda") or s[i:].startswith("(unnamed"):
                    out.append(ch)
                    i += 1
                    continue
                # Find matching ')'
                depth = 1
                j = i + 1
                while j < n and depth > 0:
                    if s[j] == "(":
                        depth += 1
                    elif s[j] == ")":
                        depth -= 1
                    j += 1
                # Skip trailing " const" before "::"
                k = j
                while s[k:].startswith(" const"):
                    k += 6
                if s[k : k + 2] == "::":
                    i = k
                    continue
                out.append(s[i:j])
                i = j
            else:
                out.append(ch)
                i += 1
        s = "".join(out)

    # Strip return type before function name if present (e.g. "void std::__1::foo<int>")
    # Only when a space exists at depth 0 outside "<>", "()", and not part of "operator ...".
    if " " in s and not s.startswith("operator"):
        depth_angle = 0
        depth_paren = 0
        split_at = -1
        i = 0
        n = len(s)
        while i < n:
            ch = s[i]
            if ch == "<":
                depth_angle += 1
            elif ch == ">" and depth_angle > 0:
                depth_angle -= 1
            elif ch == "(":
                depth_paren += 1
            elif ch == ")" and depth_paren > 0:
                depth_paren -= 1
            elif ch == " " and depth_angle == 0 and depth_paren == 0:
                # Don't split right after "operator" or inside "const&" etc.
                before = s[:i]
                after = s[i + 1 :]
                if before.endswith("operator") or after.startswith("const") or after.startswith("volatile"):
                    i += 1
                    continue
                # Don't split inside "construction vtable ... -in-..."
                if "-in-" in s:
                    break
                split_at = i
            i += 1
        if split_at != -1:
            candidate = s[split_at + 1 :].lstrip()
            if candidate and not candidate.startswith(("*", "&")):
                s = candidate

    while "> >" in s:
        s = s.replace("> >", ">>")

    return prefix + s


_EXTERNAL_CXXFILT_CHECKED = False
_EXTERNAL_CXXFILT_PATH: Optional[str] = None


def _find_external_cxxfilt() -> Optional[str]:
    global _EXTERNAL_CXXFILT_CHECKED, _EXTERNAL_CXXFILT_PATH
    if not _EXTERNAL_CXXFILT_CHECKED:
        _EXTERNAL_CXXFILT_PATH = shutil.which("llvm-cxxfilt") or shutil.which("c++filt")
        _EXTERNAL_CXXFILT_CHECKED = True
    return _EXTERNAL_CXXFILT_PATH


def demangle_batch(names: Sequence[str], *, use_external: bool = True) -> List[str]:
    """Demangle a sequence of symbol names, using ONE batched cxxfilt call when available.

    Falls back to ``demangle_itanium`` when no external tool is available or for any name
    that the external tool could not demangle (e.g. dot-suffixed clones or newer C++20 forms).
    """
    if not names:
        return []

    # Deduplicate mangled candidates while preserving dot suffixes separately.
    # key: raw name -> (base, dot_suffix)
    unique_mangled: List[str] = []
    seen: Dict[str, int] = {}
    base_map: Dict[str, Tuple[str, str]] = {}
    unique_bases: List[str] = []
    base_seen: Dict[str, int] = {}

    for nm in names:
        if nm.startswith(("_Z", "__Z")):
            if nm not in seen:
                seen[nm] = len(unique_mangled)
                unique_mangled.append(nm)
                base, dot = _split_dot_suffix(nm)
                base_map[nm] = (base, dot)
                if base not in base_seen:
                    base_seen[base] = len(unique_bases)
                    unique_bases.append(base)

    resolved_bases: Dict[str, str] = {}

    if unique_bases and use_external:
        tool = _find_external_cxxfilt()
        if tool:
            payload = "\n".join(unique_bases) + "\n"
            for flags in (["-n", "-p"], ["-n"]):
                try:
                    proc = subprocess.run(
                        [tool, *flags],
                        input=payload,
                        text=True,
                        capture_output=True,
                        timeout=30,
                        check=False,
                    )
                except (OSError, subprocess.SubprocessError):
                    break
                if proc.returncode == 0:
                    lines = proc.stdout.splitlines()
                    if len(lines) == len(unique_bases):
                        for raw_base, out_line in zip(unique_bases, lines):
                            if out_line and out_line != raw_base:
                                resolved_bases[raw_base] = _strip_params_from_demangled(out_line)
                            else:
                                # Fall back to pure Python for anything cxxfilt left unchanged
                                resolved_bases[raw_base] = demangle_itanium(raw_base)
                        break

    if len(resolved_bases) < len(unique_bases):
        for raw_base in unique_bases:
            if raw_base not in resolved_bases:
                resolved_bases[raw_base] = demangle_itanium(raw_base)

    result: List[str] = []
    for nm in names:
        if nm in base_map:
            base, dot = base_map[nm]
            dem = resolved_bases.get(base, base)
            result.append(dem + dot if dem != base else nm)
        else:
            result.append(nm)
    return result


def demangle(name: str, *, use_external: bool = False) -> str:
    """Demangle a single symbol name (parameters dropped). Never raises."""
    if not name or not name.startswith(("_Z", "__Z")):
        return name
    if use_external:
        return demangle_batch([name], use_external=True)[0]
    return demangle_itanium(name)


def _last_component(demangled: str) -> Optional[str]:
    """Extract the last top-level '::'-delimited component of a demangled name.

    Returns None for non-symbol metadata prefixes ('vtable for ...', 'guard variable for ...', etc.).
    """
    for sp in _SPECIAL_PREFIXES:
        if demangled.startswith(sp):
            return None
    angle = 0
    paren = 0
    last_sep = -1
    i = 0
    n = len(demangled)
    while i < n:
        ch = demangled[i]
        if ch == "<":
            angle += 1
        elif ch == ">" and angle > 0:
            angle -= 1
        elif ch == "(":
            paren += 1
        elif ch == ")" and paren > 0:
            paren -= 1
        elif ch == ":" and angle == 0 and paren == 0 and i + 1 < n and demangled[i + 1] == ":":
            last_sep = i
            i += 2
            continue
        i += 1
    if last_sep == -1:
        return demangled
    return demangled[last_sep + 2 :]


# ---------------------------------------------------------------------------
# SymbolTable and PE/COFF loader
# ---------------------------------------------------------------------------

class SymbolTable:
    """Parsed PE/COFF symbol table with lazy name and address indexes."""

    def __init__(
        self,
        *,
        image_base: int,
        size_of_image: int,
        sections: Sequence[Section],
        raw_records: Sequence[Tuple[str, int, str, int, int, bool, int]],
        exe_path: str = "",
        use_external_demangler: bool = True,
    ) -> None:
        self.exe_path: str = exe_path
        self.image_base: int = image_base
        self.size_of_image: int = size_of_image
        self.sections: Tuple[Section, ...] = tuple(sections)
        # Each raw record: (name, address, section_name, section_number, value, is_function, storage_class)
        self._raw_records = list(raw_records)
        self._use_external_demangler = use_external_demangler

        # Lazy caches
        self._symbols: Optional[List[Symbol]] = None
        self._raw_index: Optional[Dict[str, Optional[int]]] = None
        self._demangled_index: Optional[Dict[str, Optional[int]]] = None
        self._last_comp_index: Optional[Dict[str, Optional[int]]] = None
        # Per-section sorted tables for nearest(): list of (start, end, addrs, record_indices)
        self._section_tables: Optional[List[Tuple[int, int, List[int], List[int]]]] = None

    def __len__(self) -> int:
        return len(self._raw_records)

    def _ensure_symbols(self) -> List[Symbol]:
        if self._symbols is None:
            raw_names = [r[0] for r in self._raw_records]
            demangled_names = demangle_batch(raw_names, use_external=self._use_external_demangler)
            self._symbols = [
                Symbol(
                    name=r[0],
                    demangled=dem,
                    address=r[1],
                    section=r[2],
                    section_number=r[3],
                    value=r[4],
                    is_function=r[5],
                    storage_class=r[6],
                )
                for r, dem in zip(self._raw_records, demangled_names)
            ]
        return self._symbols

    def _ensure_raw_index(self) -> Dict[str, Optional[int]]:
        if self._raw_index is None:
            idx: Dict[str, Optional[int]] = {}
            for rec in self._raw_records:
                nm, addr = rec[0], rec[1]
                prev = idx.get(nm, -1)
                if prev == -1:
                    idx[nm] = addr
                elif prev is not None and prev != addr:
                    idx[nm] = None  # ambiguous
            self._raw_index = idx
        return self._raw_index

    def _ensure_demangled_indexes(self) -> Tuple[Dict[str, Optional[int]], Dict[str, Optional[int]]]:
        if self._demangled_index is None or self._last_comp_index is None:
            syms = self._ensure_symbols()
            dem_idx: Dict[str, Optional[int]] = {}
            last_idx: Dict[str, Optional[int]] = {}
            for sym in syms:
                d = sym.demangled
                addr = sym.address
                prev = dem_idx.get(d, -1)
                if prev == -1:
                    dem_idx[d] = addr
                elif prev is not None and prev != addr:
                    dem_idx[d] = None

                comp = _last_component(d)
                if comp:
                    prev_c = last_idx.get(comp, -1)
                    if prev_c == -1:
                        last_idx[comp] = addr
                    elif prev_c is not None and prev_c != addr:
                        last_idx[comp] = None
            self._demangled_index = dem_idx
            self._last_comp_index = last_idx
        return self._demangled_index, self._last_comp_index

    def _ensure_section_tables(self) -> List[Tuple[int, int, List[int], List[int]]]:
        if self._section_tables is None:
            by_sec: Dict[int, List[int]] = {}
            for i, rec in enumerate(self._raw_records):
                sec_num = rec[3]
                if sec_num > 0:
                    by_sec.setdefault(sec_num, []).append(i)

            tables: List[Tuple[int, int, List[int], List[int]]] = []
            recs = self._raw_records
            for sec in self.sections:
                start = self.image_base + sec.virtual_address
                end = start + sec.span
                indices = by_sec.get(sec.index, [])
                if indices:
                    # Sort so that for equal addresses the best human-facing symbol is LAST
                    # (bisect_right - 1 picks the rightmost symbol at <= addr).
                    indices.sort(
                        key=lambda idx: (
                            recs[idx][1],
                            not recs[idx][0].startswith("."),
                            recs[idx][5],
                            recs[idx][6] == _IMAGE_SYM_CLASS_EXTERNAL,
                            recs[idx][0],
                        )
                    )
                    addrs = [recs[idx][1] for idx in indices]
                else:
                    addrs = []
                tables.append((start, end, addrs, indices))
            tables.sort(key=lambda t: t[0])
            self._section_tables = tables
        return self._section_tables

    def symbols(self) -> List[Symbol]:
        """Return all parsed symbols (building demangled names lazily on first call)."""
        return list(self._ensure_symbols())

    def lookup(self, name: str) -> Optional[int]:
        """Resolve a symbol name to its native address, or None if missing or ambiguous.

        Order:
        1. Exact raw (mangled or C) symbol name
        2. Exact demangled qualified name (parameters ignored)
        3. Unique match on the last component of the demangled name
        """
        if not name:
            return None

        # 1. Exact raw name
        raw_idx = self._ensure_raw_index()
        if name in raw_idx:
            return raw_idx[name]

        # 2. Exact demangled qualified name
        dem_idx, last_idx = self._ensure_demangled_indexes()
        if name in dem_idx:
            return dem_idx[name]

        # Also tolerate caller passing trailing "(...)" on a qualified name
        if name.endswith(")") and not name.endswith("operator()"):
            stripped = _strip_params_from_demangled(name)
            if stripped != name:
                if stripped in dem_idx:
                    return dem_idx[stripped]
                if stripped in last_idx:
                    return last_idx[stripped]

        # 3. Unique match on last component
        if name in last_idx:
            return last_idx[name]

        return None

    def find(self, text: str, limit: int = 50) -> List[Tuple[str, int]]:
        """Find symbols whose demangled name contains ``text`` (case-insensitive), sorted by name."""
        needle = text.lower()
        also_raw = needle.startswith("_z")
        syms = self._ensure_symbols()
        matches: List[Tuple[str, int]] = []
        for sym in syms:
            if needle in sym.demangled.lower() or (also_raw and needle in sym.name.lower()):
                matches.append((sym.demangled, sym.address))
        matches.sort(key=lambda item: (item[0], item[1]))
        if limit is not None and limit >= 0:
            return matches[:limit]
        return matches

    def nearest(self, addr: int) -> Optional[Tuple[str, int]]:
        """Return (demangled_name, offset) of the last symbol at or below ``addr`` in the same section.

        Accepts both absolute addresses and module-relative offsets (``addr < size_of_image``).
        """
        if addr < 0:
            return None
        if self.image_base > 0 and addr < self.size_of_image and addr < self.image_base:
            addr = self.image_base + addr

        for start, end, addrs, indices in self._ensure_section_tables():
            if start <= addr < end:
                if not addrs:
                    return None
                pos = bisect.bisect_right(addrs, addr) - 1
                if pos < 0:
                    return None
                rec_idx = indices[pos]
                sym_addr = addrs[pos]
                if self._symbols is not None:
                    dem = self._symbols[rec_idx].demangled
                else:
                    # Demangle only this single symbol without forcing a full-table demangle
                    dem = demangle(self._raw_records[rec_idx][0], use_external=False)
                return (dem, addr - sym_addr)
        return None


def _read_cstring(buf: bytes, offset: int) -> str:
    if offset < 0 or offset >= len(buf):
        return ""
    end = buf.find(b"\x00", offset)
    if end == -1:
        end = len(buf)
    return buf[offset:end].decode("utf-8", errors="replace")


def _load_elf64(
    fp: Any,
    exe_path: str,
    ident: bytes,
    *,
    use_external_demangler: bool = True,
) -> SymbolTable:
    """Parse ELF64 little-endian section headers and .symtab/.dynsym into a SymbolTable."""
    if len(ident) < 16 or ident[4] != 2 or ident[5] != 1:
        raise ValueError(f"Unsupported ELF format (expected 64-bit little-endian): {exe_path}")
    fp.seek(0)
    ehdr = fp.read(64)
    if len(ehdr) < 64:
        raise ValueError(f"Truncated ELF64 header: {exe_path}")
    (
        _e_ident,
        _e_type,
        _e_machine,
        _e_version,
        _e_entry,
        _e_phoff,
        e_shoff,
        _e_flags,
        _e_ehsize,
        _e_phentsize,
        _e_phnum,
        e_shentsize,
        e_shnum,
        e_shstrndx,
    ) = struct.unpack_from("<16sHHIQQQIHHHHHH", ehdr, 0)
    if e_shoff == 0 or e_shnum == 0 or e_shentsize < 64:
        raise ValueError(f"ELF has no section header table: {exe_path}")

    fp.seek(e_shoff)
    sh_bytes = fp.read(e_shnum * e_shentsize)
    if len(sh_bytes) < e_shnum * e_shentsize:
        raise ValueError(f"Truncated ELF section header table: {exe_path}")

    unpack_sh = struct.Struct("<IIQQQQIIQQ").unpack_from
    raw_shdrs = [unpack_sh(sh_bytes, i * e_shentsize) for i in range(e_shnum)]

    shstrtab = b""
    if 0 <= e_shstrndx < e_shnum:
        shstr = raw_shdrs[e_shstrndx]
        fp.seek(shstr[4])
        shstrtab = fp.read(shstr[5])

    sections: List[Section] = []
    shndx_to_sec: Dict[int, Section] = {}
    symtab_sh: Optional[Tuple[int, ...]] = None
    dynsym_sh: Optional[Tuple[int, ...]] = None

    for idx, sh in enumerate(raw_shdrs):
        sh_name, sh_type, sh_flags, sh_addr, sh_offset, sh_size, sh_link, _sh_info, _sh_align, sh_entsize = sh
        if sh_type == 2:  # SHT_SYMTAB
            symtab_sh = sh
        elif sh_type == 11:  # SHT_DYNSYM
            dynsym_sh = sh
        if (sh_flags & 0x2) and sh_size > 0:  # SHF_ALLOC
            name_str = _read_cstring(shstrtab, sh_name)
            sec = Section(
                index=len(sections) + 1,
                name=name_str,
                virtual_address=sh_addr,
                virtual_size=sh_size,
                raw_size=sh_size,
                characteristics=sh_flags,
            )
            sections.append(sec)
            shndx_to_sec[idx] = sec

    size_of_image = max((s.virtual_address + s.span for s in sections), default=0)

    records: List[Tuple[str, int, str, int, int, bool, int]] = []
    chosen_sym = symtab_sh if symtab_sh is not None else dynsym_sh
    if chosen_sym is not None:
        _, _, _, _, sym_off, sym_size, str_idx, _, _, sym_entsize = chosen_sym
        entsize = sym_entsize if sym_entsize >= 24 else 24
        strtab = b""
        if 0 <= str_idx < e_shnum:
            st_sh = raw_shdrs[str_idx]
            fp.seek(st_sh[4])
            strtab = fp.read(st_sh[5])
        fp.seek(sym_off)
        sym_bytes = fp.read(sym_size)
        unpack_sym = struct.Struct("<IBBHQQ").unpack_from
        count = len(sym_bytes) // entsize
        for i in range(count):
            st_name, st_info, _st_other, st_shndx, st_value, _st_size = unpack_sym(sym_bytes, i * entsize)
            if st_shndx == 0:  # SHN_UNDEF
                continue
            st_type = st_info & 0xF
            if st_type in (3, 4):  # STT_SECTION, STT_FILE
                continue
            name = _read_cstring(strtab, st_name)
            if not name:
                continue
            st_bind = st_info >> 4
            storage_class = _IMAGE_SYM_CLASS_EXTERNAL if st_bind in (1, 2) else _IMAGE_SYM_CLASS_STATIC
            is_function = st_type == 2  # STT_FUNC
            if st_shndx == 0xFFF1:  # SHN_ABS
                records.append((name, st_value, "ABS", _IMAGE_SYM_ABSOLUTE, st_value, is_function, storage_class))
                continue
            sec = shndx_to_sec.get(st_shndx)
            if sec is None:
                continue
            rel_val = st_value - sec.virtual_address if st_value >= sec.virtual_address else 0
            records.append((name, st_value, sec.name, sec.index, rel_val, is_function, storage_class))

    return SymbolTable(
        image_base=0,
        size_of_image=size_of_image,
        sections=sections,
        raw_records=records,
        exe_path=exe_path,
        use_external_demangler=use_external_demangler,
    )


def load(exe_path: str, *, use_external_demangler: bool = True) -> SymbolTable:
    """Parse PE/COFF or ELF64 symbol tables from ``exe_path``."""
    with open(exe_path, "rb") as fp:
        dos = fp.read(64)
        if len(dos) >= 16 and dos[:4] == b"\x7fELF":
            return _load_elf64(fp, exe_path, dos[:16], use_external_demangler=use_external_demangler)
        if len(dos) < 64 or dos[:2] != b"MZ":
            raise ValueError(f"Not a PE or ELF executable (missing MZ/ELF header): {exe_path}")
        pe_off = _UNPACK_U32(dos, 0x3C)[0]

        fp.seek(pe_off)
        pe_hdr = fp.read(24)
        if len(pe_hdr) < 24 or pe_hdr[:4] != b"PE\x00\x00":
            raise ValueError(f"Not a PE executable (missing PE signature): {exe_path}")

        (
            _machine,
            num_sections,
            _timestamp,
            sym_table_off,
            num_symbols,
            opt_hdr_size,
            _characteristics,
        ) = _UNPACK_COFF_HDR(pe_hdr, 4)

        opt_hdr = fp.read(opt_hdr_size) if opt_hdr_size > 0 else b""
        if len(opt_hdr) < opt_hdr_size:
            raise ValueError(f"Truncated PE optional header: {exe_path}")

        image_base = 0
        size_of_image = 0
        if opt_hdr_size >= 2:
            magic = struct.unpack_from("<H", opt_hdr, 0)[0]
            if magic == _PE32PLUS_MAGIC:
                if opt_hdr_size >= 32:
                    image_base = struct.unpack_from("<Q", opt_hdr, 24)[0]
                if opt_hdr_size >= 60:
                    size_of_image = _UNPACK_U32(opt_hdr, 56)[0]
            elif magic == _PE32_MAGIC:
                if opt_hdr_size >= 32:
                    image_base = _UNPACK_U32(opt_hdr, 28)[0]
                if opt_hdr_size >= 60:
                    size_of_image = _UNPACK_U32(opt_hdr, 56)[0]
            else:
                raise ValueError(f"Unsupported PE optional header magic 0x{magic:x}: {exe_path}")

        sec_bytes = fp.read(num_sections * 40)
        if len(sec_bytes) < num_sections * 40:
            raise ValueError(f"Truncated PE section table: {exe_path}")

        raw_sym_bytes = b""
        str_table = b""
        if sym_table_off > 0 and num_symbols > 0:
            fp.seek(0, os.SEEK_END)
            file_size = fp.tell()
            sym_bytes_len = num_symbols * 18
            if sym_table_off + sym_bytes_len <= file_size:
                fp.seek(sym_table_off)
                raw_sym_bytes = fp.read(sym_bytes_len)
                str_off = sym_table_off + sym_bytes_len
                if str_off + 4 <= file_size:
                    size_bytes = fp.read(4)
                    if len(size_bytes) == 4:
                        str_size = _UNPACK_U32(size_bytes, 0)[0]
                        if 4 <= str_size <= file_size - str_off:
                            str_table = size_bytes + fp.read(str_size - 4)

    # Parse sections (resolving /<offset> long section names from string table)
    sections: List[Section] = []
    for idx in range(num_sections):
        raw_name, vsize, vaddr, rsize, _rptr, _rel, _ln, _nrel, _nln, chars = _UNPACK_SEC_HDR(
            sec_bytes, idx * 40
        )
        name_str = raw_name.rstrip(b"\x00").decode("utf-8", errors="replace")
        if name_str.startswith("/") and name_str[1:].isdigit() and str_table:
            name_str = _read_cstring(str_table, int(name_str[1:]))
        sections.append(
            Section(
                index=idx + 1,
                name=name_str,
                virtual_address=vaddr,
                virtual_size=vsize,
                raw_size=rsize,
                characteristics=chars,
            )
        )

    if size_of_image == 0 and sections:
        size_of_image = max(s.virtual_address + s.span for s in sections)

    # Parse COFF symbol records
    records: List[Tuple[str, int, str, int, int, bool, int]] = []
    i = 0
    total_syms = len(raw_sym_bytes) // 18
    sec_count = len(sections)
    while i < total_syms:
        off = i * 18
        value, sec_num, sym_type, storage_class, num_aux = _UNPACK_SYM_TAIL(raw_sym_bytes, off + 8)
        i += 1 + num_aux

        if storage_class in _SKIP_STORAGE_CLASSES:
            continue
        if sec_num == _IMAGE_SYM_UNDEFINED or sec_num == _IMAGE_SYM_DEBUG:
            continue
        if sec_num != _IMAGE_SYM_ABSOLUTE and not (1 <= sec_num <= sec_count):
            continue

        raw_name = raw_sym_bytes[off : off + 8]
        if raw_name[:4] == b"\x00\x00\x00\x00":
            str_idx = _UNPACK_U32(raw_name, 4)[0]
            name = _read_cstring(str_table, str_idx)
        else:
            name = raw_name.rstrip(b"\x00").decode("utf-8", errors="replace")

        if not name:
            continue

        if sec_num == _IMAGE_SYM_ABSOLUTE:
            address = value
            sec_name = "ABS"
        else:
            sec = sections[sec_num - 1]
            # Skip COFF section definition symbols (STATIC, value 0, aux record or matching section name)
            if (
                storage_class == _IMAGE_SYM_CLASS_STATIC
                and value == 0
                and sym_type == 0
                and name == sec.name
            ):
                continue
            address = image_base + sec.virtual_address + value
            sec_name = sec.name

        is_function = (sym_type & _IMAGE_SYM_DTYPE_MASK) == _IMAGE_SYM_DTYPE_FUNCTION
        records.append((name, address, sec_name, sec_num, value, is_function, storage_class))

    return SymbolTable(
        image_base=image_base,
        size_of_image=size_of_image,
        sections=sections,
        raw_records=records,
        exe_path=exe_path,
        use_external_demangler=use_external_demangler,
    )


# ---------------------------------------------------------------------------
# PS3-address tag scanner
# ---------------------------------------------------------------------------

@dataclass(frozen=True)
class TagEntry:
    """A source-code PS3 address or SDK tag."""

    game: str                 # "gow1", "gow2", "gamesel", or "sdk"
    ps3_addr: Optional[int]   # PS3 address, or None for @sdk tags
    file: str
    line: int
    function: str             # unqualified C++ function/global name (best effort)
    qualified_name: str = ""  # namespace-qualified C++ name when known
    kind: str = "gow"         # "gow", "inline", "open", "twin", "lib", "sdk"
    tag_name: Optional[str] = None  # library / SDK symbol name on @lib or @sdk tags


_TAG_RE = re.compile(
    r"@lib\s+(gow1|gow2|gamesel)(?:-(open))?\s+([0-9a-fA-F]{6,8})(?:\s+([A-Za-z_][\w]*))?"
    r"|@(gow1|gow2|gamesel)(?:-(inline|open|twin))?\s+([0-9a-fA-F]{6,8})"
    r"|@sdk\s+([A-Za-z_][\w]*)"
)

_NS_OPEN_RE = re.compile(r"\bnamespace(?:\s+([A-Za-z_][\w:]*))?\s*\{")
_FUNC_DECL_RE = re.compile(r"([~A-Za-z_][\w:]*)\s*\(")
_GLOBAL_DECL_RE = re.compile(
    r"^(?:[\w:<>,\s\*&]+?)\b([A-Za-z_]\w*)\s*(?:\[[^\]]*\])?\s*(?:=.*|;)"
)
_CONTROL_KEYWORDS = frozenset((
    "if", "for", "while", "switch", "return", "catch", "sizeof", "alignof",
    "alignas", "decltype", "static_assert", "GOWC_OFFSET", "GOWC_SIZE", "GOWC_PICK",
    "__attribute__", "defined",
))

_KIND_PRIORITY = {
    "gow": 0,
    "sdk": 1,
    "lib": 2,
    "twin": 3,
    "open": 4,
    "inline": 5,
}


def _parse_ps3_addr(addr: Union[int, str]) -> int:
    if isinstance(addr, int):
        return addr
    s = addr.strip()
    if s.startswith(("0x", "0X")):
        return int(s, 16)
    return int(s, 16)


class TagIndex:
    """In-memory index of source comment tags mapping PS3 addresses <-> C++ functions."""

    def __init__(self, entries: Sequence[TagEntry]) -> None:
        self.entries: List[TagEntry] = list(entries)
        self._by_ps3: Dict[Tuple[str, int], List[TagEntry]] = {}
        self._by_function: Dict[str, List[TagEntry]] = {}
        self._by_sdk: Dict[str, List[TagEntry]] = {}

        for entry in self.entries:
            if entry.ps3_addr is not None:
                self._by_ps3.setdefault((entry.game.lower(), entry.ps3_addr), []).append(entry)
            if entry.game == "sdk" and entry.tag_name:
                self._by_sdk.setdefault(entry.tag_name, []).append(entry)

            keys = set()
            if entry.function:
                keys.add(entry.function)
            if entry.qualified_name:
                keys.add(entry.qualified_name)
            if entry.game == "sdk" and entry.tag_name:
                keys.add(entry.tag_name)
            for k in keys:
                self._by_function.setdefault(k, []).append(entry)

    def __len__(self) -> int:
        return len(self.entries)

    def by_ps3(self, game: str, addr: Union[int, str]) -> List[TagEntry]:
        """Return all TagEntry records for (game, ps3_addr)."""
        return list(self._by_ps3.get((game.lower(), _parse_ps3_addr(addr)), ()))

    def by_function(self, name: str) -> List[TagEntry]:
        """Return all TagEntry records associated with a C++ function (bare or qualified) or SDK name."""
        return list(self._by_function.get(name, ()))

    def by_sdk(self, sdk_name: str) -> List[TagEntry]:
        """Return all @sdk TagEntry records for ``sdk_name``."""
        return list(self._by_sdk.get(sdk_name, ()))


def _strip_cpp_strings(code: str) -> str:
    """Quickly blank out quoted string/char literals so braces inside them are ignored."""
    if '"' not in code and "'" not in code:
        return code
    out: List[str] = []
    i = 0
    n = len(code)
    while i < n:
        ch = code[i]
        if ch in ('"', "'"):
            q = ch
            i += 1
            while i < n:
                if code[i] == "\\":
                    i += 2
                    continue
                if code[i] == q:
                    i += 1
                    break
                i += 1
            out.append(" ")
        else:
            out.append(ch)
            i += 1
    return "".join(out)


def _extract_decl_name(lines: List[str], start_idx: int, same_line_code: str) -> str:
    """Best-effort extraction of the C++ function or global name for a tag at ``start_idx``."""
    stripped_same = same_line_code.strip()
    if stripped_same:
        m = _GLOBAL_DECL_RE.match(stripped_same)
        if m and m.group(1) not in _CONTROL_KEYWORDS:
            return m.group(1)
        # Could also be an inline one-line function definition with a trailing tag comment
        m_fn = _FUNC_DECL_RE.search(stripped_same)
        if m_fn:
            ident = m_fn.group(1)
            if ident.split("::")[-1] not in _CONTROL_KEYWORDS:
                return ident

    # Skip continuation comment lines and blank lines to find the declaration after the comment block.
    n = len(lines)
    j = start_idx + 1
    while j < n:
        s = lines[j].strip()
        if not s or s.startswith("//") or s.startswith("/*") or s.startswith("*"):
            j += 1
            continue
        break

    # Inspect up to a few code lines (skipping template<...>, attributes, preprocessor guards)
    buf = ""
    checked = 0
    while j < n and checked < 6:
        raw = lines[j]
        j += 1
        code = raw.split("//", 1)[0].strip()
        if not code:
            continue
        if code.startswith("#"):
            continue
        if code.startswith("[[") and code.endswith("]]"):
            continue
        if code.startswith("template") and "(" not in code and ";" not in code:
            continue
        if code in ('extern "C"', 'extern "C" {'):
            continue
        checked += 1
        buf = f"{buf} {code}" if buf else code

        # Check for function signature first: identifier before the first '('
        paren = buf.find("(")
        semi = buf.find(";")
        eq = buf.find("=")
        if paren != -1 and (semi == -1 or paren < semi) and (eq == -1 or paren < eq):
            # Handle operator(...) cleanly
            op_m = re.search(r"\b(operator\s*(?:\(\)|\[\]|[^\s(]+))\s*\(", buf)
            if op_m:
                return re.sub(r"\s+", " ", op_m.group(1)).replace("operator ()", "operator()").replace("operator []", "operator[]")
            m = _FUNC_DECL_RE.search(buf)
            if m:
                ident = m.group(1)
                if ident.split("::")[-1] not in _CONTROL_KEYWORDS:
                    return ident
            return ""
        if semi != -1 or eq != -1:
            m = _GLOBAL_DECL_RE.match(buf)
            if m and m.group(1) not in _CONTROL_KEYWORDS:
                return m.group(1)
            return ""
    return ""


def _scan_file_tags(path: str, out: List[TagEntry]) -> None:
    try:
        with open(path, "r", encoding="utf-8", errors="replace") as fp:
            text = fp.read()
    except OSError:
        return

    # Fast reject: files with no '@' cannot contain any tags
    if "@" not in text:
        return

    lines = text.splitlines()
    ns_stack: List[Tuple[str, int]] = []
    brace_depth = 0
    in_block_comment = False

    for idx, line in enumerate(lines):
        # Quick comment split (good enough for C++ source here)
        cmt_idx = line.find("//")
        code_part = line[:cmt_idx] if cmt_idx != -1 else line
        comment_part = line[cmt_idx:] if cmt_idx != -1 else ""

        # Maintain rough block-comment state for brace counting
        if in_block_comment:
            end_bc = code_part.find("*/")
            if end_bc == -1:
                code_part = ""
            else:
                code_part = code_part[end_bc + 2 :]
                in_block_comment = False
        while "/*" in code_part:
            start_bc = code_part.find("/*")
            end_bc = code_part.find("*/", start_bc + 2)
            if end_bc == -1:
                code_part = code_part[:start_bc]
                in_block_comment = True
                break
            code_part = code_part[:start_bc] + " " + code_part[end_bc + 2 :]

        # Check tags in the // comment on this line
        if comment_part and "@" in comment_part:
            matches = list(_TAG_RE.finditer(comment_part))
            if matches:
                decl = _extract_decl_name(lines, idx, code_part)
                ns_prefix = "::".join(part for part, _ in ns_stack)
                if decl:
                    bare_fn = decl.split("::")[-1]
                    qual_fn = decl if "::" in decl or not ns_prefix else f"{ns_prefix}::{decl}"
                else:
                    bare_fn = ""
                    qual_fn = ""

                lineno = idx + 1
                for m in matches:
                    if m.group(1):
                        # @lib gow1|gow2|gamesel[-open] ADDR [name]
                        game = m.group(1)
                        kind = "open" if m.group(2) else "lib"
                        addr = int(m.group(3), 16)
                        tname = m.group(4)
                    elif m.group(5):
                        # @gow1|gow2|gamesel[-inline|-open|-twin] ADDR
                        game = m.group(5)
                        kind = m.group(6) or "gow"
                        addr = int(m.group(7), 16)
                        tname = None
                    else:
                        # @sdk NAME
                        game = "sdk"
                        kind = "sdk"
                        addr = None
                        tname = m.group(8)
                    out.append(
                        TagEntry(
                            game=game,
                            ps3_addr=addr,
                            file=path,
                            line=lineno,
                            function=bare_fn or (tname or ""),
                            qualified_name=qual_fn or bare_fn or (tname or ""),
                            kind=kind,
                            tag_name=tname,
                        )
                    )

        # Update namespace stack from code_part
        if "{" in code_part or "}" in code_part:
            clean = _strip_cpp_strings(code_part)
            ns_match = _NS_OPEN_RE.search(clean) if "namespace" in clean else None
            opens = clean.count("{")
            closes = clean.count("}")
            if ns_match and opens > 0:
                ns_name = ns_match.group(1) or "(anonymous namespace)"
                # Brace depth right after opening this namespace
                prefix_before = clean[: ns_match.end()]
                ns_depth = brace_depth + prefix_before.count("{") - prefix_before.count("}")
                ns_stack.append((ns_name, ns_depth))
            brace_depth += opens - closes
            if brace_depth < 0:
                brace_depth = 0
            while ns_stack and brace_depth < ns_stack[-1][1]:
                ns_stack.pop()


def scan_tags(src_root: str) -> TagIndex:
    """Walk ``src_root`` for .cpp/.h/.inc files and index all PS3 address and SDK tags."""
    entries: List[TagEntry] = []
    exts = (".cpp", ".h", ".inc")
    for dirpath, dirnames, filenames in os.walk(src_root):
        dirnames.sort()
        filenames.sort()
        for fn in filenames:
            if fn.endswith(exts):
                _scan_file_tags(os.path.join(dirpath, fn), entries)
    return TagIndex(entries)


def ps3_to_native(
    tags: TagIndex,
    table: SymbolTable,
    game: str,
    ps3_addr: Union[int, str],
) -> Optional[int]:
    """Resolve a PS3 address for ``game`` to its native address in ``table`` via source tags."""
    addr_int = _parse_ps3_addr(ps3_addr)
    entries = tags.by_ps3(game, addr_int)
    if entries:
        entries.sort(key=lambda e: _KIND_PRIORITY.get(e.kind, 9))
        for entry in entries:
            for candidate in (entry.qualified_name, entry.function, entry.tag_name):
                if candidate:
                    found = table.lookup(candidate)
                    if found is not None:
                        return found

    # Fallback for untagged placeholder globals / stubs (g_XXXXXXXX / fn_XXXXXXXX)
    for prefix in ("g_", "fn_"):
        found = table.lookup(f"{prefix}{addr_int:08x}")
        if found is not None:
            return found

    return None


# ---------------------------------------------------------------------------
# Address expression parsing & resolution
# ---------------------------------------------------------------------------

_ADDR_OFFSET_RE = re.compile(r"^(.*?)\s*([+-])\s*(0[xX][0-9a-fA-F]+|\d+)$")


def parse_address_spec(spec: Union[int, str]) -> Tuple[Union[int, str], int]:
    """Split an int, numeric string, or ``symbol[+/-offset]`` into ``(base, offset)``.

    Accepted forms include ``int``, ``"0x10a4f000"``, ``"1234"``,
    ``"0x10a4f000+0x10"``, ``"symbol"``, ``"symbol+0x5c"``, ``"symbol-4"``,
    and ``"ns::symbol+8"``. Raises ``ValueError`` for malformed or negative
    addresses.
    """
    if isinstance(spec, bool):
        raise ValueError("address must not be a boolean")
    if isinstance(spec, int):
        if spec < 0:
            raise ValueError(f"address must be non-negative: {spec}")
        return spec, 0
    if not isinstance(spec, str) or not spec.strip():
        raise ValueError(f"invalid address: {spec!r}")

    text = spec.strip()
    base_str, offset = text, 0
    m = _ADDR_OFFSET_RE.match(text)
    if m and m.group(1).strip():
        base_str = m.group(1).strip()
        offset = (1 if m.group(2) == "+" else -1) * int(m.group(3), 0)

    if base_str.isascii():
        try:
            base_int = int(base_str, 0)
        except ValueError:
            # Reject clearly malformed numeric literals (e.g. "0xZZZ", "123abc",
            # "0x10+foo", "-abc") instead of treating them as symbol names.
            if base_str[0].isdigit() or base_str[0] in "+-":
                raise ValueError(f"invalid address: {spec!r}") from None
        else:
            if base_int < 0 or base_int + offset < 0:
                raise ValueError(f"negative resolved address: {spec!r}")
            return base_int, offset

    return base_str, offset


def resolve_address(
    spec: Union[int, str],
    get_table: Callable[[], SymbolTable],
) -> int:
    """Resolve an address spec to a non-negative integer address.

    ``get_table`` is called lazily only when a symbol lookup is required.
    Raises ``ValueError`` for malformed/negative specs and
    ``LookupError("unknown symbol: NAME")`` when a symbol cannot be found.
    """
    base, offset = parse_address_spec(spec)
    if isinstance(base, str):
        resolved = get_table().lookup(base)
        if resolved is None:
            raise LookupError(f"unknown symbol: {base}")
        base = resolved
    addr = base + offset
    if addr < 0:
        raise ValueError(f"negative resolved address: {spec!r}")
    return addr


# ---------------------------------------------------------------------------
# CLI
# ---------------------------------------------------------------------------

def _parse_addr_arg(raw: str) -> int:
    s = raw.strip()
    if not s:
        raise ValueError(f"invalid address: {raw!r}")
    m = _ADDR_OFFSET_RE.match(s)
    if m and m.group(1).strip():
        left = m.group(1).strip()
        sign = 1 if m.group(2) == "+" else -1
        right = int(m.group(3), 0)
        if left.isascii():
            try:
                base = int(left, 0)
            except ValueError:
                base = None
            if base is not None:
                addr = base + sign * right
                if addr < 0:
                    raise ValueError(f"negative address: {raw!r}")
                return addr
        # Module+offset form (e.g. "gow1.exe+0x1120"): keep the module-relative offset.
        if sign > 0:
            return right
        raise ValueError(f"invalid address: {raw!r}")
    if not s.isascii():
        raise ValueError(f"invalid address: {raw!r}")
    addr = int(s, 0)
    if addr < 0:
        raise ValueError(f"negative address: {raw!r}")
    return addr


def main(argv: Optional[Sequence[str]] = None) -> int:
    parser = argparse.ArgumentParser(
        description="Inspect PE/COFF symbols and PS3 address tags for gow1.exe / gow2.exe."
    )
    parser.add_argument("exe", help="Path to PE executable (e.g. gow1.exe)")
    parser.add_argument("name", nargs="?", help="Symbol name to look up")
    parser.add_argument("--find", metavar="TEXT", help="Case-insensitive substring search")
    parser.add_argument("--limit", type=int, default=50, help="Max results for --find (default: 50)")
    parser.add_argument("--addr", metavar="ADDR", help="Address or module+offset to resolve via nearest()")
    parser.add_argument("--tags", metavar="SRC_ROOT", help="Source tree root to scan for PS3 address tags")
    parser.add_argument("--ps3", metavar="GAME:ADDR", help="PS3 game:hexaddr (e.g. gow1:001bd760) to resolve")
    parser.add_argument("--no-cxxfilt", action="store_true", help="Force pure-Python demangler")
    args = parser.parse_args(argv)

    table = load(args.exe, use_external_demangler=not args.no_cxxfilt)

    if args.ps3:
        if not args.tags:
            parser.error("--ps3 requires --tags SRC_ROOT")
        if ":" not in args.ps3:
            parser.error("--ps3 must be GAME:ADDR (e.g. gow1:001bd760)")
        game, raw_addr = args.ps3.split(":", 1)
        ps3_int = _parse_ps3_addr(raw_addr)
        tag_index = scan_tags(args.tags)
        native = ps3_to_native(tag_index, table, game, ps3_int)
        matching_tags = [
            {
                "game": e.game,
                "ps3_addr": f"0x{e.ps3_addr:08x}" if e.ps3_addr is not None else None,
                "file": e.file,
                "line": e.line,
                "function": e.function,
                "qualified_name": e.qualified_name,
                "kind": e.kind,
                "tag_name": e.tag_name,
            }
            for e in tag_index.by_ps3(game, ps3_int)
        ]
        out = {
            "game": game,
            "ps3_addr": f"0x{ps3_int:08x}",
            "native_addr": f"0x{native:x}" if native is not None else None,
            "tags": matching_tags,
        }
        print(json.dumps(out, indent=2))
        return 0 if native is not None else 1

    if args.find is not None:
        matches = table.find(args.find, limit=args.limit)
        out = {
            "query": args.find,
            "count": len(matches),
            "matches": [{"name": nm, "address": f"0x{a:x}"} for nm, a in matches],
        }
        print(json.dumps(out, indent=2))
        return 0

    if args.addr is not None:
        addr_int = _parse_addr_arg(args.addr)
        res = table.nearest(addr_int)
        if res is None:
            out = {"query": args.addr, "symbol": None, "offset": None}
            print(json.dumps(out, indent=2))
            return 1
        sym_name, offset = res
        out = {
            "query": args.addr,
            "symbol": sym_name,
            "offset": offset,
            "offset_hex": f"0x{offset:x}",
        }
        print(json.dumps(out, indent=2))
        return 0

    if args.name is not None:
        addr = table.lookup(args.name)
        out = {
            "name": args.name,
            "address": f"0x{addr:x}" if addr is not None else None,
        }
        print(json.dumps(out, indent=2))
        return 0 if addr is not None else 1

    # Default: exe summary
    out = {
        "exe": args.exe,
        "image_base": f"0x{table.image_base:x}",
        "size_of_image": f"0x{table.size_of_image:x}",
        "symbol_count": len(table),
        "sections": [
            {
                "index": s.index,
                "name": s.name,
                "virtual_address": f"0x{s.virtual_address:x}",
                "virtual_size": f"0x{s.virtual_size:x}",
            }
            for s in table.sections
        ],
    }
    print(json.dumps(out, indent=2))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
