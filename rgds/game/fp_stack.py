"""Scalarize balanced x87 arithmetic in private lifted C build copies."""
import re
import sys
from pathlib import Path


REG = r"e(?:[abcd]x|[sd]i|[bs]p)"
ADDR = rf"\(\(uint32_t\)\({REG}(?: [+-] 0x[0-9A-Fa-f]+u)?\)\)"
VALUE = rf"(?:\(double\)MF32{ADDR}|ST\([0-7]\))"
PUSH = re.compile(rf"    fpush\(c, ({VALUE})\);")
LOAD = re.compile(rf"    {REG} = \(uint32_t\)\(M32{ADDR}\);")
OP = re.compile(rf"    (?:ST\([0-7]\) = {VALUE} [*+/-] {VALUE}|MF32{ADDR} = \(float\)ST\(0\));( fpop\(c\);)?")
SLOT = re.compile(r"ST\(([0-7])\)")


def block(lines, start):
    depth = peak = end = count = 0
    body = []
    for i in range(start, min(len(lines), start + 256)):
        line = lines[i]
        push = PUSH.fullmatch(line)
        op = OP.fullmatch(line)
        if not push and not op and not LOAD.fullmatch(line):
            break
        # Only use stack entries defined inside this straight-line region.
        if any(int(m[1]) >= depth for m in SLOT.finditer(line)):
            break
        def local(m):
            return f"fp_{depth - int(m[1])}"
        if push:
            if depth == 8:
                break
            expr = SLOT.sub(local, push[1])
            depth += 1
            peak = max(peak, depth)
            body.append(f"    fp_{depth} = {expr};")
        else:
            body.append(SLOT.sub(local, line).removesuffix(" fpop(c);"))
            if op and op[1]:
                depth -= 1
                if not depth:
                    end, count, used = i + 1, len(body), peak
    if count < 4:
        return start + 1, [lines[start]]
    # Preserve the contents of popped registers too. Only guest RAM accesses
    # and integer register loads occur between the original stack operations.
    result = ["    {", "    double " + ", ".join(f"fp_{n}" for n in range(1, used+1)) + ";"]
    result.extend(body[:count])
    result.extend(f"    c->st[(c->top - {n}u) & 7] = fp_{n};" for n in range(1, used+1))
    return end, result + ["    }"]


def transform(source):
    lines = source.split("\n")
    result = []
    i = 0
    while i < len(lines):
        if lines[i].startswith("    fpush(c, "):
            i, region = block(lines, i)
            result.extend(region)
        else:
            result.append(lines[i])
            i += 1
    return "\n".join(result)


if __name__ == "__main__":
    path = Path(sys.argv[1])
    text = transform(path.read_text(encoding="utf-8"))
    path.write_bytes(text.encode("utf-8"))
