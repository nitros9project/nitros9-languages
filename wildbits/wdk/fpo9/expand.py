#!/usr/bin/env python3
"""expand.py - turn romsrc/ (Motorola's MC6839 floating-point ROM, FPO9, as
nfp09 adapted it for a custom lwasm) into src/: plain 6809 assembly that
stock lwasm and was both assemble to the ROM, byte for byte.

  python3 expand.py [ROMSRC [OUT]]      (default romsrc src)
  LWASM=path/to/lwasm python3 expand.py

The build never runs this: it assembles the committed src/. Run it only to
update FPO9 from a newer romsrc (README.md). It needs Python 3 and lwasm
(a plain one: devsys's lwasm on PATH may be a wrapper that adds options,
so point LWASM at the real program).

romsrc needs a custom lwasm (IFC/IFNC/EXIT, pragma shadow, macro arguments
grouped in parentheses). This turns every macro use into the instructions
it stands for, so the result needs none of that:

  - Motorola's structured macros (IF/ELSE/ENDIF, IFTST, IFTSTA, IFTSTB,
    IFCC, WHILE/ENDWH; REPEAT/UNTIL are unused) become a compare or test
    and a branch to a generated label, SMnnnn. The original macros patch
    each branch afterwards (ORG back, FCB/FDB the offset); a branch to a
    label gives the same bytes. A branch is long only when the source says
    L, as in the original.
  - every other macro (MOVD, LSHIFT, ADRTBL, UP, ...) is replaced by its
    body with the arguments put in. Conditionals inside a body are decided
    here when their value is known (numbers, \\#, EQU/SET constants seen
    so far); otherwise they are left for the assembler.
  - include becomes use; pragma shadow and the macro definitions are kept
    as comments ("*: "); MOD/EMOD stay (both assemblers' OS-9 module
    directives).
  - then every ,PCR operand gets the size lwasm gives it ("<" 8-bit or
    ">" 16-bit offset), read from lwasm's listing of the expanded source:
    lwasm's default sizes a forward reference by rules of its own, which
    was doesn't share (fix_sizes), and with the size written in every
    assembler gives the ROM's bytes.

Each source file becomes one output file of the same name; a macro use is
kept as a comment ("*> ...") above its expansion.
"""
import os
import re
import subprocess
import sys

STRUCT = {"IF", "ELSE", "ENDIF", "IFTST", "IFTSTA", "IFTSTB", "IFCC",
          "WHILE", "ENDWH", "REPEAT", "UNTIL"}
# The branch that skips the block: the opposite of the condition
INVERSE = {"EQ": "NE", "NE": "EQ", "LE": "GT", "LT": "GE", "GE": "LT",
           "GT": "LE", "CC": "CS", "CS": "CC", "VC": "VS", "VS": "VC"}
RELOP = {"EQ", "NE", "LE", "LT", "GE", "GT"}          # IF, WHILE, UNTIL
RELTST = {"EQ", "NE", "GE", "LT"}                     # IFTST*
RELCC = RELOP | {"CC", "CS", "VC", "VS"}              # IFCC
CONDS = {"IFEQ", "IFNE", "IFGT", "IFGE", "IFLT", "IFLE", "IFC", "IFNC"}


class Fail(Exception):
    pass


def split_line(line):
    """(label, op, operand, comment) of a Motorola-format line, or None for
    a comment or blank line."""
    s = line.rstrip("\n")
    if not s.strip() or s[0] in "*;" or s.lstrip().startswith(";"):
        return None
    m = re.match(r"([^\s]*)\s*", s)
    label = m.group(1)
    rest = s[m.end():]
    m = re.match(r"([^\s]*)\s*", rest)
    op = m.group(1)
    rest = rest[m.end():]
    operand, comment = "", ""
    if op and rest and rest[0] not in ";":
        # the operand ends at the first blank outside quotes (FCC/FCS
        # delimiters are any character, so take /.../ whole)
        if op.upper() in ("FCC", "FCS") and rest:
            d = rest[0]
            j = rest.find(d, 1)
            j = len(rest) if j < 0 else j + 1
            operand, comment = rest[:j], rest[j:]
        else:
            m = re.match(r"([^\s]*)(.*)", rest)
            operand, comment = m.group(1), m.group(2)
    else:
        comment = rest
    return label, op, operand, comment


