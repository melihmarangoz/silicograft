#!/usr/bin/env python3
"""Proof that the table-driven parameter reader of core/src (params.def) behaves like the hand-written one.

Copyright 2026 Melih Marangoz. Part of SilicoGraft; GNU AGPL-3.0 (see LICENSE and NOTICE).

Builds core/tests/params_harness.cpp twice per build variant: with the hand-written reader kept in
core/tests/reference_reader/ (Params.cpp + header.h as they were before params.def) and with the current core/src. No
mesh, no model run, no git history. Both load the same decks:
  - synthetic: no params.txt, empty, comments, every key once, each key alone off its default, at and beyond
    each bound, malformed lines (unknown key, missing or bad value, duplicate key, token after the value, CRLF)
  - every committed params.txt and params_used.txt (git ls-files) and core/presets/*.txt
  - every row of the committed design CSVs (dental/hong/results/*/sets), written as
    dental/tools/run_sets.py writes a deck
  - the case lists of core/regression/run_regression.sh
and the records (verdict, stdout, stderr, params_used.txt, every field with its type and exact bits) are compared.
Allowed differences, and only these: the new log line names params_full.txt; a dental params_used.txt without
the default line "fe_every 3" (byte identity with the legacy dental/src, 2026-11-29); new warnings for a duplicate key or
a token after the value; a new range error (params.def) for a deck the old code accepted. A committed or generated
deck must never be rejected by the new code alone. A deck that sets a key added after the reference reader (stage B and
later) cannot be compared with it: only the current build loads it, and a preset must be accepted. The current build also loads its own params_full.txt again
(round trip: same fields, same file).

Also checked: the field names of the old reader = params.def; params_full.txt of an empty deck = the committed
snapshots core/tests/params_defaults/<model>.txt (--update rewrites them).
Usage: core/tests/test_params.py [--update] [--keep] [--quick]   (--quick: synthetic decks and presets only)
"""
import argparse
import concurrent.futures as cf
import csv
import glob
import io
import os
import re
import shutil
import subprocess
import sys
import tempfile

T = os.path.dirname(os.path.abspath(__file__))
CORE = os.path.dirname(T)
REPO = os.path.dirname(CORE)
SRC = os.path.join(CORE, "src")
sys.path.insert(0, os.path.join(CORE, "tools"))
import params_table  # noqa: E402

REF_DIR = os.path.join(T, "reference_reader")  # the hand-written reader (its README.md)
SNAP = os.path.join(T, "params_defaults")

# a dental mesh header (constants only; the Hong dog socket of dental/hong/results/m1/mesh/m08) and a long-bone one
MESH_DENTAL = """constexpr int NUMBER_NODES = 7368;
constexpr int NUMBER_ELEMS = 521;
constexpr int LATTICE_X = 43;
constexpr int LATTICE_Y = 43;
constexpr int LATTICE_Z = 92;
constexpr float LATTICE_ORIGIN_X = -2.1f;
constexpr float LATTICE_ORIGIN_Y = -2.1f;
constexpr float LATTICE_ORIGIN_Z = -8.85f;
constexpr float BLOCK_LENGTH_X = 10.0f;
constexpr float SOCKET_Z_APEX = -8.5f;
constexpr int SECTION_J = 21;
"""
MESH_LB = "constexpr int NUMBER_NODES = 1000;\nconstexpr int NUMBER_ELEMS = 500;\n"

# build variants: (model, name, g++ flags); the first of each model is the default build (snapshots)
VARIANTS = [
    ("dental", "d_default", []),
    ("dental", "d_n400", ["-DNUMBER_ITERATIONS_OVERRIDE=400"]),
    ("dental", "d_upstream", ["-DSG_UPSTREAM_COUNTING"]),
    ("dental", "d_flags", ["-DCLAES_HEIGELE_BASMA_POZITIF", "-DFORCE_STIMULUS=2", "-DSG_COVER_GUIDES",
                           "-DRAW_WRITE_INTERVAL=1", "-DFARFIELD_STRAIN=1.5e-4", "-DSEED_FRACTION=0.2",
                           "-DLINING_VOXELS=3"]),
    ("long_bone", "lb_default", []),
    ("long_bone", "lb_n400", ["-DNUMBER_ITERATIONS_OVERRIDE=400"]),
    ("long_bone", "lb_flags", ["-DCLAES_HEIGELE_BASMA_POZITIF", "-DSG_LB_CELL=0.2", "-DRAW_WRITE_INTERVAL=1"]),
]

