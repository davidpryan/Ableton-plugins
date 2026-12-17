#!/usr/bin/env python3
"""Write the Distribution XML, welcome page and uninstall script for the all-in-one installer.

    make-distribution.py <components-root> <repo-root> <version> <out-dir>

<components-root> holds one folder per plug-in, each with the meta.env and component
.pkgs that build-plugin.sh writes when EXPORT_COMPONENTS=1. Writes, in <out-dir>:
    distribution.xml, resources/welcome.html, resources/conclusion.html,
    uninstall.command, plugins.txt
"""
import html
import os
import pathlib
import re
import shlex
import sys

comp_root, repo_root, version, out_dir = map(pathlib.Path, sys.argv[1:5])
version = str(version)
out_dir.mkdir(parents=True, exist_ok=True)
(out_dir / "resources").mkdir(exist_ok=True)


def read_meta(path):
    meta = {}
    for line in path.read_text().splitlines():
        if "=" in line:
            k, v = line.split("=", 1)
            vals = shlex.split(v)
            meta[k] = vals[0] if vals else ""
    return meta


def summary(plugin):
    """First sentence of the plug-in README's first paragraph, without Markdown."""
    readme = repo_root / "plugins" / plugin / "README.md"
    if not readme.exists():
        return ""
    for para in re.split(r"\n\s*\n", readme.read_text(errors="replace")):
        para = para.strip()
        if not para or para.startswith(("#", "!", "|", "-", "*", "```", "<")):
            continue
        text = re.sub(r"\[([^\]]*)\]\([^)]*\)", r"\1", para)
        text = re.sub(r"[*_`]", "", " ".join(text.split()))
        m = re.match(r"(.+?[.!?])(\s|$)", text)
        text = m.group(1) if m else text
        return text if len(text) <= 240 else text[:237].rstrip() + "..."
    return ""


def midi_out(plugin):
    cm = repo_root / "plugins" / plugin / "CMakeLists.txt"
    return cm.exists() and re.search(r"NEEDS_MIDI_OUTPUT\s+TRUE", cm.read_text()) is not None


plugins = []
for meta_file in sorted(comp_root.glob("*/meta.env")):
    meta = read_meta(meta_file)
    folder = meta_file.parent
    meta["vst3_pkg"] = f"{meta['SLUG']}-vst3.pkg"
    meta["au_pkg"] = f"{meta['SLUG']}-au.pkg" if meta.get("HAS_AU") == "1" else ""
    for key in ("vst3_pkg", "au_pkg"):
        if meta[key] and not (folder / meta[key]).exists():
            sys.exit(f"{folder / meta[key]} is missing")
    meta["folder"] = str(folder)
    meta["summary"] = summary(meta["PLUGIN"])
    meta["midi_out"] = midi_out(meta["PLUGIN"])
    plugins.append(meta)

if not plugins:
    sys.exit(f"No */meta.env under {comp_root}")
plugins.sort(key=lambda m: m["PRODUCT"].lower())

slugs = [m["SLUG"] for m in plugins]
dupes = {s for s in slugs if slugs.count(s) > 1}
if dupes:
    sys.exit(f"Two plug-ins share a package name: {', '.join(sorted(dupes))}")

q = lambda s: html.escape(str(s), quote=True)

outline, choices, refs = [], [], []
for m in plugins:
    cid = m["SLUG"]
    formats = "VST3 and AU" if m["au_pkg"] else "VST3"
    desc = f"{m['PRODUCT']} {m['VERSION']} ({formats}). {m['summary']}".strip()
    if m["midi_out"]:
        desc += " Use the VST3 in Live: Live can't take MIDI out of an AU."
    sub = [("vst3", m["vst3_pkg"], f"{m['ID_BASE']}.vst3", "VST3",
            f"/Library/Audio/Plug-Ins/VST3/{m['VST3_BUNDLE']}")]
    if m["au_pkg"]:
        sub.append(("au", m["au_pkg"], f"{m['ID_BASE']}.au", "Audio Unit",
                    f"/Library/Audio/Plug-Ins/Components/{m['AU_BUNDLE']}"))
    outline.append(f'    <line choice="{q(cid)}">')
    choices.append(f'  <choice id="{q(cid)}" title="{q(m["PRODUCT"])}" description="{q(desc)}"/>')
    for fmt, pkg, pkg_id, label, dest in sub:
        outline.append(f'      <line choice="{q(cid)}.{fmt}"/>')
        choices.append(
            f'  <choice id="{q(cid)}.{fmt}" title="{q(label)}" description="{q("Installs " + dest)}">\n'
            f'    <pkg-ref id="{q(pkg_id)}"/>\n  </choice>')
        refs.append(f'  <pkg-ref id="{q(pkg_id)}" version="{q(m["VERSION"])}" onConclusion="none">#{q(pkg)}</pkg-ref>')
    outline.append("    </line>")

presets_pkg = os.environ.get("BUNDLE_PRESETS_PKG", "")
presets_count = os.environ.get("BUNDLE_PRESETS_COUNT", "")
if presets_pkg:
    pid = "com.olaudio.abletonpresets"
    outline.append('    <line choice="ableton-presets"/>')
    choices.append(
        f'  <choice id="ableton-presets" title="Ableton presets" description="'
        + q(f"{presets_count} one-click presets for Live's browser (User Library > Presets > OlAudio). "
            "They load the VST3 versions. Copied into your ~/Music/Ableton/User Library.")
        + f'">\n    <pkg-ref id="{pid}"/>\n  </choice>')
    refs.append(f'  <pkg-ref id="{pid}" version="{q(version)}" onConclusion="none">#{q(presets_pkg)}</pkg-ref>')