def split_args(operand):
    """Macro arguments: commas at parenthesis depth 0 separate them; an
    argument wholly in parentheses loses them (romsrc's paren grouping:
    MOVD (,Y),(,U) is LDD ,Y / STD ,U)."""
    args, depth, cur = [], 0, ""
    for c in operand:
        if c == "(":
            depth += 1
        elif c == ")":
            depth -= 1
        if c == "," and depth == 0:
            args.append(cur)
            cur = ""
        else:
            cur += c
    if operand:
        args.append(cur)
    out = []
    for a in args:
        if a.startswith("(") and a.endswith(")"):
            depth, whole = 0, True
            for i, c in enumerate(a):
                depth += c == "("
                depth -= c == ")"
                if depth == 0 and i < len(a) - 1:
                    whole = False
                    break
            if whole:
                a = a[1:-1]
        out.append(a)
    return out


class Expander:
    def __init__(self, srcdir):
        self.srcdir = srcdir
        self.macros = {}        # NAME -> body lines
        self.consts = {}        # EQU/SET constants known here
        self.stack = []         # structured blocks: (kind, label, long)
        self.nlabel = 0

    # ---------------------------------------------------------- values
    def value(self, expr):
        """The value of expr if it uses only numbers and known constants,
        else None."""
        e = expr.strip()
        if not e:
            return None
        out = ""
        i = 0
        while i < len(e):
            c = e[i]
            if c == "$":
                m = re.match(r"\$([0-9A-Fa-f]+)", e[i:])
                if not m:
                    return None
                out += str(int(m.group(1), 16))
                i += m.end()
            elif c == "%":
                m = re.match(r"%([01]+)", e[i:])
                if not m:
                    return None
                out += str(int(m.group(1), 2))
                i += m.end()
            elif c.isdigit():
                m = re.match(r"\d+", e[i:])
                out += m.group(0)
                i += m.end()
            elif c.isalpha() or c in "_.@":
                m = re.match(r"[A-Za-z_.@$0-9]+", e[i:])
                name = m.group(0).upper()
                if name not in self.consts:
                    return None
                out += "(%d)" % self.consts[name]
                i += m.end()
            elif c in "+-*/()":
                out += "//" if c == "/" else c
                i += 1
            elif c == "!":                  # lwasm's or
                out += "|"
                i += 1
            elif c in "&|^":
                out += c
                i += 1
            else:
                return None
        try:
            return int(eval(out, {"__builtins__": {}}))
        except Exception:
            return None

    def note_const(self, label, op, operand):
        if label and op.upper() in ("EQU", "SET") and operand != "*":
            v = self.value(operand)
            if v is not None:
                self.consts[label.upper()] = v

    # ---------------------------------------------------------- output
    def newlabel(self):
        self.nlabel += 1
        return "SM%04d" % self.nlabel

    @staticmethod
    def ins(op, operand="", label=""):
        return f"{label}\t{op}\t{operand}".rstrip() + "\n" if operand else f"{label}\t{op}\n"

    # ---------------------------------------------------------- files
    def expand_file(self, name, outdir):
        out = []
        with open(os.path.join(self.srcdir, name), errors="replace") as f:
            lines = f.readlines()
        i = 0
        while i < len(lines):
            line = lines[i]
            p = split_line(line)
            if p is None:
                out.append(line)
                i += 1
                continue
            label, op, operand, comment = p
            uop = op.upper()
            if uop == "MACRO":
                # a definition: keep it as comments, store the body
                body = []
                out.append("*: " + line)
                i += 1
                while i < len(lines):
                    q = split_line(lines[i])
                    out.append("*: " + lines[i])
                    i += 1
                    if q and q[1].upper() == "ENDM":
                        break
                    body.append(lines[i - 1])
                self.macros[label.upper()] = body
                continue
            if uop == "PRAGMA":
                out.append("*: " + line)
            elif uop == "INCLUDE":
                out.append(self.ins("use", operand, label))
                self.expand_file(operand, outdir)
            elif uop in self.macros or uop in STRUCT:
                out.append("*> " + line.lstrip() if not label else "*> " + line)
                if label:
                    out.append(f"{label}\tEQU\t*\n")
                out += self.call(uop, split_args(operand))
            else:
                self.note_const(label, op, operand)
                out.append(line)
            i += 1
        with open(os.path.join(outdir, name), "w") as f:
            f.writelines(out)

    # ---------------------------------------------------------- macros
    def call(self, name, args):
        if name in STRUCT:
            return self.structured(name, args)
        return self.body(name, self.macros[name], args)

    def body(self, name, body, args):
        """A macro's lines with its arguments put in; nested macros and
        known conditionals expanded here."""
        def sub(s):
            s = s.replace("\\#", str(len(args)))
            return re.sub(r"\\([1-9])",
                          lambda m: args[int(m.group(1)) - 1]
                          if int(m.group(1)) <= len(args) else "", s)
        out = []
        live = [True]           # each conditional level: lines taken?
        kept = []              # each level: left for the assembler?
        for raw in body:
            line = sub(raw)
            p = split_line(line)
            if p is None:
                if all(live):
                    out.append(line)
                continue
            label, op, operand, comment = p
            uop = op.upper()
            if uop in CONDS:
                if not all(live):
                    live.append(False)
                    kept.append(False)
                    continue
                if uop in ("IFC", "IFNC"):
                    a = split_args(operand)
                    a += [""] * (2 - len(a))
                    t = a[0].upper() == a[1].upper()
                    t = t if uop == "IFC" else not t
                else:
                    v = self.value(operand)
                    if v is None:       # the assembler decides
                        out.append(line)
                        live.append(True)
                        kept.append(True)
                        continue
                    t = {"IFEQ": v == 0, "IFNE": v != 0, "IFGT": v > 0,
                         "IFGE": v >= 0, "IFLT": v < 0, "IFLE": v <= 0}[uop]
                live.append(t)
                kept.append(False)
                continue
            if uop == "ENDC":
                live.pop()
                if kept.pop():
                    out.append(line)
                continue
            if not all(live):
                continue
            if uop == "EXIT":
                if any(kept):
                    raise Fail(f"{name}: EXIT under a conditional left to the assembler")
                break
            if uop == "FAIL":
                raise Fail(f"{name}: {operand} {comment}".strip())
            if uop in self.macros or uop in STRUCT:
                out.append("*> " + line.lstrip())
                if label:
                    out.append(f"{label}\tEQU\t*\n")
                out += self.call(uop, split_args(operand))
                continue
            self.note_const(label, op, operand)
            out.append(line)
        return out

    def structured(self, name, a):
        a = a + [""] * (4 - len(a))
        L = lambda x: x.upper() == "L"
        out = []

        def branch(cond, ok, long):
            c = cond.upper()
            if c not in ok:
                raise Fail(f"{name}: condition {cond} not supported")
            lab = self.newlabel()
            out.append(self.ins(("LB" if long else "B") + INVERSE[c], lab))
            return lab

        if name == "IF":                        # IF reg,cond,operand[,L]
            long = L(a[3])
            out.append(self.ins("CMP" + a[0], a[2]))
            self.stack.append(("IF", branch(a[1], RELOP, long), long))
        elif name == "IFTST":                   # IFTST operand,cond[,L]
            long = L(a[3]) or L(a[2])
            out.append(self.ins("TST", a[0]))
            self.stack.append(("IF", branch(a[1], RELTST, long), long))
        elif name in ("IFTSTA", "IFTSTB"):      # IFTSTA cond[,L]
            long = L(a[2]) or L(a[1])
            out.append(self.ins("TST" + name[-1]))
            self.stack.append(("IF", branch(a[0], RELTST, long), long))
        elif name == "IFCC":                    # IFCC cond[,L]
            long = L(a[1])
            self.stack.append(("IF", branch(a[0], RELCC, long), long))
        elif name == "ELSE":                    # ELSE [L]
            long = L(a[0])
            kind, lab, _ = self.pop(name, "IF")
            end = self.newlabel()
            out.append(self.ins("LBRA" if long else "BRA", end))
            out.append(f"{lab}\tEQU\t*\n")
            self.stack.append(("IF", end, long))
        elif name == "ENDIF":
            kind, lab, _ = self.pop(name, "IF")
            out.append(f"{lab}\tEQU\t*\n")
        elif name == "WHILE":                   # WHILE reg,cond,operand[,L]
            long = L(a[3])
            top = self.newlabel()
            out.append(f"{top}\tEQU\t*\n")
            out.append(self.ins("CMP" + a[0], a[2]))
            self.stack.append(("WHILE", (top, branch(a[1], RELOP, long)), long))
        elif name == "ENDWH":
            kind, (top, ex), long = self.pop(name, "WHILE")
            out.append(self.ins("LBRA" if long else "BRA", top))
            out.append(f"{ex}\tEQU\t*\n")
        else:
            raise Fail(f"{name}: not used by romsrc, not converted")
        return out

    def pop(self, name, kind):
        if not self.stack or self.stack[-1][0] != kind:
            raise Fail(f"{name} without {kind}")
        return self.stack.pop()