NEW_LOG = "(values in params_used.txt, every key in params_full.txt)"
OLD_LOG = "(all values in params_used.txt)"
RE_TRAIL = re.compile(r"^(WARNING|ERROR): .* line \d+: '.*' after the value of '\w+' is not read$")
RE_DUP = re.compile(r"^(WARNING|ERROR): .* line \d+: '\w+' was already set on line \d+( \(the last value is used\))?$")
RE_RANGE = re.compile(r"^ERROR: \w+ .* must be .* \(core/src/params.def, core/PARAMETERS.md\)$")


def run(cmd, **kw):
    return subprocess.run(cmd, check=True, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, **kw).stdout


# ------------------------------------------------------------------------------------------------ decks
class Decks:
    def __init__(self, folder):
        self.folder = folder
        self.items = []  # (path, kind, source, expect)
        os.makedirs(folder, exist_ok=True)

    def add(self, text, kind, source, expect="same"):
        p = os.path.join(self.folder, f"{len(self.items):06d}.txt")
        with open(p, "w", newline="") as f:
            f.write(text)
        self.items.append((p, kind, source, expect))

    def add_none(self):
        self.items.append(("-", "synthetic", "no params.txt", "same"))


def fmt(v):
    if isinstance(v, float):
        return repr(v)
    return str(v)


def default_values(model):
    """{name: value text} of the committed snapshot (params_full.txt of an empty deck) of one model."""
    path = os.path.join(SNAP, f"{model}.txt")
    out = {}
    if not os.path.exists(path):
        return out
    for line in open(path):
        if line.startswith("# ") and line.rstrip().endswith("(empty)"):
            out[line.split()[1]] = ""
        elif not line.startswith("#") and line.strip():
            k, v = line.split(None, 1)
            out[k] = v.strip()
    return out


