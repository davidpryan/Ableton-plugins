#include "Presets.h"
#include <cstdlib>
#include <cstring>

namespace fr
{
void initValues (float* v)
{
    for (int i = 0; i < kNumParams; ++i) v[i] = paramTable()[i].defV;
}

bool applyPresetSpec (const char* spec, float* v)
{
    initValues (v);
    v[p_rain] = v[p_street] = v[p_room] = v[p_crowd] = 0.f;
    bool ok = true;
    const char* s = spec;
    while (*s)
    {
        while (*s == ' ') ++s;
        if (! *s) break;
        const char* eq = std::strchr (s, '=');
        if (eq == nullptr) return false;
        char key[40] = {};
        const size_t len = (size_t) (eq - s);
        if (len == 0 || len >= sizeof (key)) return false;
        std::memcpy (key, s, len);
        char* end = nullptr;
        const float val = (float) std::strtod (eq + 1, &end);
        if (end == eq + 1) return false;
        const int idx = findParam (key);
        if (idx < 0) ok = false;
        else
        {
            const ParamDef& d = paramTable()[idx];
            v[idx] = val < d.minV ? d.minV : (val > d.maxV ? d.maxV : val);
        }
        s = end;
    }
    return ok;
}

const std::vector<FactoryPreset>& getFactoryPresets()
{
    // surface: 0 Window, 1 Roof, 2 Leaves, 3 Puddle.  humFreq: 0 = 50 Hz, 1 = 60 Hz.
    static const std::vector<FactoryPreset> p = {
        { "Init",                 "Utility",  "rain=0.7 rainIntensity=0.5 space=0.15" },

        // ---- Rain
        { "Light Drizzle",        "Rain",     "rain=0.75 rainIntensity=0.18 rainSurface=2 rainDistance=0.25 space=0.2 movement=0.25" },
        { "Steady Rain",          "Rain",     "rain=0.8 rainIntensity=0.5 rainSurface=0 rainDistance=0.15 space=0.15 movement=0.3" },
        { "Window Rain",          "Rain",     "rain=0.8 rainIntensity=0.55 rainSurface=0 rainDistance=0.1 muffle=0.15 space=0.2" },
        { "Tin Roof Downpour",    "Rain",     "rain=0.85 rainIntensity=0.85 rainSurface=1 rainDistance=0.05 space=0.1 movement=0.4" },
        { "Tin Roof Lullaby",     "Rain",     "rain=0.7 rainIntensity=0.35 rainSurface=1 rainDistance=0.3 space=0.25 tone=-0.2" },
        { "Forest Canopy",        "Rain",     "rain=0.8 rainIntensity=0.55 rainSurface=2 rainDistance=0.3 space=0.3 movement=0.5 tone=-0.1" },
        { "Puddle Walk",          "Rain",     "rain=0.75 rainIntensity=0.4 rainSurface=3 rainDistance=0.2 space=0.15" },
        { "Distant Storm",        "Rain",     "rain=0.6 rainIntensity=0.45 rainSurface=1 rainDistance=0.75 thunder=0.7 space=0.4 movement=0.5 tone=-0.3" },
        { "Thunderstorm",         "Rain",     "rain=0.85 rainIntensity=0.9 rainSurface=1 rainDistance=0.2 thunder=1 space=0.3 movement=0.6" },
        { "Rain On The Tent",     "Rain",     "rain=0.8 rainIntensity=0.5 rainSurface=2 rainDistance=0.05 muffle=0.25 space=0.1 room=0.2 hum=0 aircon=0.1 creaks=0.3" },
        { "Rain Behind Glass",    "Rain",     "rain=0.6 rainIntensity=0.5 rainSurface=0 rainDistance=0.4 muffle=0.55 room=0.5 hum=0.4 aircon=0.3 creaks=0.1 space=0.2" },

        // ---- Street
        { "Quiet Side Street",    "Street",   "street=0.7 trafficDensity=0.2 trafficDistance=0.5 horns=0.05 space=0.2 movement=0.3" },
        { "Busy Avenue",          "Street",   "street=0.8 trafficDensity=0.85 trafficDistance=0.3 horns=0.3 space=0.2 movement=0.3" },
        { "Rush Hour",            "Street",   "street=0.85 trafficDensity=1 trafficDistance=0.25 horns=0.7 space=0.2 movement=0.35" },
        { "Distant City Hum",     "Street",   "street=0.7 trafficDensity=0.5 trafficDistance=0.95 horns=0.1 space=0.35 tone=-0.2" },
        { "Night Traffic",        "Street",   "street=0.7 trafficDensity=0.15 trafficDistance=0.6 horns=0.05 space=0.3 tone=-0.25" },
        { "Wet Road",             "Street",   "street=0.75 trafficDensity=0.5 trafficDistance=0.35 horns=0.15 rain=0.5 rainIntensity=0.35 rainSurface=3 space=0.2" },
        { "Street Café",          "Street",   "street=0.45 trafficDensity=0.3 trafficDistance=0.6 horns=0.1 crowd=0.6 crowdDensity=0.3 crowdDistance=0.3 crowdPitch=0.55 space=0.2" },
        { "Through The Window",   "Street",   "street=0.8 trafficDensity=0.6 trafficDistance=0.4 horns=0.2 muffle=0.6 room=0.4 hum=0.3 aircon=0.2 space=0.2" },
        { "Highway Overpass",     "Street",   "street=0.85 trafficDensity=0.9 trafficDistance=0.15 horns=0 space=0.4 tone=-0.15 movement=0.2" },

        // ---- Room tone
        { "Quiet Room",           "Room",     "room=0.8 hum=0.2 aircon=0.15 creaks=0.15 space=0.1 movement=0.1" },
        { "Fridge Hum 50",        "Room",     "room=0.85 humFreq=0 hum=0.75 aircon=0.1 creaks=0.1 space=0.1 movement=0.05" },
        { "Fridge Hum 60",        "Room",     "room=0.85 humFreq=1 hum=0.75 aircon=0.1 creaks=0.1 space=0.1 movement=0.05" },
        { "Air Conditioning",     "Room",     "room=0.85 hum=0.3 aircon=0.85 creaks=0.05 space=0.15 movement=0.2" },
        { "Old House",            "Room",     "room=0.8 hum=0.3 aircon=0.1 creaks=0.8 space=0.2 movement=0.1 tone=-0.1" },
        { "Server Room",          "Room",     "room=0.85 humFreq=1 hum=0.9 aircon=0.9 creaks=0 space=0.1 tone=0.2" },
        { "Empty Studio",         "Room",     "room=0.6 hum=0.15 aircon=0.1 creaks=0.05 space=0.35 movement=0 lowcut=60" },
        { "Night Apartment",      "Room",     "room=0.7 hum=0.4 aircon=0.1 creaks=0.35 street=0.25 trafficDensity=0.2 trafficDistance=0.8 muffle=0.5 space=0.2" },
        { "Basement",             "Room",     "room=0.85 hum=0.65 aircon=0.35 creaks=0.45 space=0.3 tone=-0.35 highcut=7000" },

        // ---- Crowd
        { "Small Gathering",      "Crowd",    "crowd=0.85 crowdDensity=0.2 crowdDistance=0.3 crowdPitch=0.5 crowdSwell=0.2 space=0.25" },
        { "Restaurant",           "Crowd",    "crowd=0.85 crowdDensity=0.4 crowdDistance=0.35 crowdPitch=0.5 crowdSwell=0.25 room=0.3 hum=0.2 aircon=0.3 creaks=0 space=0.3" },
        { "Pub Murmur",           "Crowd",    "crowd=0.9 crowdDensity=0.6 crowdDistance=0.4 crowdPitch=0.35 crowdSwell=0.4 room=0.2 hum=0.3 aircon=0 creaks=0.15 space=0.3 tone=-0.1" },
        { "Busy Market",          "Crowd",    "crowd=0.85 crowdDensity=0.8 crowdDistance=0.3 crowdPitch=0.6 crowdSwell=0.5 street=0.3 trafficDensity=0.3 trafficDistance=0.6 horns=0.1 space=0.2" },
        { "Stadium Roar",         "Crowd",    "crowd=0.95 crowdDensity=1 crowdDistance=0.55 crowdPitch=0.45 crowdSwell=1 space=0.7 movement=0.5" },
        { "Schoolyard",           "Crowd",    "crowd=0.85 crowdDensity=0.7 crowdDistance=0.45 crowdPitch=0.95 crowdSwell=0.6 space=0.25" },
        { "Lecture Hall Murmur",  "Crowd",    "crowd=0.7 crowdDensity=0.55 crowdDistance=0.6 crowdPitch=0.5 crowdSwell=0.15 room=0.3 hum=0.2 aircon=0.5 creaks=0.1 space=0.55" },
        { "Next Room Party",      "Crowd",    "crowd=0.9 crowdDensity=0.7 crowdDistance=0.5 crowdPitch=0.5 crowdSwell=0.45 muffle=0.7 room=0.2 hum=0.1 aircon=0.1 creaks=0 space=0.2" },
        { "Far Off Crowd",        "Crowd",    "crowd=0.8 crowdDensity=0.9 crowdDistance=1 crowdPitch=0.5 crowdSwell=0.5 space=0.5 tone=-0.2" },

        // ---- Scenes
        { "Rainy Window Café",    "Scenes",   "rain=0.55 rainIntensity=0.5 rainSurface=0 rainDistance=0.3 street=0.35 trafficDensity=0.4 trafficDistance=0.5 muffle=0.35 crowd=0.55 crowdDensity=0.3 crowdDistance=0.3 room=0.3 hum=0.2 aircon=0.2 creaks=0 space=0.25" },
        { "Rainy City Night",     "Scenes",   "rain=0.65 rainIntensity=0.55 rainSurface=3 rainDistance=0.3 street=0.6 trafficDensity=0.45 trafficDistance=0.45 horns=0.1 space=0.3 tone=-0.15" },
        { "Subway Platform",      "Scenes",   "crowd=0.6 crowdDensity=0.35 crowdDistance=0.45 room=0.7 humFreq=1 hum=0.8 aircon=0.5 creaks=0.2 street=0.3 trafficDensity=0.3 trafficDistance=0.8 space=0.7 tone=0.1" },
        { "Lazy Sunday Afternoon","Scenes",   "street=0.25 trafficDensity=0.1 trafficDistance=0.7 room=0.5 hum=0.2 aircon=0.1 creaks=0.3 crowd=0.2 crowdDensity=0.1 crowdDistance=0.8 space=0.25 movement=0.2" },
        { "Storm Inside The Cabin","Scenes",  "rain=0.85 rainIntensity=0.7 rainSurface=1 rainDistance=0.15 thunder=0.8 muffle=0.3 room=0.5 hum=0.15 aircon=0.05 creaks=0.7 space=0.3" },
        { "Festival Edge",        "Scenes",   "crowd=0.85 crowdDensity=0.9 crowdDistance=0.7 crowdPitch=0.55 crowdSwell=0.7 street=0.2 trafficDensity=0.2 trafficDistance=0.8 space=0.5 tone=-0.2" },
        { "Hospital Corridor",    "Scenes",   "room=0.85 humFreq=0 hum=0.5 aircon=0.7 creaks=0.1 crowd=0.3 crowdDensity=0.1 crowdDistance=0.85 space=0.7 tone=0.15" },
        { "Lo-fi Bedroom",        "Scenes",   "room=0.5 hum=0.35 aircon=0.1 creaks=0.3 rain=0.5 rainIntensity=0.3 rainSurface=0 rainDistance=0.3 muffle=0.5 street=0.2 trafficDensity=0.2 trafficDistance=0.8 space=0.25 highcut=9000 lowcut=45" },
        { "Wide Dawn",            "Scenes",   "rain=0.4 rainIntensity=0.15 rainSurface=2 rainDistance=0.5 street=0.35 trafficDensity=0.1 trafficDistance=0.9 space=0.4 width=1.3 tone=0.1" },
    };
    return p;
}
} // namespace fr
