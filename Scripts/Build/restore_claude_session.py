"""Rebuild one Claude Code session file from the export in the private sessions repository (ADR-029).

Joins the parts (<name>.part001.jsonl, part002, ...) in order and puts every "@blob:<sha256>.<ext>" back as the
original base64 text, so the result matches the session Claude Code wrote, apart from the redactions.

Usage:  python -I Scripts/Build/restore_claude_session.py ../NexusClaudeSessions/workspace/<session>.jsonl <out.jsonl>
        (pass the name without .partNNN; a single-file export works the same way)
Standard library only.
"""
import base64
import glob
import os
import re
import sys

REF = re.compile(rb'"@blob:([0-9a-f]{64}\.[a-z]+)"')


def main():
    if len(sys.argv) != 3:
        print(__doc__)
        return 1
    src, out = sys.argv[1], sys.argv[2]
    stem, ext = os.path.splitext(src)
    parts = sorted(glob.glob(glob.escape(stem) + ".part[0-9][0-9][0-9]" + ext)) or [src]
    # The blobs folder sits at the top of the export: look upwards from the session file
    d = os.path.dirname(os.path.abspath(src))
    while not os.path.isdir(os.path.join(d, "blobs")):
        if os.path.dirname(d) == d:
            print("no blobs folder found above " + src)
            return 1
        d = os.path.dirname(d)
    blob_dir = os.path.join(d, "blobs")

    def put_back(m):
        with open(os.path.join(blob_dir, m.group(1).decode()), "rb") as f:
            return b'"' + base64.b64encode(f.read()) + b'"'

    with open(out, "wb") as w:
        for p in parts:
            with open(p, "rb") as f:
                w.write(REF.sub(put_back, f.read()))
    print(f"{len(parts)} part(s) -> {out}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
