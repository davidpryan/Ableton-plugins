#include "FactoryPresets.h"

namespace rb
{
const std::vector<FactoryPreset>& getFactoryPresets()
{
    static const std::vector<FactoryPreset> presets = {
    // ---------------- Utility ----------------
    {"Init", "Utility", {}},
    {"Noise Only", "Utility", {{"mix",12},{"noiseLevel",-14},{"noiseType",0},{"noiseDensity",55},{"noiseWidth",85},{"wobOn",0},{"disOn",0},{"digOn",0},{"spcOn",0},{"magOn",0}}},
    {"Rain Bed", "Utility", {{"mix",10},{"noiseLevel",-16},{"noiseType",1},{"noiseDensity",65},{"noiseTone",-20},{"noiseWidth",95},{"wobOn",0},{"disOn",0},{"digOn",0},{"spcOn",0},{"magOn",0}}},
    {"Hiss Bed", "Utility", {{"mix",10},{"noiseLevel",-22},{"noiseType",2},{"noiseDensity",60},{"noiseTone",-10},{"wobOn",0},{"disOn",0},{"digOn",0},{"spcOn",0},{"magOn",0}}},
    {"Mains Hum", "Utility", {{"mix",8},{"noiseLevel",-26},{"noiseType",5},{"noiseDensity",40},{"noiseTone",-30},{"noiseWidth",20},{"wobOn",0},{"disOn",0},{"digOn",0},{"spcOn",0},{"magOn",0}}},
    {"Glue Only", "Utility", {{"noiseOn",0},{"wobOn",0},{"disOn",0},{"digOn",0},{"spcOn",0},{"magSat",35},{"magBump",20},{"magDull",10},{"magGlue",45}}},

    // ---------------- Burial ----------------
    {"Rainy Night Bus", "Burial", {{"mix",85},{"noiseLevel",-20},{"noiseType",1},{"noiseDensity",70},{"noiseTone",-25},{"noiseWidth",90},{"wobWow",18},{"disDrive",15},{"digBits",13},{"spcMix",35},{"spcType",1},{"spcSize",70},{"spcDecay",60},{"spcDamp",65},{"magDull",35},{"magGlue",40}}},
    {"Crackle Ghost", "Burial", {{"mix",90},{"noiseLevel",-16},{"noiseType",0},{"noiseDensity",72},{"noiseTone",-10},{"noiseDuck",55},{"noiseDuckThresh",-28},{"noiseDuckRelease",320},{"wobWow",22},{"wobFlutter",12},{"disDrive",18},{"digBits",12},{"spcMix",30},{"spcType",2},{"spcDecay",55},{"spcDamp",60},{"magDull",30},{"magGlue",35}}},
    {"Ducked Static", "Burial", {{"mix",88},{"noiseLevel",-14},{"noiseType",4},{"noiseDensity",55},{"noiseTone",-35},{"noiseDuck",80},{"noiseDuckThresh",-32},{"noiseDuckRelease",180},{"wobWow",12},{"disDrive",22},{"digBits",11},{"digRate",22000},{"spcMix",22},{"spcSize",60},{"magSat",35},{"magGlue",45}}},
    {"Dark Space", "Burial", {{"mix",92},{"noiseLevel",-24},{"noiseType",3},{"noiseDensity",40},{"noiseTone",-45},{"noiseWidth",100},{"noiseFollow",30},{"wobWow",30},{"wobDrift",50},{"disDrive",12},{"spcMix",48},{"spcType",1},{"spcSize",85},{"spcDecay",78},{"spcDamp",75},{"spcPreDelay",35},{"magDull",50},{"magGlue",30},{"fluxAmount",15},{"fluxRate",0.1f}}},
    {"Night Tram Hiss", "Burial", {{"mix",80},{"noiseLevel",-22},{"noiseType",2},{"noiseDensity",65},{"noiseTone",-30},{"noiseFollow",45},{"wobWow",20},{"wobFlutter",25},{"disDrive",25},{"disType",1},{"digBits",12},{"spcMix",25},{"spcType",3},{"spcSize",55},{"spcDecay",50},{"magDull",40},{"magGlue",42}}},
    {"Pulled Under", "Burial", {{"mix",95},{"noiseLevel",-18},{"noiseType",1},{"noiseDensity",80},{"noiseTone",-40},{"noiseDuck",60},{"noiseDuckThresh",-26},{"noiseDuckRelease",450},{"wobWow",40},{"wobRate",0.3f},{"wobDrift",55},{"disDrive",20},{"digBits",10},{"digRate",16000},{"digDither",30},{"spcMix",40},{"spcType",1},{"spcSize",80},{"spcDecay",70},{"spcDamp",70},{"magDull",45},{"magGlue",50}}},
    {"Distant Rave", "Burial", {{"mix",75},{"noiseLevel",-20},{"noiseType",3},{"noiseDensity",50},{"noiseTone",-55},{"noiseWidth",80},{"wobWow",15},{"disDrive",28},{"digBits",12},{"spcMix",30},{"spcType",0},{"spcSize",65},{"spcDecay",45},{"spcDamp",80},{"magDull",65},{"magBump",50},{"magGlue",40}}},
    {"Fog Vinyl", "Burial", {{"mix",85},{"noiseLevel",-17},{"noiseType",0},{"noiseDensity",60},{"noiseTone",-20},{"noiseFollow",20},{"wobWow",28},{"wobFlutter",15},{"disDrive",14},{"digBits",13},{"spcMix",38},{"spcType",2},{"spcSize",65},{"spcDecay",65},{"spcDamp",62},{"spcPreDelay",20},{"magDull",32},{"magGlue",36},{"fluxAmount",10}}},

    // ---------------- Tape ----------------
    {"Old Cassette", "Tape", {{"mix",100},{"noiseLevel",-30},{"noiseType",2},{"noiseDensity",55},{"wobWow",35},{"wobFlutter",30},{"disDrive",28},{"digBits",14},{"spcMix",8},{"magSat",35},{"magBump",40},{"magDull",40},{"magGlue",40}}},
    {"Wobbly Walkman", "Tape", {{"mix",100},{"noiseLevel",-34},{"noiseType",2},{"wobWow",65},{"wobRate",0.9f},{"wobFlutter",45},{"wobFlutterRate",7},{"wobDrift",55},{"wobStereo",50},{"disDrive",22},{"digBits",14},{"spcMix",6},{"magDull",45},{"magGlue",35}}},
    {"Worn Out Reel", "Tape", {{"mix",100},{"noiseLevel",-28},{"noiseType",2},{"noiseDensity",65},{"noiseTone",-15},{"wobWow",45},{"wobFlutter",35},{"wobDrift",60},{"disDrive",30},{"digBits",15},{"spcMix",5},{"magSat",45},{"magBump",35},{"magDull",55},{"magDropout",25},{"magGlue",45}}},
    {"4-Track Demo", "Tape", {{"mix",100},{"noiseLevel",-32},{"noiseType",2},{"noiseDensity",50},{"wobWow",20},{"wobFlutter",22},{"disDrive",35},{"disType",0},{"digBits",15},{"spcMix",12},{"spcSize",35},{"spcDecay",30},{"spcDamp",65},{"magSat",50},{"magBump",45},{"magDull",35},{"magGlue",55}}},
    {"Eaten Tape", "Tape", {{"mix",100},{"noiseLevel",-26},{"noiseType",2},{"noiseDensity",70},{"wobWow",55},{"wobFlutter",50},{"wobDrift",70},{"disDrive",32},{"digBits",13},{"spcMix",6},{"magSat",50},{"magDull",60},{"magDropout",55},{"magGlue",40},{"fluxAmount",35},{"fluxRate",0.3f}}},
    {"Boombox Slapback", "Tape", {{"mix",90},{"noiseLevel",-36},{"noiseType",2},{"wobWow",25},{"wobFlutter",25},{"disDrive",38},{"disType",2},{"disTone",-15},{"digBits",14},{"spcMix",30},{"spcType",3},{"spcSize",40},{"spcDecay",35},{"spcDamp",70},{"spcPreDelay",60},{"magSat",40},{"magBump",50},{"magGlue",50}}},
    {"Sun Faded Mixtape", "Tape", {{"mix",100},{"noiseLevel",-32},{"noiseType",2},{"noiseDensity",45},{"noiseTone",10},{"wobWow",30},{"wobFlutter",20},{"wobDrift",45},{"disDrive",18},{"digBits",14},{"spcMix",10},{"magSat",30},{"magDull",50},{"magDropout",10},{"magGlue",35},{"fluxAmount",20},{"fluxRate",0.12f}}},
    {"Dictaphone", "Tape", {{"mix",100},{"noiseLevel",-30},{"noiseType",2},{"noiseTone",20},{"wobWow",30},{"wobFlutter",35},{"disDrive",45},{"disType",2},{"disTone",35},{"digBits",10},{"digRate",11000},{"digMode",1},{"spcOn",0},{"magBump",5},{"magDull",65},{"magGlue",60}}},

    // ---------------- Vinyl ----------------
    {"Dusty Record", "Vinyl", {{"mix",100},{"noiseLevel",-26},{"noiseType",0},{"noiseDensity",55},{"wobWow",18},{"wobFlutter",8},{"disDrive",15},{"digBits",15},{"spcMix",6},{"magSat",25},{"magBump",35},{"magDull",25},{"magGlue",30}}},
    {"Warped 45", "Vinyl", {{"mix",100},{"noiseLevel",-24},{"noiseType",0},{"noiseDensity",60},{"wobWow",70},{"wobRate",0.55f},{"wobFlutter",10},{"wobStereo",20},{"disDrive",18},{"digBits",15},{"spcMix",5},{"magBump",40},{"magGlue",30}}},
    {"Thrift Store Crate", "Vinyl", {{"mix",100},{"noiseLevel",-18},{"noiseType",0},{"noiseDensity",80},{"noiseTone",10},{"wobWow",32},{"wobFlutter",14},{"disDrive",24},{"digBits",14},{"digRate",32000},{"spcMix",8},{"magSat",30},{"magDull",40},{"magGlue",35}}},
    {"Cafe Beats", "Vinyl", {{"mix",100},{"noiseLevel",-28},{"noiseType",0},{"noiseDensity",45},{"noiseDuck",30},{"noiseDuckThresh",-22},{"noiseDuckRelease",200},{"wobWow",22},{"wobFlutter",12},{"disDrive",22},{"disType",1},{"digBits",13},{"digRate",30000},{"spcMix",12},{"spcSize",40},{"magSat",30},{"magBump",45},{"magGlue",40}}},
    {"Jazz Basement 78", "Vinyl", {{"mix",100},{"noiseLevel",-17},{"noiseType",0},{"noiseDensity",85},{"noiseTone",-15},{"wobWow",40},{"wobFlutter",25},{"disDrive",32},{"disTone",-25},{"digBits",12},{"digRate",20000},{"spcMix",14},{"spcType",0},{"spcSize",45},{"magDull",60},{"magBump",20},{"magGlue",40}}},

    // ---------------- VHS ----------------
    {"Rental Tape", "VHS", {{"simple",1},{"vhsLullaby",35},{"vhsSleep",25},{"vhsStatic",40},{"vhsCrush",20},{"vhsGlow",25},{"mix",100},{"noiseLevel",-30}}},
    {"Tracking Lines", "VHS", {{"simple",1},{"vhsLullaby",50},{"vhsSleep",20},{"vhsStatic",60},{"vhsCrush",30},{"vhsGlow",15},{"magDropout",35},{"noiseLevel",-26}}},
    {"Sunday Cartoons", "VHS", {{"simple",1},{"vhsLullaby",45},{"vhsSleep",15},{"vhsStatic",25},{"vhsCrush",10},{"vhsGlow",55},{"noiseLevel",-34}}},
    {"Late Night Broadcast", "VHS", {{"simple",1},{"vhsLullaby",30},{"vhsSleep",55},{"vhsStatic",50},{"vhsCrush",25},{"vhsGlow",45},{"noiseType",4},{"noiseLevel",-28}}},
    {"Fourth Generation Copy", "VHS", {{"simple",1},{"vhsLullaby",60},{"vhsSleep",40},{"vhsStatic",70},{"vhsCrush",50},{"vhsGlow",20},{"fluxAmount",30},{"noiseLevel",-24}}},
    {"Slow Dissolve", "VHS", {{"simple",1},{"vhsLullaby",70},{"vhsSleep",75},{"vhsStatic",30},{"vhsCrush",15},{"vhsGlow",80},{"noiseLevel",-32},{"mix",90}}},

    // ---------------- Crush ----------------
    {"8-Bit Dust", "Crush", {{"mix",100},{"noiseLevel",-38},{"wobOn",0},{"disDrive",15},{"digBits",8},{"digRate",24000},{"digDither",20},{"spcMix",6},{"magGlue",25}}},
    {"Cheap Sampler", "Crush", {{"mix",100},{"noiseLevel",-36},{"wobWow",8},{"disDrive",25},{"digBits",9},{"digRate",12000},{"digJitter",10},{"digDither",15},{"spcMix",8},{"magSat",30},{"magGlue",35}}},
    {"Soft Alias", "Crush", {{"mix",100},{"noiseLevel",-40},{"wobWow",10},{"disDrive",12},{"digBits",12},{"digRate",9000},{"digMode",1},{"digDither",35},{"spcMix",10},{"magDull",30},{"magGlue",30}}},
    {"Gameboy Rain", "Crush", {{"mix",90},{"noiseLevel",-24},{"noiseType",1},{"noiseDensity",60},{"wobOn",0},{"disDrive",20},{"disType",2},{"digBits",6},{"digRate",8000},{"digJitter",15},{"spcMix",12},{"spcType",2},{"magGlue",30}}},
    {"Wonky Clock", "Crush", {{"mix",100},{"noiseLevel",-36},{"wobWow",20},{"disDrive",25},{"digBits",10},{"digRate",14000},{"digJitter",55},{"digDither",10},{"spcMix",8},{"magGlue",30},{"fluxAmount",25}}},
    {"Telephone Line", "Crush", {{"mix",100},{"noiseLevel",-30},{"noiseType",4},{"noiseDensity",35},{"noiseTone",25},{"wobFlutter",10},{"disDrive",40},{"disType",2},{"disTone",40},{"digBits",8},{"digRate",6000},{"spcOn",0},{"magDull",55},{"magBump",0},{"magGlue",50}}},

    // ---------------- Ambient ----------------
    {"Glow Hall", "Ambient", {{"mix",70},{"noiseLevel",-34},{"noiseType",2},{"noiseDensity",40},{"wobWow",20},{"wobDrift",50},{"disDrive",8},{"digBits",15},{"spcMix",60},{"spcType",1},{"spcSize",85},{"spcDecay",80},{"spcDamp",55},{"spcPreDelay",40},{"magDull",25},{"magGlue",25}}},
    {"Warm Bloom", "Ambient", {{"mix",75},{"noiseLevel",-30},{"noiseType",2},{"wobWow",25},{"disDrive",10},{"disType",1},{"digBits",15},{"spcMix",55},{"spcType",2},{"spcSize",70},{"spcDecay",72},{"spcDamp",45},{"magSat",25},{"magDull",30},{"magGlue",30},{"fluxAmount",20},{"fluxRate",0.1f}}},
    {"Drifting Echoes", "Ambient", {{"mix",80},{"noiseLevel",-32},{"noiseType",0},{"noiseDensity",30},{"wobWow",35},{"wobDrift",60},{"wobStereo",55},{"disDrive",12},{"spcMix",50},{"spcType",3},{"spcSize",75},{"spcDecay",70},{"spcDamp",65},{"spcPreDelay",80},{"magDull",35},{"magGlue",25},{"fluxAmount",30},{"fluxRate",0.15f}}},
    {"Cathedral Dust", "Ambient", {{"mix",65},{"noiseLevel",-28},{"noiseType",5},{"noiseDensity",30},{"noiseTone",-25},{"noiseWidth",60},{"wobWow",15},{"disDrive",6},{"digBits",16},{"spcMix",70},{"spcType",1},{"spcSize",95},{"spcDecay",90},{"spcDamp",40},{"spcPreDelay",60},{"magDull",20},{"magGlue",20}}},
    {"Pink Haze", "Ambient", {{"simple",1},{"vhsLullaby",55},{"vhsSleep",20},{"vhsStatic",15},{"vhsCrush",5},{"vhsGlow",85},{"mix",85},{"spcMix",45},{"noiseLevel",-36}}},
    {"Floating Room", "Ambient", {{"mix",80},{"noiseLevel",-30},{"noiseType",1},{"noiseDensity",35},{"noiseFollow",40},{"wobWow",30},{"wobDrift",65},{"disDrive",8},{"spcMix",52},{"spcType",0},{"spcSize",60},{"spcDecay",65},{"spcDamp",50},{"spcPreDelay",25},{"magGlue",25},{"fluxAmount",40},{"fluxRate",0.08f}}},

    // ---------------- Subtle ----------------
    {"Tape Kiss", "Subtle", {{"mix",60},{"noiseOn",0},{"wobWow",5},{"wobFlutter",5},{"disDrive",12},{"digBits",16},{"spcOn",0},{"magSat",30},{"magBump",30},{"magDull",10},{"magGlue",35}}},
    {"Mix Bus Glue", "Subtle", {{"mix",50},{"noiseOn",0},{"wobOn",0},{"disDrive",8},{"digOn",0},{"spcOn",0},{"magSat",40},{"magBump",25},{"magDull",5},{"magGlue",55}}},
    {"Warm Hug", "Subtle", {{"mix",45},{"noiseOn",0},{"wobWow",4},{"wobFlutter",3},{"disDrive",14},{"disType",1},{"digOn",0},{"spcMix",6},{"spcSize",30},{"magSat",25},{"magBump",40},{"magDull",15},{"magGlue",30}}},
    {"Whisper of Dust", "Subtle", {{"mix",40},{"noiseLevel",-38},{"noiseType",0},{"noiseDensity",35},{"wobWow",6},{"wobFlutter",4},{"disDrive",8},{"digBits",16},{"spcMix",8},{"magDull",12},{"magGlue",25}}},
    {"Gentle Age", "Subtle", {{"mix",55},{"noiseLevel",-42},{"noiseType",2},{"wobWow",10},{"wobFlutter",8},{"wobDrift",20},{"disDrive",10},{"digBits",15},{"spcMix",10},{"magSat",25},{"magDull",22},{"magGlue",30},{"fluxAmount",8}}},
    {"Master Patina", "Subtle", {{"mix",35},{"noiseOn",0},{"wobWow",3},{"wobFlutter",2},{"disDrive",10},{"digOn",0},{"spcOn",0},{"magSat",35},{"magBump",20},{"magDull",8},{"magGlue",40},{"outGain",-1}}},

    // ---------------- Cassette Deck (1.1) ----------------
    {"Deck: Ferric Dub", "Cassette Deck", {{"casOn",1},{"casFormula",0},{"casDrive",45},{"casHiss",35},{"casWear",20},{"mix",100},{"wobOn",0},{"disOn",0},{"digOn",0},{"spcOn",0},{"magOn",0},{"noiseOn",0}}},
    {"Deck: Chrome Master", "Cassette Deck", {{"casOn",1},{"casFormula",1},{"casDrive",35},{"casHiss",20},{"casWear",10},{"casBias",55},{"mix",100},{"wobOn",0},{"disOn",0},{"digOn",0},{"spcOn",0},{"magOn",0},{"noiseOn",0}}},
    {"Deck: Metal Clean", "Cassette Deck", {{"casOn",1},{"casFormula",2},{"casDrive",30},{"casHiss",12},{"casWear",5},{"casAzimuth",5},{"mix",100},{"wobOn",0},{"disOn",0},{"digOn",0},{"spcOn",0},{"magOn",0},{"noiseOn",0}}},
    {"Deck: Half-Speed Dub", "Cassette Deck", {{"casOn",1},{"casFormula",0},{"casSpeed",1},{"casDrive",55},{"casHiss",50},{"casWear",30},{"casAzimuth",25},{"mix",100},{"wobOn",0},{"disOn",0},{"digOn",0},{"spcOn",0},{"magOn",0},{"noiseOn",0}}},
    {"Deck: Skewed Head", "Cassette Deck", {{"casOn",1},{"casFormula",1},{"casDrive",40},{"casAzimuth",85},{"casHiss",30},{"casWear",25},{"mix",100},{"wobOn",0},{"disOn",0},{"digOn",0},{"spcOn",0},{"magOn",0},{"noiseOn",0}}},
    {"Deck: Under-Biased Grit", "Cassette Deck", {{"casOn",1},{"casFormula",0},{"casBias",12},{"casDrive",70},{"casHiss",45},{"casWear",35},{"mix",100},{"wobOn",0},{"disOn",0},{"digOn",0},{"spcOn",0},{"magOn",0},{"noiseOn",0}}},
    {"Deck: Over-Biased Soft", "Cassette Deck", {{"casOn",1},{"casFormula",0},{"casBias",92},{"casDrive",50},{"casHiss",25},{"casWear",15},{"mix",100},{"wobOn",0},{"disOn",0},{"digOn",0},{"spcOn",0},{"magOn",0},{"noiseOn",0}}},
    {"Deck: Chewed Mixtape", "Cassette Deck", {{"casOn",1},{"casFormula",0},{"casSpeed",1},{"casDrive",65},{"casHiss",55},{"casWear",85},{"casAzimuth",45},{"casPrint",35},{"wobOn",1},{"wobWow",45},{"wobFlutter",40},{"magOn",0},{"disOn",0},{"digOn",0},{"spcOn",0},{"noiseOn",0},{"mix",100}}},
    {"Deck: Print-Through Ghost", "Cassette Deck", {{"casOn",1},{"casFormula",1},{"casDrive",40},{"casPrint",80},{"casHiss",25},{"casWear",30},{"mix",100},{"wobOn",0},{"disOn",0},{"digOn",0},{"spcOn",0},{"magOn",0},{"noiseOn",0}}},
    {"Deck: Walkman Pocket", "Cassette Deck", {{"casOn",1},{"casFormula",0},{"casDrive",50},{"casAzimuth",35},{"casHiss",40},{"casWear",45},{"wobOn",1},{"wobWow",35},{"wobFlutter",35},{"wobRate",0.9f},{"magOn",0},{"disOn",0},{"digOn",0},{"spcOn",0},{"noiseOn",0},{"mix",100}}},

    // ---------------- Vinyl Cut (1.1) ----------------
    {"Cut: Modern Pressing", "Vinyl Cut", {{"vinOn",1},{"vinSpeed",0},{"vinCut",20},{"vinGroove",15},{"vinMonoBass",120},{"vinRumble",10},{"vinWarp",5},{"vinWear",5},{"mix",100},{"wobOn",0},{"disOn",0},{"digOn",0},{"spcOn",0},{"magOn",0},{"noiseOn",0}}},
    {"Cut: Dusty Lacquer", "Vinyl Cut", {{"vinOn",1},{"vinSpeed",0},{"vinCut",35},{"vinGroove",35},{"vinMonoBass",140},{"vinRumble",30},{"vinWarp",25},{"vinWear",35},{"noiseOn",1},{"noiseType",0},{"noiseLevel",-28},{"mix",100},{"wobOn",0},{"disOn",0},{"digOn",0},{"spcOn",0},{"magOn",0}}},
    {"Cut: 45 Single", "Vinyl Cut", {{"vinOn",1},{"vinSpeed",1},{"vinCut",30},{"vinGroove",20},{"vinMonoBass",100},{"vinRumble",15},{"vinWarp",15},{"vinWear",15},{"mix",100},{"wobOn",0},{"disOn",0},{"digOn",0},{"spcOn",0},{"magOn",0},{"noiseOn",0}}},
    {"Cut: 78 Shellac", "Vinyl Cut", {{"vinOn",1},{"vinSpeed",2},{"vinCut",45},{"vinGroove",40},{"vinMonoBass",250},{"vinRumble",55},{"vinWarp",40},{"vinWear",55},{"noiseOn",1},{"noiseType",0},{"noiseDensity",80},{"noiseLevel",-20},{"mix",100},{"wobOn",0},{"disOn",0},{"digOn",0},{"spcOn",0},{"magOn",0}}},
    {"Cut: Inner Groove", "Vinyl Cut", {{"vinOn",1},{"vinSpeed",0},{"vinCut",60},{"vinGroove",90},{"vinMonoBass",120},{"vinRumble",20},{"vinWarp",10},{"vinWear",30},{"mix",100},{"wobOn",0},{"disOn",0},{"digOn",0},{"spcOn",0},{"magOn",0},{"noiseOn",0}}},
    {"Cut: Hot Cut Sibilance", "Vinyl Cut", {{"vinOn",1},{"vinSpeed",0},{"vinCut",85},{"vinGroove",25},{"vinMonoBass",110},{"vinRumble",10},{"vinWarp",5},{"vinWear",20},{"mix",100},{"wobOn",0},{"disOn",0},{"digOn",0},{"spcOn",0},{"magOn",0},{"noiseOn",0}}},
    {"Cut: Mono Club Bass", "Vinyl Cut", {{"vinOn",1},{"vinSpeed",1},{"vinCut",25},{"vinGroove",10},{"vinMonoBass",300},{"vinRumble",5},{"vinWarp",0},{"vinWear",5},{"mix",100},{"wobOn",0},{"disOn",0},{"digOn",0},{"spcOn",0},{"magOn",0},{"noiseOn",0}}},
    {"Cut: Warped Record", "Vinyl Cut", {{"vinOn",1},{"vinSpeed",0},{"vinCut",30},{"vinGroove",30},{"vinMonoBass",120},{"vinRumble",35},{"vinWarp",100},{"vinWear",25},{"mix",100},{"wobOn",0},{"disOn",0},{"digOn",0},{"spcOn",0},{"magOn",0},{"noiseOn",0}}},
    {"Cut: Worn Stylus", "Vinyl Cut", {{"vinOn",1},{"vinSpeed",0},{"vinCut",40},{"vinGroove",45},{"vinMonoBass",120},{"vinRumble",30},{"vinWarp",15},{"vinWear",90},{"mix",100},{"wobOn",0},{"disOn",0},{"digOn",0},{"spcOn",0},{"magOn",0},{"noiseOn",0}}},
    {"Cut: Vinyl to Cassette", "Vinyl Cut", {{"vinOn",1},{"vinCut",30},{"vinGroove",30},{"vinMonoBass",120},{"vinRumble",20},{"vinWarp",15},{"vinWear",20},{"casOn",1},{"casFormula",0},{"casDrive",45},{"casHiss",35},{"casWear",25},{"noiseOn",1},{"noiseType",0},{"noiseLevel",-30},{"mix",100},{"wobOn",0},{"disOn",0},{"digOn",0},{"spcOn",0},{"magOn",0}}},
    {"Cut: Dub of a Dub", "Vinyl Cut", {{"vinOn",1},{"vinSpeed",2},{"vinCut",50},{"vinGroove",50},{"vinMonoBass",200},{"vinRumble",40},{"vinWarp",35},{"vinWear",50},{"casOn",1},{"casSpeed",1},{"casDrive",60},{"casHiss",55},{"casWear",55},{"casPrint",30},{"noiseOn",1},{"noiseType",0},{"noiseDensity",75},{"noiseLevel",-22},{"mix",100},{"wobOn",0},{"disOn",0},{"digOn",0},{"spcOn",0},{"magOn",0}}},

    // ---------------- Destroy ----------------
    {"Total Meltdown", "Destroy", {{"mix",100},{"noiseLevel",-12},{"noiseType",4},{"noiseDensity",75},{"wobWow",85},{"wobFlutter",70},{"wobDrift",80},{"disDrive",80},{"disType",3},{"digBits",5},{"digRate",5000},{"digJitter",60},{"spcMix",30},{"magSat",70},{"magDropout",60},{"magGlue",70},{"fluxAmount",70},{"fluxRate",0.8f},{"outGain",-4}}},
    {"Burnt Cassette", "Destroy", {{"mix",100},{"noiseLevel",-16},{"noiseType",2},{"noiseDensity",85},{"wobWow",75},{"wobFlutter",65},{"disDrive",75},{"disType",2},{"disBias",30},{"digBits",7},{"digRate",12000},{"spcMix",15},{"magSat",75},{"magDull",70},{"magDropout",70},{"magGlue",65},{"outGain",-3}}},
    {"Fold And Fry", "Destroy", {{"mix",100},{"noiseLevel",-22},{"noiseType",0},{"noiseDensity",90},{"wobWow",40},{"disDrive",90},{"disType",3},{"disTone",20},{"disBias",45},{"digBits",6},{"digRate",9000},{"digDither",25},{"spcMix",10},{"magSat",60},{"magGlue",60},{"outGain",-6}}},
    {"Dead Signal", "Destroy", {{"mix",100},{"noiseLevel",-10},{"noiseType",4},{"noiseDensity",95},{"noiseTone",30},{"noiseFollow",40},{"wobWow",55},{"wobFlutter",50},{"disDrive",65},{"disType",2},{"digBits",4},{"digRate",3500},{"digJitter",80},{"digMode",0},{"spcMix",20},{"spcSize",80},{"magDropout",85},{"magGlue",55},{"fluxAmount",60},{"fluxRate",1.2f},{"outGain",-5}}},
    {"Shortwave Storm", "Destroy", {{"mix",100},{"noiseLevel",-14},{"noiseType",1},{"noiseDensity",100},{"noiseTone",20},{"noiseDuck",40},{"noiseDuckThresh",-20},{"wobWow",60},{"wobDrift",90},{"wobStereo",80},{"disDrive",70},{"disType",3},{"digBits",8},{"digRate",7000},{"digJitter",45},{"spcMix",35},{"spcType",2},{"magDropout",50},{"magGlue",60},{"fluxAmount",80},{"fluxRate",1.0f},{"outGain",-4}}},
    };
    return presets;
}
} // namespace rb
