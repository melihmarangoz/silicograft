"""Reader of core/src/params.def, the one definition of the runtime parameters of core/src (stdlib only).

Copyright 2026 Melih Marangoz. Part of SilicoGraft; GNU AGPL-3.0 (see LICENSE and NOTICE).

Used by core/tools/gen_params_doc.py (core/PARAMETERS.md) and core/tests/test_params.py. Each SG_PARAM(name, type, default, min, max, group, "meaning") line becomes a dict with
those keys; min and max are floats, None for SG_ANY, and min is the string "> 0" for SG_POS. A bound that is a
C++ name (NUMBER_ITERATIONS) stays a string.
"""
import os

CORE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
DEF = os.path.join(CORE, "src", "params.def")
TYPES = ("int", "double", "string")
GROUPS = ("core", "mech", "cell", "socket", "graft", "l2a", "l2b", "sig", "ocl", "mac", "gf", "ct")


def split_args(s):
    """Top-level comma split of a macro argument list (commas inside quotes or parentheses do not split)."""
    out, cur, depth, quote, esc = [], "", 0, False, False
    for ch in s:
        if quote:
            cur += ch
            if esc:
                esc = False
            elif ch == "\\":
                esc = True
            elif ch == '"':
                quote = False
            continue
        if ch == '"':
            quote = True
        elif ch == "(":
            depth += 1
        elif ch == ")":
            depth -= 1
        elif ch == "," and depth == 0:
            out.append(cur.strip())
            cur = ""
            continue
        cur += ch
    out.append(cur.strip())
    return out


def c_string(tok):
    """The value of a C string literal (only the escapes params.def uses: \\" and \\\\)."""
    assert tok.startswith('"') and tok.endswith('"'), tok
    return tok[1:-1].replace('\\"', '"').replace("\\\\", "\\")


def bound(tok):
    if tok == "SG_ANY":
        return None
    if tok == "SG_POS":
        return "> 0"
    try:
        return float(tok)
    except ValueError:
        return tok  # a C++ constant, e.g. NUMBER_ITERATIONS


def load(path=DEF):
    params, seen = [], set()
    for no, line in enumerate(open(path, encoding="utf-8"), 1):
        s = line.strip()
        if not s.startswith("SG_PARAM("):
            continue
        assert s.endswith(")"), f"{path}:{no}: one SG_PARAM per line, ending with ')'"
        a = split_args(s[len("SG_PARAM("):-1])
        assert len(a) == 7, f"{path}:{no}: SG_PARAM needs 7 arguments, has {len(a)}"
        name, typ, dflt, lo, hi, group, doc = a
        assert typ in TYPES, f"{path}:{no}: type {typ}"
        assert group in GROUPS, f"{path}:{no}: group {group}"
        assert name not in seen, f"{path}:{no}: {name} defined twice"
        seen.add(name)
        params.append({"name": name, "type": typ, "default": dflt, "min": bound(lo) if typ != "string" else None,
                       "max": bound(hi) if typ != "string" else None, "group": group, "doc": c_string(doc),
                       "line": no})
    return params


def by_name(path=DEF):
    return {p["name"]: p for p in load(path)}


def in_range(p, v):
    """True if the number v is inside the bounds of p (a C++-named bound is not checked here)."""
    lo, hi = p["min"], p["max"]
    if lo == "> 0":
        if not v > 0:
            return False
    elif isinstance(lo, float) and v < lo:
        return False
    if isinstance(hi, float) and v > hi:
        return False
    return True
