#!/usr/bin/env python3
"""check_pack.py <pack-dir>: every .adv must be gzipped XML holding one VST3 plug-in
device with a class ID and a non-empty processor state."""
import gzip
import sys
import xml.etree.ElementTree as ET
from pathlib import Path

root = Path(sys.argv[1])
files = sorted(root.rglob("*.adv"))
bad = 0
for f in files:
    try:
        doc = ET.fromstring(gzip.decompress(f.read_bytes()))
        info = doc.find("./PluginDevice/PluginDesc/Vst3PluginInfo")
        assert info is not None, "no Vst3PluginInfo"
        assert len(info.findall("./Uid/*")) == 4, "Uid needs 4 fields"
        state = info.findtext("./Preset/Vst3Preset/ProcessorState", "").split()
        blob = bytes.fromhex("".join(state))
        assert blob, "empty ProcessorState"
    except Exception as e:  # noqa: BLE001
        print("BAD %s: %s" % (f, e))
        bad += 1
print("%d presets checked, %d bad" % (len(files), bad))
if not files or bad:
    sys.exit(1)
