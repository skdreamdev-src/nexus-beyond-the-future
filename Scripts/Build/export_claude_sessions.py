"""Export this project's Claude Code sessions into the private sessions repository (owner's request 2026-11-30, ADR-029).

The export goes to NexusClaudeSessions/ next to this repository: a git repository of its own, pushed to the private
GitHub repository nexus-claude-sessions. This (public) repository never holds the sessions.

Claude Code keeps each session as JSON lines under ~/.claude/projects/<folder key>/, where the key is the working
folder with every character other than a letter or digit replaced by "-". Two keys belong to NEXUS: the VS Code
workspace (the folder above this repository) and the repository itself (the headless daily-improvement sessions).

What the export changes, and nothing else:
- Images (PNG, JPEG, GIF, WebP) and PDFs held as base64 are written once to blobs/<sha256>.<ext>
  (stored through Git LFS) and replaced in the text by "@blob:<sha256>.<ext>". restore_claude_session.py puts
  them back, byte for byte. Other base64 (thinking-block signatures) stays in the text.
- Email addresses (other than noreply and example addresses) and anything shaped like an access token or private
  key are replaced by "[email-redacted]" / "[redacted-<kind>]" before anything is written.
- Files over 10 MB are split at line boundaries into <name>.part001<ext>, part002, ... Sessions only grow at the
  end, so finished parts never change again and each push carries only new text.
Sources that Claude Code later deletes (it cleans up old transcripts) stay in the export.

Usage:  python -I Scripts/Build/export_claude_sessions.py [--out ../NexusClaudeSessions] [--state Saved/ClaudeSessionSync/state.json]
Exit codes: 0 done, 1 error, 3 a token pattern survived in an output (that output is removed; do not commit).
Standard library only.
"""
import argparse
import base64
import hashlib
import json
import os
import re
import sys
import time

PART_BYTES = 10_000_000
MIN_B64 = 1000
TEXT_EXT = {".jsonl", ".json", ".txt", ".md", ".js", ".log", ".csv", ".ps1", ".py", ".html"}

B64 = re.compile(rb'"([A-Za-z0-9+/]{%d,}={0,2})"' % MIN_B64)
SECRETS = [
    ("github-token", re.compile(rb"\bgh[pousr]_[A-Za-z0-9]{30,}")),
    ("github-pat", re.compile(rb"\bgithub_pat_[A-Za-z0-9_]{40,}")),
    ("anthropic-key", re.compile(rb"\bsk-ant-[A-Za-z0-9_\-]{20,}")),
    ("api-key", re.compile(rb"\bsk-(?:proj-)?[A-Za-z0-9]{32,}")),
    ("aws-key", re.compile(rb"\bAKIA[0-9A-Z]{16}\b")),
    ("google-key", re.compile(rb"\bAIza[0-9A-Za-z_\-]{35}")),
    ("slack-token", re.compile(rb"\bxox[abposr]-[A-Za-z0-9\-]{10,}")),
    ("private-key", re.compile(rb"-----BEGIN [A-Z ]*PRIVATE KEY-----.*?-----END [A-Z ]*PRIVATE KEY-----", re.S)),
    ("bearer", re.compile(rb"(?<=[Bb]earer )[A-Za-z0-9\-_.=]{30,}")),
]
# Not preceded by a backslash, so the "n" of an escaped "\n" in front of an address is never swallowed
EMAIL = re.compile(rb"(?<![\\A-Za-z0-9._%+\-])[A-Za-z0-9._%+\-]+@[A-Za-z0-9\-]+(?:\.[A-Za-z0-9\-]+)*\.[A-Za-z]{2,}")
KEEP_EMAIL = (b"noreply", b"no-reply", b"@example.com", b"@example.org", b"@anthropic.com")
MAGIC = [(b"\x89PNG", ".png"), (b"\xff\xd8\xff", ".jpg"), (b"GIF8", ".gif"), (b"%PDF", ".pdf")]


def folder_key(path):
    return re.sub(r"[^A-Za-z0-9]", "-", os.path.abspath(path)).lower()


def blob_ext(raw):
    for magic, ext in MAGIC:
        if raw.startswith(magic):
            return ext
    if raw[:4] == b"RIFF" and raw[8:12] == b"WEBP":
        return ".webp"
    return ".bin"