PCR = re.compile(r"(\s)([^\s<>]*,PCR)\b", re.I)


def fix_sizes(outdir, lwasm):
    """Write lwasm's size into every ,PCR operand (< 8-bit, > 16-bit
    offset), read from its listing of the expanded source. lwasm's default
    sizes a forward reference long or short by rules of its own (was, like
    lwasm under noforwardrefmax, makes 17 of romsrc's short); with the size
    written in, every assembler gives the ROM's bytes."""
    lst = os.path.abspath(os.path.join(outdir, "sizes.lst"))
    subprocess.run([lwasm, "--6809", "--format=os9", f"--list={lst}",
                    "--output=" + os.devnull, "frnbak.s"], cwd=outdir, check=True)
    size = {}
    for l in open(lst, errors="replace"):
        m = re.match(r"^([0-9A-F]{4}) ([0-9A-F]+)\s+\(\s*(\S+)\):(\d+)\s", l)
        if m and re.search(r",PCR", l, re.I):
            post = m.group(2)[2:6]          # the postbyte follows the opcode
            post = post[2:] if m.group(2)[:2] in ("10", "11") else post[:2]
            if post in ("8C", "9C"):
                size[(m.group(3), int(m.group(4)))] = "<"
            elif post in ("8D", "9D"):
                size[(m.group(3), int(m.group(4)))] = ">"
    os.remove(lst)
    n = 0
    for name in sorted({f for f, _ in size}):
        path = os.path.join(outdir, name)
        lines = open(path).readlines()
        for (f, ln), mark in size.items():
            if f != name:
                continue
            m = re.search(r"\s([<>])[^\s]*,PCR\b", lines[ln - 1], re.I)
            if m:                       # the source already says
                if m.group(1) != mark:
                    sys.exit(f"expand: {name}:{ln}: lwasm's size isn't the source's")
                continue
            new, k = PCR.subn(lambda m: m.group(1) + mark + m.group(2), lines[ln - 1], 1)
            if k != 1:
                sys.exit(f"expand: {name}:{ln}: no ,PCR operand to size")
            lines[ln - 1] = new
            n += 1
        open(path, "w").writelines(lines)
    return n


