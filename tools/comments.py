#!/usr/bin/env python3
"""Comment rules for NGVR's C++: list comments, apply decisions, check, and keep the originals as notes.

  comments.py list FILE                 every // comment with an ID (B block, T trailing; S/U the same inside shader strings)
  comments.py apply FILE DECISIONS      one line per ID: "ID delete", "ID keep", "ID = text", or "ID ^ text" (a trailing one moved above
                                        its code line); all or nothing, and the code with comments stripped must be unchanged
  comments.py check FILE...             every comment that breaks the rules
  comments.py notes OUTDIR REV FILE...  every comment at REV not word for word in FILE now, under the code line it was beside

The rules: one line, at most 20 words and 180 columns, no uppercase first letter, no trailing period, none of the banned words. Licence
notices are protected (a copyright, a port, an upstream's URL): never listed, always kept. A credit for an idea is a comment like any other.
"""
import os
import re
import sys

BANNED = ("clobber", "stash", "—")
PROTECT = re.compile(r"copyright|spdx|all rights reserved|permission is hereby granted|\bported\b|\bport of\b|https?://", re.I)   # notices, not credits
MAX_WORDS, MAX_COLS = 20, 180
KEYWORDS = set("""alignas alignof and asm auto bool break case catch char class const consteval constexpr constinit const_cast continue
co_await co_return co_yield decltype default delete do double dynamic_cast else enum explicit export extern false float for friend goto if
inline int long mutable namespace new noexcept not nullptr operator or private protected public register reinterpret_cast requires return
short signed sizeof static static_assert static_cast struct switch template this thread_local throw true try typedef typeid typename union
unsigned using virtual void volatile wchar_t while""".split())
STOP = set("""a an the and or but if when while for to in on of at by as is are be it its this that these those with from into onto
each every all any no not one two only so then than there here what which who how why where after before until else also just same own
both either neither none some more most less least first last next new old up down out over under off""".split())


def lex(text):
    """Spans (start, end, shader) of line comments outside strings, and of those inside raw strings holding shader source."""
    spans, i, n = [], 0, len(text)
    ident = lambda c: c.isalnum() or c == "_"
    while i < n:
        c = text[i]
        if c == "/" and text.startswith("//", i):
            j = text.find("\n", i)
            j = n if j < 0 else j
            spans.append((i, j, False))
            i = j
        elif c == "/" and text.startswith("/*", i):
            j = text.find("*/", i + 2)
            i = n if j < 0 else j + 2
        elif c == '"':
            k = i - 1
            while k >= 0 and ident(text[k]):
                k -= 1
            prefix = text[k + 1:i]
            if prefix in ("R", "u8R", "uR", "UR", "LR"):
                p = text.find("(", i)
                delim = text[i + 1:p]
                term = ")" + delim + '"'
                end = text.find(term, p)
                end = n if end < 0 else end
                body = text[p + 1:end]
                if "SV_" in body or "register(" in body:
                    for m in re.finditer(r"//[^\n]*", body):
                        spans.append((p + 1 + m.start(), p + 1 + m.end(), True))
                i = end + len(term)
            else:
                i += 1
                while i < n and text[i] != '"':
                    if text[i] == "\\":
                        i += 1
                    elif text[i] == "\n":
                        break
                    i += 1
                i += 1
        elif c == "'":
            if i > 0 and text[i - 1].isalnum() and i + 1 < n and text[i + 1].isalnum() and not re.match(r"(?:\b[uUL]|u8)$", text[max(0, i - 2):i]):
                i += 1   # a digit separator
                continue
            i += 1
            while i < n and text[i] != "'":
                if text[i] == "\\":
                    i += 1
                elif text[i] == "\n":
                    break
                i += 1
            i += 1
        else:
            i += 1
    return spans


def strip_comments(text):
    out, last = [], 0
    for s, e, _ in lex(text):
        out.append(text[last:s])
        last = e
    out.append(text[last:])
    return re.sub(r"\s+", " ", "".join(out)).strip()


class Comment:
    def __init__(self, cid, kind, lines, shader):
        self.id, self.kind, self.lines, self.shader = cid, kind, lines, shader   # lines: [(line index, column of //)]

    def texts(self, src):
        return [src[ln][col:].removeprefix("//").removeprefix("/").removeprefix(" ").rstrip() for ln, col in self.lines]


