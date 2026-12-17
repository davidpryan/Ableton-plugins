#!/usr/bin/env python3
"""Turn preset-dumper JSON into an Ableton Live User Library pack of .adv presets.

Usage:
    make_pack.py <dumps-dir> <out-dir> [--plugins-root plugins]

<dumps-dir> holds one <plugin-folder>.json per plug-in (written by the
preset-dumper tool) plus <plugin-folder>.moduleinfo.json (the VST3 bundle's
Contents/Resources/moduleinfo.json), which gives the VST3 class ID that Live
uses to find the installed plug-in.

The result is laid out like a User Library, so it can be copied (or installed)
straight into Live's User Library folder:

    <out-dir>/Presets/Instruments/OlAudio/<Plug-in>/<Preset>.adv
    <out-dir>/Presets/Audio Effects/OlAudio/<Plug-in>/<Preset>.adv

Each .adv is a gzipped Live device preset holding a VST3 plug-in device whose
ProcessorState/ControllerState are the exact bytes the plug-in itself returned
for that factory preset, so clicking it in Live's browser loads the plug-in with
that preset dialled in.
"""

import argparse
import gzip
import json
import re
import sys
from pathlib import Path
from xml.sax.saxutils import quoteattr

VENDOR_FOLDER = "OlAudio"

# Live 11 schema: Live 11 and 12 both open it (12 upgrades on load).
HEADER = ('<?xml version="1.0" encoding="UTF-8"?>\n'
          '<Ableton MajorVersion="5" MinorVersion="11.0_433" SchemaChangeCount="3" '
          'Creator="Ableton Live 11.3.13" Revision="">\n')


README = """OlAudio presets for Ableton Live
================================

One-click Live presets for the OlAudio plug-ins' factory presets.

Install
-------
1. Install the plug-ins (VST3) and make sure VST3 plug-ins are on in
   Live > Settings > Plug-ins.
2. Copy the "Presets" folder into your Live User Library, merging it with the
   one there:
     macOS:   ~/Music/Ableton/User Library
     Windows: Documents\\Ableton\\User Library
   (Live shows where yours is in Settings > Library.)
3. In Live's browser open User Library > Presets > Instruments or Audio Effects
   > OlAudio, and click or drag a preset onto a track.
"""


def load_relaxed_json(path):
    """moduleinfo.json is JSON5-ish (trailing commas); strip those before parsing."""
    text = path.read_text(encoding="utf-8")
    text = re.sub(r",(\s*[}\]])", r"\1", text)
    return json.loads(text)


def class_id(moduleinfo):
    for cls in moduleinfo.get("Classes", []):
        if cls.get("Category") == "Audio Module Class":
            return cls["CID"]
    raise ValueError("no Audio Module Class in moduleinfo.json")


def uid_fields(cid_hex):
    """VST3 class ID (32 hex chars) -> Live's four signed 32-bit Uid fields."""
    if not re.fullmatch(r"[0-9A-Fa-f]{32}", cid_hex):
        raise ValueError("bad CID %r" % cid_hex)
    out = []
    for i in range(4):
        v = int(cid_hex[i * 8:(i + 1) * 8], 16)
        out.append(v - (1 << 32) if v >= (1 << 31) else v)
    return out


def hex_block(hex_str, indent):
    """Live writes binary buffers as uppercase hex, 80 chars a line."""
    if not hex_str:
        return ""
    pad = "\t" * indent
    lines = [hex_str[i:i + 80] for i in range(0, len(hex_str), 80)]
    return "\n" + "".join(pad + l + "\n" for l in lines) + "\t" * (indent - 1)


def uid_xml(fields, indent):
    pad = "\t" * indent
    rows = "".join('%s\t<Fields.%d Value="%d" />\n' % (pad, i, v) for i, v in enumerate(fields))
    return "%s<Uid>\n%s%s</Uid>\n" % (pad, rows, pad)