def synthetic(d, old_keys, table):
    d.add_none()
    d.add("", "synthetic", "empty file")
    d.add("# only a comment\n\n#late_factor 0.3\n", "synthetic", "comments and a blank line")
    for model in ("dental", "long_bone"):
        dv = default_values(model)
        if dv:
            d.add("".join(f"{k} {dv[k]}\n" for k in old_keys if dv.get(k, "") != ""), "synthetic",
                  f"every key once at its {model} default")
    d.add("model dental\n", "synthetic", "model dental")
    d.add("model long_bone\n", "synthetic", "model long_bone")
    d.add("model 1\n", "synthetic", "model 1")
    d.add("model 0\n", "synthetic", "model 0")
    d.add("model sheep\n", "synthetic", "model sheep")
    d.add("model\n", "synthetic", "model without value")
    d.add("model dental\nmodel dental\n", "synthetic", "model twice (other model: mismatch first)", "any")
    d.add("frobnicate 1\n", "synthetic", "unknown key")
    d.add("late_factor\n", "synthetic", "missing value")
    d.add("late_factor abc\n", "synthetic", "bad value")
    d.add("  late_factor 0.3\n", "synthetic", "leading spaces")
    d.add("late_factor\t0.3\n", "synthetic", "tab")
    d.add("late_factor 0.3\r\nactivity_days 20\r\n", "synthetic", "CRLF")
    d.add("   \n", "synthetic", "line of spaces")
    d.add("late_factor 0.3 # hand fit\n", "synthetic", "trailing comment", "warn_trail")
    d.add("msc_jumps 7.5\n", "synthetic", "int key with a fraction", "warn_trail")
    d.add("activity_days 1e3\n", "synthetic", "int key with an exponent", "warn_trail")
    d.add("bc_file a.inp b.inp\n", "synthetic", "two file names", "warn_trail")
    d.add("late_factor 0.3\nlate_factor 0.4\n", "synthetic", "duplicate key", "warn_dup")
    d.add("counting 3\n", "synthetic", "counting 3 (old check)")
    d.add("iterations 0\n", "synthetic", "iterations 0 (old check)")
    d.add("iterations 100000\n", "synthetic", "iterations 100000 (old check)")
    d.add("fe_every 0\n", "synthetic", "fe_every 0 (old check)")
    d.add("raw_interval 0\n", "synthetic", "raw_interval 0 (old check)")
    d.add("sig_vegf 1\n", "synthetic", "sig_vegf without sig_o2 (old check)")
    d.add("sig_o2 1\nsig_vegf 1\nang_mode 1\nang_gate 1\nvessel_mode 1\n", "synthetic", "two vessel gates (old check)")
    d.add("sig_o2 1\nsig_vegf 1\nang_mode 1\no2_osteo_gate 1\no2_chondro 1\no2_death 1\nang_gate 1\nang_guides 1\n"
          "ang_msc 0.05\n", "synthetic", "every stage-A switch")
    d.add("sig_o2 1\nsig_h -1\n", "synthetic", "sig_h -1 (old check)")
    d.add("sig_o2 1\nsig_tol 0\n", "synthetic", "sig_tol 0 (old check)")
    d.add("turnover_mode 1\n", "synthetic", "turnover_mode 1 (long bone: warning)")
    d.add("granule_fraction 0.5\n", "synthetic", "granule_fraction 0.5 (long bone: rejected)")
    d.add("time_scale 2\n", "synthetic", "time_scale 2 (long bone: rejected)")
    d.add("bc_file a.inp\nbc_file2 b.inp\nbc_switch_day 90\n", "synthetic", "two load-step files")
    d.add("ct_days 28,84,168\n", "synthetic", "ct_days")
    d.add("late_factor -1\n", "synthetic", "late_factor -1 (new range)", "new_reject")
    d.add("seed_fraction 1.5\n", "synthetic", "seed_fraction 1.5 (new range)", "new_reject")
    d.add("granule_fraction 52\n", "synthetic", "granule_fraction 52 (new range)", "new_reject")
    d.add("implant_nu 0.6\n", "synthetic", "implant_nu 0.6 (new range)", "new_reject")
    d.add("time_scale 0\n", "synthetic", "time_scale 0 (new range)", "new_reject")
    # each key alone: off its default, and at and beyond each finite bound
    dv = default_values("dental")
    for k in old_keys:
        p = table.get(k)
        if p is None or k == "model":
            continue
        if p["type"] == "string":
            d.add(f"{k} x_{k}.inp\n", "per-key", f"{k} set")
            continue
        try:
            v0 = float(dv.get(k, "0") or 0)
        except ValueError:
            v0 = 0.0
        lo = p["min"] if isinstance(p["min"], float) else (0.0 if p["min"] == "> 0" else None)
        hi = p["max"] if isinstance(p["max"], float) else None
        if p["type"] == "int":
            tries = [int(v0) + 1, int(v0) - 1]
        else:
            tries = [v0 * 1.5, v0 + 1.0, v0 - 1.0, 0.5, 0.0]
        cand = next(c for c in tries if c != v0 and params_table.in_range(p, c))
        d.add(f"{k} {fmt(cand)}\n", "per-key", f"{k} off its default")
        if p["min"] == "> 0":
            d.add(f"{k} 0\n", "per-key", f"{k} 0 (below > 0)", "new_reject")
        if lo is not None and p["min"] != "> 0":
            d.add(f"{k} {fmt(int(lo) if p['type'] == 'int' else lo)}\n", "per-key", f"{k} at its minimum")
            d.add(f"{k} {fmt(int(lo) - 1 if p['type'] == 'int' else lo - 0.5)}\n", "per-key", f"{k} below its minimum",
                  "new_reject")
        if hi is not None:
            d.add(f"{k} {fmt(int(hi) if p['type'] == 'int' else hi)}\n", "per-key", f"{k} at its maximum")
            d.add(f"{k} {fmt(int(hi) + 1 if p['type'] == 'int' else hi + 0.5)}\n", "per-key", f"{k} above its maximum",
                  "new_reject")


def repo_decks(d):
    files = run(["git", "-C", REPO, "ls-files"]).split("\n")
    n0 = len(d.items)
    for f in files:
        b = os.path.basename(f)
        if b in ("params.txt", "params_used.txt") or (f.startswith("core/presets/") and f.endswith(".txt")):
            d.add(open(os.path.join(REPO, f), newline="").read(), "committed", f)
    for f in sorted(glob.glob(os.path.join(CORE, "presets", "*.txt"))):  # also presets not yet committed
        rel = os.path.relpath(f, REPO)
        if rel not in files:
            d.add(open(f, newline="").read(), "committed", rel)
    ncom = len(d.items) - n0
    # design CSVs: one deck per row, as run_sets.py writes it (name, seed and empty cells left out)
    csvs = [f for f in files if re.match(r"dental/hong/results/[^/]+/sets/[^/]+\.csv$", f)]
    nrow = 0
    for f in csvs:
        path = os.path.join(REPO, f)
        txt = open(path).read()
        for i, row in enumerate(csv.DictReader(io.StringIO(txt))):
            d.add("".join(f"{k} {v}\n" for k, v in row.items() if k not in ("name", "seed") and v not in ("", None)),
                  "design-csv", f"{f} row {i + 1}")
            nrow += 1
    # inline case lists: "case|build|seed|k=v;k=v" (run_regression.sh)
    ncase = 0
    for line in open(os.path.join(CORE, "regression", "run_regression.sh")):
        m = re.match(r"^([A-Za-z0-9_]+)\|([^|]*)\|([^|]*)\|(.*)$", line.rstrip("\n"))
        if m:
            d.add(shell_deck(m.group(4)), "case-list", f"core/regression/run_regression.sh {m.group(1)}")
            ncase += 1
    return ncom, len(csvs), nrow, ncase


