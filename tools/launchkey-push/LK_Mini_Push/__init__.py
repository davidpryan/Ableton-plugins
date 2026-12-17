"""LK Mini Push - Push and Move style control of Ableton Live from a
Novation Launchkey Mini MK4.

Install: copy this folder to your User Library's "Remote Scripts" folder, then
pick "LK_Mini_Push" as a Control Surface in Live's Link, Tempo & MIDI settings
with Input and Output set to the Launchkey Mini MK4 DAW port.
"""

from .surface import LKMiniPush


def create_instance(c_instance):
    return LKMiniPush(c_instance)


def get_capabilities():
    try:
        from _Framework.Capabilities import (  # type: ignore
            CONTROLLER_ID_KEY, NOTES_CC, PORTS_KEY, REMOTE, SCRIPT, controller_id, inport, outport)
    except Exception:
        return {}
    # No auto-load: Live's own Launchkey script stays the default until you pick this one.
    return {
        CONTROLLER_ID_KEY: controller_id(vendor_id=4661, product_ids=[321, 322],
                                         model_name=["Launchkey Mini MK4 25", "Launchkey Mini MK4 37"]),
        PORTS_KEY: [inport(props=[NOTES_CC]), inport(props=[NOTES_CC, SCRIPT, REMOTE]),
                    outport(props=[]), outport(props=[NOTES_CC, SCRIPT, REMOTE])],
    }