class Exporter:
    def __init__(self, out_dir):
        self.out = out_dir
        self.blob_dir = os.path.join(out_dir, "blobs")
        os.makedirs(self.blob_dir, exist_ok=True)
        self.known_blobs = set(os.listdir(self.blob_dir))
        self.stats = {"blobs_new": 0, "redacted": {}, "files": 0, "parts_written": 0}

    def _blob(self, m):
        s = m.group(1)
        try:
            raw = base64.b64decode(s, validate=True)
        except ValueError:
            return m.group(0)
        if base64.b64encode(raw) != s:  # only exact round trips are replaced
            return m.group(0)
        ext = blob_ext(raw)
        if ext == ".bin":  # opaque data such as thinking-block signatures stays inline
            return m.group(0)
        name = hashlib.sha256(raw).hexdigest() + ext
        if name not in self.known_blobs:
            tmp = os.path.join(self.blob_dir, name + ".tmp")
            with open(tmp, "wb") as f:
                f.write(raw)
            os.replace(tmp, os.path.join(self.blob_dir, name))
            self.known_blobs.add(name)
            self.stats["blobs_new"] += 1
        return b'"@blob:' + name.encode() + b'"'

    def _count(self, kind, n):
        if n:
            self.stats["redacted"][kind] = self.stats["redacted"].get(kind, 0) + n

    def transform(self, data):
        data = B64.sub(self._blob, data)
        for kind, rx in SECRETS:
            data, n = rx.subn(b"[redacted-" + kind.encode() + b"]", data)
            self._count(kind, n)

        def email(m):
            addr = m.group(0)
            if any(k in addr.lower() for k in KEEP_EMAIL):
                return addr
            self._count("email", 1)
            return b"[email-redacted]"

        return EMAIL.sub(email, data)

    def export_file(self, src, rel_out):
        """Returns the list of output paths (relative to out) written for this source."""
        with open(src, "rb") as f:
            data = f.read()
        ext = os.path.splitext(src)[1].lower()
        if ext not in TEXT_EXT:
            if len(data) > 50_000_000:
                print(f"skipped (binary over 50 MB): {src}", file=sys.stderr)
                return []
            return [self._write(rel_out, data)]
        # A session being written right now may end in half a line: keep only whole lines
        if ext == ".jsonl" and data and not data.endswith(b"\n"):
            data = data[: data.rfind(b"\n") + 1]
        lines = data.splitlines(keepends=True)
        parts, cur, size = [], [], 0
        for line in lines:
            t = self.transform(line)
            if cur and size + len(t) > PART_BYTES:
                parts.append(b"".join(cur))
                cur, size = [], 0
            cur.append(t)
            size += len(t)
        if cur or not parts:
            parts.append(b"".join(cur))
        if len(parts) == 1:
            return [self._write(rel_out, parts[0])]
        stem, ext = os.path.splitext(rel_out)
        return [self._write(f"{stem}.part{i + 1:03d}{ext}", p) for i, p in enumerate(parts)]

    def _write(self, rel, content):
        dst = os.path.join(self.out, rel)
        if os.path.exists(dst) and os.path.getsize(dst) == len(content):
            with open(dst, "rb") as f:
                if f.read() == content:
                    return rel
        os.makedirs(os.path.dirname(dst), exist_ok=True)
        tmp = dst + ".tmp"
        with open(tmp, "wb") as f:
            f.write(content)
        os.replace(tmp, dst)
        self.stats["parts_written"] += 1
        return rel


def main():
    repo = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
    ap = argparse.ArgumentParser()
    ap.add_argument("--out", default=os.path.join(os.path.dirname(repo), "NexusClaudeSessions"))
    ap.add_argument("--state", default=os.path.join(repo, "Saved", "ClaudeSessionSync", "state.json"))
    ap.add_argument("--projects", default=os.path.join(os.path.expanduser("~"), ".claude", "projects"))
    args = ap.parse_args()

    labels = {folder_key(os.path.dirname(repo)): "workspace", folder_key(repo): "nexus"}
    sources = [(labels[d.lower()], os.path.join(args.projects, d))
               for d in sorted(os.listdir(args.projects)) if d.lower() in labels]
    if not sources:
        print("no Claude session folders found for this project", file=sys.stderr)
        return 1

    state = {}
    if os.path.exists(args.state):
        with open(args.state, encoding="utf-8") as f:
            state = json.load(f)
    ex = Exporter(args.out)
    t0 = time.time()
    for label, root in sources:
        for dp, dn, fn in os.walk(root):
            dn.sort()
            for name in sorted(fn):
                src = os.path.join(dp, name)
                rel = os.path.join(label, os.path.relpath(src, root)).replace("\\", "/")
                st = os.stat(src)
                sig = [st.st_size, st.st_mtime_ns]
                old = state.get(rel)
                if old and old["sig"] == sig and all(os.path.exists(os.path.join(args.out, o)) for o in old["out"]):
                    continue
                outs = ex.export_file(src, rel)
                ex.stats["files"] += 1
                for stale in set(old["out"] if old else []) - set(outs):
                    p = os.path.join(args.out, stale)
                    if os.path.exists(p):
                        os.remove(p)
                state[rel] = {"sig": sig, "out": outs}
                # Final check on what was just written: no token pattern may survive
                for o in outs:
                    with open(os.path.join(args.out, o), "rb") as f:
                        body = f.read()
                    for kind, rx in SECRETS:
                        if rx.search(body):
                            os.remove(os.path.join(args.out, o))
                            state.pop(rel, None)
                            print(f"SECRET CHECK FAILED ({kind}) in {o}; output removed", file=sys.stderr)
                            return 3
    os.makedirs(os.path.dirname(args.state), exist_ok=True)
    tmp = args.state + ".tmp"
    with open(tmp, "w", encoding="utf-8") as f:
        json.dump(state, f, indent=0, sort_keys=True)
    os.replace(tmp, args.state)
    s = ex.stats
    red = ", ".join(f"{k} {v}" for k, v in sorted(s["redacted"].items())) or "none"
    print(f"sessions exported in {time.time() - t0:.1f}s: {s['files']} changed source files, "
          f"{s['parts_written']} output files written, {s['blobs_new']} new blobs, redacted: {red}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