def shell_deck(params):
    """echo "$params" | tr ';' '\\n' | sed 's/=/ /' | grep -v '^$' (run_regression.sh)"""
    return "".join(x.replace("=", " ", 1) + "\n" for x in params.split(";") if x != "")


def newer_keys(path, old_keys, table):
    """Keys of a deck that params.def has and the reference reader does not."""
    if path == "-":
        return set()
    first = {line.split()[0] for line in open(path, newline="") if line.strip() and not line.startswith("#")}
    return {k for k in first if k in table and k not in old_keys}


# ------------------------------------------------------------------------------------------------ builds
def old_reader_keys(params_cpp):
    return re.findall(r'\{"(\w+)", \[\]\(istringstream& s\)', open(params_cpp).read())


def old_struct_fields(header):
    s = open(header).read()
    body = s[s.index("struct Params {"):]
    body = body[:body.index("\n};")]
    body = re.sub(r"//[^\n]*", "", body)
    names = []
    for stmt in body.split(";"):
        stmt = stmt.strip()
        m = re.match(r"^(?:struct Params \{\s*)?(int|double|std::string)\s+(.*)$", stmt, re.S)
        if m:
            for decl in m.group(2).split(","):
                names.append(decl.split("=")[0].strip())
    return names


def build(w, side, srcdir, model, name, flags):
    out = os.path.join(w, "bin", f"{side}_{name}")
    mesh = os.path.join(w, f"mesh_{model}")
    cmd = ["g++", "-O1", "-std=c++17", "-w", f"-I{w}", f"-I{srcdir}", f"-I{mesh}"] + flags + [
        os.path.join(T, "params_harness.cpp"), os.path.join(srcdir, "Params.cpp"), "-o", out]
    run(cmd)
    return out