dist = f"""<?xml version="1.0" encoding="utf-8"?>
<installer-gui-script minSpecVersion="2">
  <title>OlAudio Plug-ins {q(version)}</title>
  <welcome file="welcome.html" mime-type="text/html"/>
  <conclusion file="conclusion.html" mime-type="text/html"/>
  <options customize="allow" require-scripts="false" rootVolumeOnly="true" hostArchitectures="arm64,x86_64"/>
  <domains enable_localSystem="true"/>
  <os-version min="11.0"/>
  <choices-outline>
{chr(10).join(outline)}
  </choices-outline>
{chr(10).join(choices)}
{chr(10).join(refs)}
</installer-gui-script>
"""
(out_dir / "distribution.xml").write_text(dist)

midi = [m["PRODUCT"] for m in plugins if m["midi_out"]]
rows = "\n".join(
    f"<li><b>{q(m['PRODUCT'])}</b> {q(m['VERSION'])}"
    f"{'' if m['au_pkg'] else ' (VST3 only)'}</li>" for m in plugins)
style = ("<style>body{font:13px -apple-system,Helvetica,sans-serif;margin:0 4px}"
         "ul{columns:2;padding-left:18px;margin:6px 0}li{margin:1px 0}h3{margin:10px 0 4px}</style>")
presets_line = ""
if presets_pkg:
    presets_line = (f"<p>It also adds <b>{q(presets_count)} Ableton presets</b> to your User Library, so each "
                    f"plug-in's factory sounds load in one click from Live's browser.</p>")
welcome = f"""<!DOCTYPE html><html><head><meta charset="utf-8">{style}</head><body>
<p>This installs <b>{len(plugins)} OlAudio plug-ins</b> for Ableton Live and other hosts, as universal
(Apple Silicon and Intel) VST3 and Audio Unit plug-ins, into <code>/Library/Audio/Plug-Ins</code>.</p>
{presets_line}
<p>Click <b>Customize</b> on the Installation Type step to pick which plug-ins and formats to install.</p>
<ul>
{rows}
</ul>
</body></html>
"""
(out_dir / "resources" / "welcome.html").write_text(welcome)

midi_note = ""
if midi:
    midi_note = (f"<p><b>MIDI plug-ins</b> ({q(', '.join(midi))}): Live can't take MIDI out of an "
                 f"Audio Unit, so load the VST3 of these.</p>")
presets_note = ""
if presets_pkg:
    presets_note = ("<p><b>Presets:</b> in Live's browser, open User Library &gt; Presets &gt; Instruments or "
                    "Audio Effects &gt; OlAudio and double-click one. A copy is kept in "
                    "/Library/Application Support/OlAudio/Ableton Presets for other user accounts.</p>")
conclusion = f"""<!DOCTYPE html><html><head><meta charset="utf-8">{style}</head><body>
<h3>In Ableton Live</h3>
<p>Open <b>Live &gt; Settings &gt; Plug-Ins</b>, turn on <b>Use VST3 Plug-In System Folders</b> and
<b>Use Audio Units v2</b>, then click <b>Rescan</b>. The plug-ins appear under Plug-Ins in Live's
browser.</p>
{midi_note}
{presets_note}
<p>If an Audio Unit doesn't show, log out and back in (or run
<code>killall -9 AudioComponentRegistrar</code> in Terminal) and rescan.</p>
<p>To uninstall, run the <code>uninstall.command</code> that came with this installer.</p>
</body></html>
"""
(out_dir / "resources" / "conclusion.html").write_text(conclusion)

paths, ids = [], []
for m in plugins:
    paths.append(f"/Library/Audio/Plug-Ins/VST3/{m['VST3_BUNDLE']}")
    ids.append(f"{m['ID_BASE']}.vst3")
    if m["au_pkg"]:
        paths.append(f"/Library/Audio/Plug-Ins/Components/{m['AU_BUNDLE']}")
        ids.append(f"{m['ID_BASE']}.au")
uninstall = "#!/bin/bash\n" \
    "# Removes every OlAudio plug-in installed by the all-in-one installer.\n" \
    "set -u\n" \
    f'echo "This removes {len(plugins)} OlAudio plug-ins from /Library/Audio/Plug-Ins."\n' \
    'read -r -p "Continue? [y/N] " a; [ "$a" = y ] || [ "$a" = Y ] || exit 0\n' \
    "sudo -v || exit 1\n" + \
    "".join(f"sudo rm -rf {shlex.quote(p)}\n" for p in paths) + \
    "".join(f"sudo pkgutil --forget {shlex.quote(i)} >/dev/null 2>&1\n" for i in ids) + \
    "sudo rm -rf '/Library/Application Support/OlAudio/Ableton Presets'\n" \
    "sudo pkgutil --forget com.olaudio.abletonpresets >/dev/null 2>&1\n" \
    'for d in "$HOME/Music/Ableton/User Library/Presets"/*/OlAudio; do [ -d "$d" ] && rm -rf "$d"; done\n' \
    "killall -9 AudioComponentRegistrar 2>/dev/null\n" \
    'echo "Done. Rescan plug-ins in Live."\n'
(out_dir / "uninstall.command").write_text(uninstall)
(out_dir / "uninstall.command").chmod(0o755)

(out_dir / "plugins.txt").write_text(
    "".join(f"{m['PLUGIN']}\t{m['PRODUCT']}\t{m['VERSION']}\t{'VST3+AU' if m['au_pkg'] else 'VST3'}\n"
            for m in plugins))
print(f"{len(plugins)} plug-ins, {len(refs)} packages")