def parse(text):
    src = text.split("\n")
    starts = [0]
    for line in src:
        starts.append(starts[-1] + len(line) + 1)
    import bisect
    entries = []   # (line, col, shader, full)
    for s, e, shader in lex(text):
        ln = bisect.bisect_right(starts, s) - 1
        col = s - starts[ln]
        full = src[ln][:col].strip() == ""
        entries.append((ln, col, shader, full))
    comments, nb, nt, k = [], 0, 0, 0
    while k < len(entries):
        ln, col, shader, full = entries[k]
        if full:
            group = [(ln, col)]
            while k + 1 < len(entries) and entries[k + 1][3] and entries[k + 1][0] == group[-1][0] + 1 and entries[k + 1][2] == shader:
                k += 1
                group.append((entries[k][0], entries[k][1]))
            nb += 1
            comments.append(Comment(("S" if shader else "B") + str(nb), "block", group, shader))
        else:
            nt += 1
            comments.append(Comment(("U" if shader else "T") + str(nt), "trailing", [(ln, col)], shader))
        k += 1
    return src, comments


def next_code(src, after):
    for line in src[after + 1:]:
        t = line.strip()
        if t and not t.startswith("//"):
            return t
    return ""


def rule_errors(text, line_len, next_line):
    errs = []
    if not text:
        errs.append("empty")
        return errs
    words = text.split()
    if len(words) > MAX_WORDS:
        errs.append(f"{len(words)} words")
    if line_len > MAX_COLS:
        errs.append(f"{line_len} columns")
    if text[0].isupper():
        errs.append("uppercase start")
    if text.endswith("."):
        errs.append("trailing period")
    low = text.lower()
    for b in BANNED:
        if b in low:
            errs.append(f"banned {b!r}")
    first = re.sub(r"^\W+|\W+$", "", words[0])
    idents = set(re.findall(r"[A-Za-z_][A-Za-z0-9_]*", next_line)) - KEYWORDS
    if first and first in idents and first.lower() not in STOP:
        errs.append(f"starts with the identifier below ({first})")
    return errs


def protected(c, src):
    return bool(PROTECT.search(" ".join(c.texts(src))))


def comment_errors(c, src):
    """Rule errors of a comment as it stands; a block of several lines breaks the one-line rule."""
    t = c.texts(src)
    errs = [f"{len(t)} lines"] if len(t) > 1 else []
    ln = c.lines[-1][0]
    return errs + rule_errors(" ".join(t), len(src[c.lines[0][0]]), next_code(src, ln) if c.kind == "block" else src[ln][:c.lines[0][1]])


def cmd_list(path):
    text = open(path, encoding="utf-8").read()
    src, comments = parse(text)
    shown = 0
    for c in comments:
        if protected(c, src):
            continue
        shown += 1
        first, last = c.lines[0][0] + 1, c.lines[-1][0] + 1
        ok = "" if comment_errors(c, src) else " [fits the rules]"
        if c.kind == "block":
            where = f"L{first}" if first == last else f"L{first}-{last}"
            print(f"{c.id} {where}{ok} before: {next_code(src, c.lines[-1][0])[:160]}")
        else:
            print(f"{c.id} L{first}{ok} after code: {src[first - 1][:c.lines[0][1]].strip()[:160]}")
        for t in c.texts(src):
            print("  | " + t)
    print(f"# {shown} comments to decide in {path}", file=sys.stderr)


def read_decisions(path):
    out, errs = {}, []
    for n, line in enumerate(open(path, encoding="utf-8"), 1):
        line = line.rstrip("\n")
        if not line.strip() or line.startswith("#"):
            continue
        m = re.match(r"^([BTSU]\d+)\s+(delete|keep|=|\^)\s*(.*)$", line)
        if not m:
            errs.append(f"decisions line {n}: can't read {line[:80]!r}")
            continue
        if m[1] in out:
            errs.append(f"decisions line {n}: {m[1]} twice")
        out[m[1]] = (m[2], m[3].strip())
    return out, errs


