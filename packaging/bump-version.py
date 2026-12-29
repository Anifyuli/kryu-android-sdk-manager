#!/usr/bin/env python3
"""Bump Kryu to a new version in every file packaging/README.md lists.

    python3 packaging/bump-version.py 1.2.0 "One-sentence summary." "Bullet" "Bullet" ...

The summary heads the CHANGELOG section and the AppStream release; the
bullets go into the spec, .changes and debian/changelog entries. The new
CHANGELOG heading goes right below [Unreleased], so what was listed there
becomes the new version's. Review with `git diff`, then commit, tag and push.
"""
import datetime
import email.utils
import html
import re
import sys
import textwrap
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
MAINTAINER = "Anifyuli <anifyuliansyah@gmail.com>"
REPO = "https://github.com/Anifyuli/kryu-android-sdk-manager"
METAINFO = "resources/desktop/io.github.anifyuli.kryu_android_sdk_manager.metainfo.xml"


def edit(path, fn):
    p = ROOT / path
    old = p.read_text()
    new = fn(old)
    if new == old:
        sys.exit(f"{path}: nothing changed")
    p.write_text(new)


def sub1(pattern, repl):
    def fn(s):
        out, n = re.subn(pattern, repl, s, count=1, flags=re.M)
        if n != 1:
            sys.exit(f"pattern not found: {pattern}")
        return out
    return fn


def main():
    if len(sys.argv) < 4 or not re.fullmatch(r"\d+\.\d+\.\d+", sys.argv[1]):
        sys.exit(__doc__)
    ver, summary, bullets = sys.argv[1], sys.argv[2], sys.argv[3:]
    old = (ROOT / "VERSION.txt").read_text().strip()
    now = datetime.datetime.now().astimezone()
    utc = now.astimezone(datetime.timezone.utc)

    (ROOT / "VERSION.txt").write_text(ver + "\n")
    for spec in ("kryu-android-sdk-manager.spec", "packaging/opensuse/kryu-android-sdk-manager.spec"):
        edit(spec, sub1(r"^(Version:\s+)\S+", rf"\g<1>{ver}"))
    entry = f"* {now:%a %b %d %Y} {MAINTAINER} - {ver}-1\n" + "".join(f"- {b}\n" for b in bullets) + "\n"
    edit("kryu-android-sdk-manager.spec", sub1(r"^%changelog\n", lambda m: m.group(0) + entry))
    edit("packaging/opensuse/kryu-android-sdk-manager.changes", lambda s:
         "-" * 67 + f"\n{utc:%a %b %d %H:%M:%S UTC %Y} - {MAINTAINER}\n\n- Update to {ver}:\n"
         + "".join(f"  * {b}\n" for b in bullets) + "\n" + s)
    edit("packaging/obs/kryu-android-sdk-manager.dsc", lambda s: s
         .replace(f"Version: {old}-1", f"Version: {ver}-1")
         .replace(f"-{old}.tar.gz", f"-{ver}.tar.gz"))
    edit("debian/changelog", lambda s:
         f"kryu-android-sdk-manager ({ver}-1) unstable; urgency=medium\n\n"
         + "".join(f"  * {b.rstrip('.')}.\n" for b in bullets)
         + f"\n -- {MAINTAINER}  {email.utils.format_datetime(now)}\n\n" + s)
    for path in ("packaging/windows/kryu.wxs", ".github/workflows/release.yml"):
        edit(path, lambda s: s.replace(old, ver))
    # FlatPark package metainfo releases are updated by the FlatPark updater from resolve-update.sh.

    para = textwrap.fill(summary, 76, break_on_hyphens=False)
    edit("CHANGELOG.md", lambda s: sub1(r"^## \[Unreleased\]\n\n", rf"\g<0>## [{ver}] - {now:%Y-%m-%d}\n\n{para}\n\n")(
        sub1(r"^\[\d+\.\d+\.\d+\]: ", f"[{ver}]: {REPO}/releases/tag/v{ver}\n\\g<0>")(s)))
    release = (f'    <release version="{ver}" date="{now:%Y-%m-%d}">\n'
               f'      <url type="details">{REPO}/releases/tag/v{ver}</url>\n'
               f'      <description><p>{html.escape(summary, quote=False)}</p></description>\n'
               f'    </release>\n')
    edit(METAINFO, sub1(r"^  <releases>\n", lambda m: m.group(0) + release))
    print(f"{old} -> {ver}: review with git diff")


if __name__ == "__main__":
    main()
