"""Canonical LaTeX form used to compare predictions with MathWriting labels.

Both the prediction and the ground truth go through the same function, so the
comparison is symmetric. The rules follow the MathWriting label style: a
fraction becomes `(a)/(b)` and a root becomes `sqrt(x)`.
"""

from __future__ import annotations

import re

_DROP = re.compile(r"\\(?:left|right|big|Big|bigg|Bigg|displaystyle|textstyle)\b")
_SPACING = re.compile(r"\\[,;:! ]|\\quad|\\qquad|~")
_WRAPPERS = ("mathrm", "text", "operatorname", "mathit", "mathbf")
_SINGLE_BRACE = re.compile(r"\{([^{}\\]|\\[a-zA-Z]+)\}")


def _read_group(s: str, i: int) -> tuple[str, int]:
    """Read one LaTeX argument starting at i. Returns (content, next index)."""
    while i < len(s) and s[i] == " ":
        i += 1
    if i >= len(s):
        return "", i
    if s[i] != "{":
        if s[i] == "\\":
            j = i + 1
            while j < len(s) and s[j].isalpha():
                j += 1
            return s[i:j], j
        return s[i], i + 1
    depth = 0
    for j in range(i, len(s)):
        if s[j] == "{":
            depth += 1
        elif s[j] == "}":
            depth -= 1
            if depth == 0:
                return s[i + 1 : j], j + 1
    return s[i + 1 :], len(s)


def _convert(s: str) -> str:
    out: list[str] = []
    i = 0
    while i < len(s):
        if s.startswith("\\frac", i):
            a, i = _read_group(s, i + 5)
            b, i = _read_group(s, i)
            out.append(f"({_convert(a)})/({_convert(b)})")
        elif s.startswith("\\sqrt", i):
            j = i + 5
            index = ""
            if j < len(s) and s[j] == "[":
                k = s.find("]", j)
                index = s[j + 1 : k]
                j = k + 1
            a, i = _read_group(s, j)
            out.append(f"root({_convert(a)},{_convert(index)})" if index else f"sqrt({_convert(a)})")
        elif s[i] == "{":
            a, i = _read_group(s, i)
            out.append("{" + _convert(a) + "}")
        else:
            out.append(s[i])
            i += 1
    return "".join(out)


def normalize(latex: str) -> str:
    s = latex.strip()
    s = s.removeprefix("$$").removeprefix("$")
    s = s.removesuffix("$$").removesuffix("$")
    s = _DROP.sub("", s)
    s = _SPACING.sub("", s)
    s = s.replace("\\dfrac", "\\frac").replace("\\tfrac", "\\frac").replace("\\cfrac", "\\frac")
    s = _convert(s)
    for w in _WRAPPERS:
        s = s.replace(f"\\{w}{{", "{")
        s = s.replace(f"\\{w} ", " ")
    s = s.replace("\\cdot", "*").replace("\\times", "*")
    s = s.replace("\\%", "%").replace("\\{", "{").replace("\\}", "}")
    s = s.replace(" ", "")
    s = re.sub(r"\\[,;:!]", "", s)
    # Drop braces that wrap a single token; repeat until stable.
    prev = None
    while prev != s:
        prev = s
        s = _SINGLE_BRACE.sub(r"\1", s)
    return s


def tokenize(latex: str) -> list[str]:
    """Token split used for the error rate (commands stay whole)."""
    return re.findall(r"\\[a-zA-Z]+|\\.|.", latex)


def edit_distance(a: list[str], b: list[str]) -> int:
    if len(a) < len(b):
        a, b = b, a
    prev = list(range(len(b) + 1))
    for i, ca in enumerate(a, 1):
        cur = [i]
        for j, cb in enumerate(b, 1):
            cur.append(min(prev[j] + 1, cur[j - 1] + 1, prev[j - 1] + (ca != cb)))
        prev = cur
    return prev[-1]


def token_error_rate(pred: str, truth: str) -> float:
    t = tokenize(truth)
    return edit_distance(tokenize(pred), t) / max(1, len(t))