def cmd_apply(path, dpath):
    text = open(path, encoding="utf-8").read()
    src, comments = parse(text)
    decisions, errs = read_decisions(dpath)
    byid = {c.id: c for c in comments}
    for cid in decisions:
        if cid not in byid:
            errs.append(f"{cid}: no such comment")
    new = list(src)
    drop = set()
    above = {}
    for c in comments:
        if protected(c, src):
            if c.id in decisions and decisions[c.id][0] != "keep":
                errs.append(f"{c.id}: names a licence, so it stays as it is")
            continue
        if c.id not in decisions:
            errs.append(f"{c.id}: no decision")
            continue
        act, val = decisions[c.id]
        ln0, col0 = c.lines[0]
        if act == "keep":
            e = comment_errors(c, src)
            if e:
                errs.append(f"{c.id}: kept, but it breaks the rules: {', '.join(e)}")
            continue
        if act in ("=", "^") and not val:
            errs.append(f"{c.id}: no text")
            continue
        if c.kind == "block":
            if act == "^":
                errs.append(f"{c.id}: ^ is only for trailing comments")
                continue
            for ln, _ in c.lines:
                drop.add(ln)
            if act == "=":
                line = src[ln0][:col0] + "// " + val
                e = rule_errors(val, len(line), next_code(src, c.lines[-1][0]))
                if e:
                    errs.append(f"{c.id}: {', '.join(e)}: {val[:60]!r}")
                drop.discard(ln0)
                new[ln0] = line
        else:
            code = src[ln0][:col0].rstrip()
            if act == "delete":
                new[ln0] = code
            elif act == "=":
                line = src[ln0][:col0] + "// " + val
                e = rule_errors(val, len(line), code)
                if e:
                    errs.append(f"{c.id}: {', '.join(e)}: {val[:60]!r}")
                new[ln0] = line
            else:
                indent = re.match(r"\s*", src[ln0])[0]
                line = indent + "// " + val
                e = rule_errors(val, len(line), code)
                if e:
                    errs.append(f"{c.id}: {', '.join(e)}: {val[:60]!r}")
                above[ln0] = line
                new[ln0] = code
    if errs:
        print(f"{path}: NOT applied, {len(errs)} problems:")
        for e in errs:
            print("  " + e)
        return 1
    out = []
    for ln, line in enumerate(new):
        if ln in above:
            out.append(above[ln])
        if ln not in drop:
            out.append(line)
    result = "\n".join(out)
    if strip_comments(result) != strip_comments(text):
        print(f"{path}: NOT applied: the code would change")
        return 1
    tmp = path + ".tmp-comments"
    open(tmp, "w", encoding="utf-8").write(result)
    os.replace(tmp, path)
    print(f"{path}: applied {len(decisions)} decisions")
    return 0


def cmd_check(paths):
    bad = 0
    for path in paths:
        src, comments = parse(open(path, encoding="utf-8").read())
        for c in comments:
            if protected(c, src):
                continue
            e = comment_errors(c, src)
            if e:
                bad += 1
                print(f"{path}:{c.lines[0][0] + 1}: {', '.join(e)}: {' '.join(c.texts(src))[:100]}")
    print(f"# {bad} comments break the rules", file=sys.stderr)
    return 1 if bad else 0


def cmd_notes(outdir, paths, rev):
    """Every comment of each file at rev that isn't word for word in the file now: what the cleanup took out or reworded."""
    import subprocess
    os.makedirs(outdir, exist_ok=True)
    for path in paths:
        old = subprocess.run(["git", "show", f"{rev}:{path}"], capture_output=True, text=True)
        if old.returncode:
            continue
        src, comments = parse(old.stdout)
        nsrc, ncomments = parse(open(path, encoding="utf-8").read()) if os.path.exists(path) else ([], [])
        now = {" ".join(c.texts(nsrc)) for c in ncomments}
        parts = []
        for c in comments:
            if " ".join(c.texts(src)) in now:
                continue
            ln = c.lines[0][0] + 1
            body = "\n".join(c.texts(src))
            if c.kind == "block":
                anchor = next_code(src, c.lines[-1][0])[:150].replace("`", "'")
                parts.append(f"**Line {ln}**, before `{anchor}`:\n\n{body}\n")
            else:
                code = src[ln - 1][:c.lines[0][1]].strip()[:150].replace("`", "'")
                parts.append(f"**Line {ln}**, after `{code}`: {body}\n")
        name = os.path.join(outdir, path.replace("/", "-") + ".md")
        if not parts:
            if os.path.exists(name):
                os.remove(name)
            continue
        head = (f"# Comments from {path}\n\nEvery comment taken out of `{path}` or reworded in the cleanup of 15 December 2026, word for "
                f"word as it stood at {rev}, with its line there and the code line it was beside. History: the code may have changed since.\n\n")
        open(name, "w", encoding="utf-8").write(head + "\n".join(parts))
        print(f"{name}: {len(parts)} comments")


def main():
    a = sys.argv[1:]
    if a[:1] == ["list"] and len(a) == 2:
        return cmd_list(a[1])
    if a[:1] == ["apply"] and len(a) == 3:
        return cmd_apply(a[1], a[2])
    if a[:1] == ["check"] and len(a) >= 2:
        return cmd_check(a[1:])
    if a[:1] == ["notes"] and len(a) >= 4:
        return cmd_notes(a[1], a[3:], a[2])
    print(__doc__)
    return 2


if __name__ == "__main__":
    sys.exit(main() or 0)