def build_adv(plugin_name, fields, is_instrument, n_in, n_out, preset_name, proc_hex, ctrl_hex):
    device_type = 1 if is_instrument else 2
    t = "\t"
    x = []
    x.append(HEADER)
    x.append(t + '<PluginDevice Id="0">\n')
    for line in [
        '<LomId Value="0" />',
        '<LomIdView Value="0" />',
        '<IsExpanded Value="true" />',
    ]:
        x.append(t * 2 + line + "\n")
    x.append(t * 2 + "<On>\n"
             + t * 3 + '<LomId Value="0" />\n'
             + t * 3 + '<Manual Value="true" />\n'
             + t * 3 + '<AutomationTarget Id="1">\n'
             + t * 4 + '<LockEnvelope Value="0" />\n'
             + t * 3 + "</AutomationTarget>\n"
             + t * 3 + "<MidiCCOnOffThresholds>\n"
             + t * 4 + '<Min Value="64" />\n'
             + t * 4 + '<Max Value="127" />\n'
             + t * 3 + "</MidiCCOnOffThresholds>\n"
             + t * 2 + "</On>\n")
    for line in [
        '<ModulationSourceCount Value="0" />',
        '<ParametersListWrapper LomId="0" />',
        '<Pointee Id="2" />',
        '<LastSelectedTimeableIndex Value="0" />',
        '<LastSelectedClipEnvelopeIndex Value="0" />',
        '<LastPresetRef>\n\t\t\t<Value />\n\t\t</LastPresetRef>',
        '<LockedScripts />',
        '<IsFolded Value="false" />',
        '<ShouldShowPresetName Value="true" />',
        '<UserName Value=%s />' % quoteattr(preset_name),
        '<Annotation Value="" />',
        '<SourceContext>\n\t\t\t<Value />\n\t\t</SourceContext>',
        '<OverwriteProtectionNumber Value="2816" />',
    ]:
        x.append(t * 2 + line + "\n")

    x.append(t * 2 + "<PluginDesc>\n")
    x.append(t * 3 + '<Vst3PluginInfo Id="0">\n')
    for line in [
        '<WinPosX Value="-1" />',
        '<WinPosY Value="-1" />',
        '<NumAudioInputs Value="%d" />' % max(0, n_in // 2),
        '<NumAudioOutputs Value="%d" />' % max(1, n_out // 2),
        '<IsPlaceholderDevice Value="false" />',
    ]:
        x.append(t * 4 + line + "\n")
    x.append(t * 4 + "<Preset>\n")
    x.append(t * 5 + '<Vst3Preset Id="0">\n')
    for line in [
        '<OverwriteProtectionNumber Value="2816" />',
        '<ParameterSettings />',
        '<IsOn Value="true" />',
        '<PowerMacroControlIndex Value="-1" />',
        '<PowerMacroMappingRange>\n\t\t\t\t\t\t\t<Min Value="64" />\n\t\t\t\t\t\t\t<Max Value="127" />\n\t\t\t\t\t\t</PowerMacroMappingRange>',
        '<IsFolded Value="false" />',
        '<StoredAllParameters Value="true" />',
        '<DeviceLomId Value="0" />',
        '<DeviceViewLomId Value="0" />',
        '<IsOnLomId Value="0" />',
        '<ParametersListWrapperLomId Value="0" />',
    ]:
        x.append(t * 6 + line + "\n")
    x.append(uid_xml(fields, 6))
    x.append(t * 6 + '<DeviceType Value="%d" />\n' % device_type)
    x.append(t * 6 + "<ProcessorState>%s</ProcessorState>\n" % hex_block(proc_hex, 7))
    x.append(t * 6 + "<ControllerState>%s</ControllerState>\n" % hex_block(ctrl_hex, 7))
    x.append(t * 6 + '<Name Value=%s />\n' % quoteattr(preset_name))
    x.append(t * 6 + "<PresetRef />\n")
    x.append(t * 5 + "</Vst3Preset>\n")
    x.append(t * 4 + "</Preset>\n")
    x.append(t * 4 + '<Name Value=%s />\n' % quoteattr(plugin_name))
    x.append(uid_xml(fields, 4))
    x.append(t * 4 + '<DeviceType Value="%d" />\n' % device_type)
    x.append(t * 3 + "</Vst3PluginInfo>\n")
    x.append(t * 2 + "</PluginDesc>\n")
    x.append(t * 2 + '<MpeEnabled Value="0" />\n')
    x.append(t * 2 + "<ParameterList />\n")
    x.append(t + "</PluginDevice>\n")
    x.append("</Ableton>\n")
    return "".join(x)


def safe_filename(name):
    name = re.sub(r'[<>:"/\\|?*\x00-\x1f]', "-", name).strip(" .")
    return name or "Preset"


def write_gz(path, text):
    path.parent.mkdir(parents=True, exist_ok=True)
    # mtime=0 keeps the output byte-identical between runs.
    with open(path, "wb") as raw, gzip.GzipFile(fileobj=raw, mode="wb", mtime=0) as gz:
        gz.write(text.encode("utf-8"))


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("dumps")
    ap.add_argument("out")
    args = ap.parse_args()

    dumps = Path(args.dumps)
    out = Path(args.out)
    index = []
    skipped = []
    failures = 0

    for dump_path in sorted(dumps.glob("*.json")):
        if dump_path.name.endswith(".moduleinfo.json"):
            continue
        folder = dump_path.stem
        info_path = dumps / (folder + ".moduleinfo.json")
        try:
            dump = json.loads(dump_path.read_text(encoding="utf-8"))
            fields = uid_fields(class_id(load_relaxed_json(info_path)))
        except Exception as e:  # noqa: BLE001 - report and carry on with the others
            print("!! %s: %s" % (folder, e), file=sys.stderr)
            failures += 1
            continue

        name = dump["name"]
        if len(dump.get("presets", [])) < 2:
            # The plug-in only exposes one program to the host, so its factory
            # presets live in its own menu and can't be captured from outside.
            print("-- %-21s no host-visible factory presets, skipped" % name)
            skipped.append(folder)
            continue
        category = "Instruments" if dump.get("isInstrument") else "Audio Effects"
        target = out / "Presets" / category / VENDOR_FOLDER / safe_filename(name)
        written, used = [], set()

        for p in dump.get("presets", []):
            if p.get("duplicateOf", -1) >= 0:
                continue  # same state as an earlier program (e.g. unused slots)
            pname = p["name"].strip() or "Preset %d" % (p["index"] + 1)
            fname = safe_filename(pname)
            stem, n = fname, 2
            while fname.lower() in used:
                fname = "%s %d" % (stem, n)
                n += 1
            used.add(fname.lower())
            adv = build_adv(name, fields, bool(dump.get("isInstrument")),
                            int(dump.get("numInputs", 2)), int(dump.get("numOutputs", 2)),
                            pname, p["processorState"], p.get("controllerState", ""))
            write_gz(target / (fname + ".adv"), adv)
            written.append(pname)

        index.append({"folder": folder, "plugin": name, "category": category, "presets": written})
        print("%-24s %3d presets -> %s" % (name, len(written), target.relative_to(out)))

    (out / "Presets").mkdir(parents=True, exist_ok=True)
    (out / "README.txt").write_text(README, encoding="utf-8")
    (out / "pack-index.json").write_text(json.dumps({"plugins": index, "skipped": skipped}, indent=1), encoding="utf-8")
    total = sum(len(i["presets"]) for i in index)
    print("\n%d plug-ins, %d presets, %d skipped, %d failures" % (len(index), total, len(skipped), failures))
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