HEADER = """\
* GENERATED by fpo9/expand.py from fpo9/romsrc/%s: don't edit; change
* romsrc and run expand.py again (fpo9/README.md). Macro uses are kept as
* "*> " comments above their expansion, definitions as "*: " lines.
"""


def main():
    here = os.path.dirname(os.path.abspath(__file__))
    src = sys.argv[1] if len(sys.argv) > 1 else os.path.join(here, "romsrc")
    outdir = sys.argv[2] if len(sys.argv) > 2 else os.path.join(here, "src")
    os.makedirs(outdir, exist_ok=True)
    for f in os.listdir(outdir):
        if f.endswith(".s"):
            os.remove(os.path.join(outdir, f))
    e = Expander(src)
    try:
        e.expand_file("frnbak.s", outdir)
    except Fail as x:
        sys.exit(f"expand: {x}")
    if e.stack:
        sys.exit(f"expand: {len(e.stack)} structured blocks never closed")
    n = fix_sizes(outdir, os.environ.get("LWASM", "lwasm"))
    for f in sorted(os.listdir(outdir)):
        if f.endswith(".s"):
            p = os.path.join(outdir, f)
            text = open(p).read()
            open(p, "w").write(HEADER % f + text)
    print(f"expand: {e.nlabel} labels, {n} ,PCR operands sized; output in {outdir}")


if __name__ == "__main__":
    main()