def harness(binary, decklist, rec, rundir, roundtrip):
    os.makedirs(rundir, exist_ok=True)
    cmd = [binary, decklist, rec] + (["roundtrip"] if roundtrip else [])
    p = subprocess.run(cmd, cwd=rundir, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
    return p.returncode, p.stdout.strip()


def records(path):
    out, cur, key = {}, None, None
    for line in open(path, encoding="utf-8", errors="surrogateescape", newline="\n"):
        if line.startswith("### end"):
            out[key] = cur
            cur = None
            continue
        if line.startswith("### ") and cur is None:
            key = line[4:].rstrip("\n")
            cur = {"verdict": None, "parts": {}}
            part = None
            continue
        if line.startswith("verdict ") and cur is not None and cur["verdict"] is None:
            cur["verdict"] = line.split()[1]
            continue
        if line.startswith("--- "):
            part = line[4:].rstrip("\n")
            cur["parts"][part.split()[0]] = {"head": part, "text": ""}
            continue
        cur["parts"][part.split()[0]]["text"] += line
    return out


def new_kinds(err):
    kinds, rest = [], []
    for line in err.splitlines():
        if RE_TRAIL.match(line):
            kinds.append(("trail", line.split(":")[0]))
        elif RE_DUP.match(line):
            kinds.append(("dup", line.split(":")[0]))
        elif RE_RANGE.match(line):
            kinds.append(("range", "ERROR"))
        else:
            rest.append(line)
    return kinds, "\n".join(rest)


FE_EVERY_ECHO = "fe_every 3\n"


def same_used(old, new):
    """params_used.txt of the reference and the current build are the same, or differ only in the one allowed way:
    since 2026-11-29 a dental params_used.txt leaves out "fe_every 3" (the default; the reference 545bc26 wrote it
    always, the legacy dental/src never). The fields are compared separately, so fe_every itself is still checked."""
    if old == new:
        return True
    lines = old.splitlines(keepends=True)
    return lines.count(FE_EVERY_ECHO) == 1 and not any(l.startswith("fe_every ") for l in new.splitlines()) \
        and "".join(l for l in lines if l != FE_EVERY_ECHO) == new


def compare(o, n):
    """'' if the new record is an allowed variant of the old one, else the reason; plus the new message kinds."""
    po, pn = o["parts"], n["parts"]
    kinds, err_rest = new_kinds(pn["stderr"]["text"])
    err_old = "\n".join(po["stderr"]["text"].splitlines())
    errors = [k for k, sev in kinds if sev == "ERROR"]
    if not errors:
        if o["verdict"] != n["verdict"]:
            return f"verdict {o['verdict']} -> {n['verdict']}", kinds
        if po["stdout"]["text"] != pn["stdout"]["text"].replace(NEW_LOG, OLD_LOG):
            return "stdout differs", kinds
        if err_old != err_rest:
            return "stderr differs", kinds
    elif errors == ["range"] or set(errors) == {"range"}:
        if not (o["verdict"] == "accept" and n["verdict"] == "reject"):
            return f"range error with verdict {o['verdict']} -> {n['verdict']}", kinds
        if err_old != err_rest:
            return "stderr differs (besides the range error)", kinds
    else:  # strict duplicate / trailing error: rejected while reading
        if n["verdict"] != "reject" or pn["params_used.txt"]["head"].endswith("(none)") is False:
            return "strict read error but not a clean rejection", kinds
        return "", kinds
    if po["params_used.txt"]["head"] != pn["params_used.txt"]["head"] or \
            not same_used(po["params_used.txt"]["text"], pn["params_used.txt"]["text"]):
        return "params_used.txt differs", kinds
    if po["fields"]["text"] != pn["fields"]["text"]:
        return "fields differ", kinds
    return "", kinds


# ------------------------------------------------------------------------------------------------ main
def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--update", action="store_true", help="rewrite core/tests/params_defaults/*.txt")
    ap.add_argument("--keep", action="store_true", help="keep the work folder")
    ap.add_argument("--quick", action="store_true", help="synthetic decks and presets only")
    a = ap.parse_args()
    w = tempfile.mkdtemp(prefix="sg_test_params_", dir=os.environ.get("TMPDIR"))
    fails = []
    try:
        for model, text in (("dental", MESH_DENTAL), ("long_bone", MESH_LB)):
            os.makedirs(os.path.join(w, f"mesh_{model}"))
            hname = "model_info.h" if model == "dental" else "model_bilgi.h"
            with open(os.path.join(w, f"mesh_{model}", hname), "w") as f:
                f.write(text)
        os.makedirs(os.path.join(w, "bin"))
        table = params_table.by_name()
        od = REF_DIR
        old_keys = old_reader_keys(os.path.join(od, "Params.cpp"))
        fields = old_struct_fields(os.path.join(od, "header.h"))
        if sorted(old_keys) != sorted(fields):
            fails.append(f"old reader keys and old struct fields differ: {set(old_keys) ^ set(fields)}")
        missing = [k for k in old_keys if k not in table]
        extra = [k for k in table if k not in old_keys]
        if missing:
            fails.append(f"keys of the old reader not in params.def: {missing}")
        print(f"keys: {len(old_keys)} in the reference reader, {len(table)} in params.def"
              + (f", {len(extra)} new" if extra else ", the same names"))
        with open(os.path.join(w, "fields.h"), "w") as f:
            f.write("#define SG_DUMP_FIELDS " + " ".join(f"X({k})" for k in old_keys if k in table) + "\n")

        d = Decks(os.path.join(w, "decks"))
        synthetic(d, old_keys, table)
        nsyn = len(d.items)
        if a.quick:
            for f in sorted(glob.glob(os.path.join(CORE, "presets", "*.txt"))):
                d.add(open(f, newline="").read(), "committed", os.path.relpath(f, REPO))
            info = "presets only (--quick)"
        else:
            ncom, ncsv, nrow, ncase = repo_decks(d)
            info = f"{ncom} committed decks, {nrow} rows of {ncsv} design CSVs, {ncase} case-list entries"
        print(f"decks: {nsyn} synthetic, {info}")
        decklist = os.path.join(w, "decks.lst")
        with open(decklist, "w") as f:
            f.write("".join(p + "\n" for p, *_ in d.items))

        jobs = []
        with cf.ThreadPoolExecutor(max_workers=min(8, os.cpu_count() or 2)) as ex:
            for model, name, flags in VARIANTS:
                jobs.append((name, "new", ex.submit(build, w, "new", SRC, model, name, flags)))
                jobs.append((name, "old", ex.submit(build, w, "old", od, model, name, flags)))
            bins = {(name, side): fut.result() for name, side, fut in jobs}
        print(f"builds: {len(bins)} harness binaries ({len(VARIANTS)} variants x old and new)")

        def go(name, side):
            rec = os.path.join(w, f"rec_{side}_{name}.txt")
            rc, msg = harness(bins[(name, side)], decklist, rec, os.path.join(w, f"run_{side}_{name}"), side == "new")
            return name, side, rec, rc, msg
        with cf.ThreadPoolExecutor(max_workers=min(8, os.cpu_count() or 2)) as ex:
            res = list(ex.map(lambda x: go(*x), [k for k in bins]))
        recs = {}
        for name, side, rec, rc, msg in res:
            recs[(name, side)] = records(rec)
            if side == "new" and rc != 0:
                fails.append(f"{name}: {msg}")

        meta = {p: (kind, src, exp) for p, kind, src, exp in d.items}
        newer = {p for p in meta if newer_keys(p, set(old_keys), table)}
        print(f"decks with a key newer than the reference reader (current build only): {len(newer)}")
        scan = {}  # repo deck -> new message kinds (the scan for strict duplicate / trailing errors)
        n_cmp = n_same = 0
        for model, name, flags in VARIANTS:
            new = recs[(name, "new")]
            old = recs[(name, "old")]
            for p, (kind, src, exp) in meta.items():
                r = new[p]
                kinds = new_kinds(r["parts"]["stderr"]["text"])[0]
                if p not in newer:
                    why, kinds = compare(old[p], r)
                    n_cmp += 1
                    if why:
                        fails.append(f"{name} [{kind}] {src}: {why}")
                        continue
                    if not kinds:
                        n_same += 1
                ks = {k for k, _ in kinds}
                if kind == "synthetic" or kind == "per-key":
                    if exp == "new_reject" and r["verdict"] != "reject":
                        fails.append(f"{name} {src}: the new code accepts it")
                    if exp == "warn_dup" and "dup" not in ks:
                        fails.append(f"{name} {src}: no duplicate-key message")
                    if exp == "warn_trail" and "trail" not in ks:
                        fails.append(f"{name} {src}: no message for the token after the value")
                    if exp == "same" and kinds:
                        fails.append(f"{name} {src}: unexpected new message {kinds}")
                else:
                    if src.startswith("core/presets/") and model == "dental" and r["verdict"] != "accept":
                        fails.append(f"{name} {src}: preset rejected: {r['parts']['stderr']['text'].strip()}")
                    if any(sev == "ERROR" for _, sev in kinds):
                        fails.append(f"{name} [{kind}] {src}: rejected by the new code alone ({kinds})")
                    if kinds:
                        scan.setdefault(src, set()).update(f"{k} ({sev})" for k, sev in kinds)
        print(f"compared: {n_cmp} deck loads old vs new; {n_same} identical in every part, "
              f"{n_cmp - n_same} with an allowed new message")
        if scan:
            print(f"repo decks with a duplicate key or a token after the value ({len(scan)}; strict mode would reject"
                  f" them):")
            for src in sorted(scan):
                print(f"  {src}: {', '.join(sorted(scan[src]))}")
        else:
            print("repo decks with a duplicate key or a token after the value: none")

        # snapshots: params_full.txt of an empty deck, default build of each model
        for model, name, flags in VARIANTS:
            if flags:
                continue
            r = recs[(name, "new")]["-"]
            full = r["parts"]["params_full.txt"]["text"]
            path = os.path.join(SNAP, f"{model}.txt")
            if a.update:
                os.makedirs(SNAP, exist_ok=True)
                with open(path, "w") as f:
                    f.write(full)
                print(f"wrote {os.path.relpath(path, REPO)}")
            elif not os.path.exists(path) or open(path).read() != full:
                fails.append(f"{os.path.relpath(path, REPO)} is stale: run core/tests/test_params.py --update")
    finally:
        if a.keep:
            print(f"work folder kept: {w}")
        else:
            shutil.rmtree(w, ignore_errors=True)
    if fails:
        print(f"FAILED ({len(fails)}):")
        for f in fails[:60]:
            print("  " + f)
        if len(fails) > 60:
            print(f"  ... and {len(fails) - 60} more")
        return 1
    print("params test: PASS")
    return 0


if __name__ == "__main__":
    sys.exit(main())
