#include "nod_menu.h"
#include "nod_ui.h"
#include "nod_esp_names.h"
#include "../../sdk/natives.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <mutex>
#include <string>
#include <vector>

namespace nod::menu
{
    namespace
    {
        using namespace shvi;
        using namespace shvi::natives;

        struct WeatherPreset { const char* label; const char* id; };
        struct LocationPreset { const char* label; float x, y, z; };
        struct TimePreset { const char* label; int hour; int min; };
        struct StationPreset { uint32_t hash; const char* name; };

        constexpr WeatherPreset kWeathers[] = {
            { "Bright Overcast",     "am_overcast_bright"   },
            { "Clear",               "am_clear"             },
            { "Cloudy",              "am_clouds"            },
            { "Convection Clouds",   "am_convection"        },
            { "Dark Overcast",       "am_mixed_heavy"       },
            { "Drizzle",             "am_drizzle"           },
            { "Extra Sunny",         "am_highpressure"      },
            { "Foggy",               "am_fog"               },
            { "Haze",                "am_haze"              },
            { "Heavy Rain",          "am_heavyrain"         },
            { "Hurricane",           "am_hurricane"         },
            { "Misty",               "am_misty"             },
            { "Mixed Clouds",        "am_mixed"             },
            { "Overcast",            "am_overcast"          },
            { "Patchy Mist",         "am_patchymist"        },
            { "Rain",                "am_rain"              },
            { "Rain Shower",         "am_shower"            },
            { "Scattered Clouds",    "am_scattered_clouds"  },
            { "Sea Fog",             "am_seafog"            },
            { "Sunny",               "am_sunny"             },
            { "Thunder",             "am_thunder"           },
            { "Thunder & Lightning", "am_thunder_lightning" },
            { "Thunderstorm",        "am_thunder_storm"     },
            { "Tropical Storm",      "am_tropical_storm"    },
            { "Very Foggy",          "am_veryfoggy"         },
        };
        constexpr int kWeatherCount = static_cast<int>(sizeof(kWeathers) / sizeof(kWeathers[0]));

        constexpr TimePreset kTimePresets[] = {
            { "Dawn (06:00)",        6,  0 },
            { "Morning (09:00)",     9,  0 },
            { "Noon (12:00)",       12,  0 },
            { "Golden Hour (17:30)",17, 30 },
            { "Sunset (19:30)",     19, 30 },
            { "Midnight (00:00)",    0,  0 },
        };
        constexpr int kTimePresetCount = static_cast<int>(sizeof(kTimePresets) / sizeof(kTimePresets[0]));

        constexpr StationPreset kKnownStations[] = {
            { 0xF3992334u, "AfroBank FM"                },
            { 0xF2082835u, "Back Country Radio"         },
            { 0x2816655Fu, "Body Rock FM"               },
            { 0xE3D4F136u, "Circoloco Records Radio"    },
            { 0xA9A65866u, "Cocoteo FM"                 },
            { 0xCBC02B72u, "Dirty South Classics"       },
            { 0x6C585BECu, "Emotion 98.3"               },
            { 0x89290E4Eu, "Flash FM"                   },
            { 0xBD3EE99Fu, "Gloriana Blues Radio"       },
            { 0xBD4F1E73u, "Honey FM"                   },
            { 0xEF31C3E4u, "Kaleidoscope FM"            },
            { 0x0D1D1DEFu, "Leonida Jazz Radio"         },
            { 0x48548C26u, "Media Player"               },
            { 0x1E46DD6Fu, "Radio La Ola"               },
            { 0x2D31AB60u, "Radio On-U"                 },
            { 0xCBECB4F9u, "Stockyard FM"               },
            { 0x52D5C2C4u, "Symphony FM"                },
            { 0x5869FB39u, "The Chamber 106.6"          },
            { 0x914C61B6u, "The Vault Radio"            },
            { 0xCBCA9AA8u, "The Wipe"                   },
            { 0xFD094486u, "Thrillbilly Mud Club Radio" },
            { 0xC93A6878u, "V-Rock"                     },
            { 0xA7E557A1u, "VCRR"                       },
            { 0xF7AA5DA0u, "Vice City FM"               },
            { 0x8AA15692u, "WKTT"                       },
            { 0xACBC6409u, "Worldwide FM"               },
        };
        constexpr int kKnownStationCount = static_cast<int>(sizeof(kKnownStations) / sizeof(kKnownStations[0]));

        constexpr LocationPreset kSafehouses[] = {
            { "Bayside Apartments (Vice City)",       -383.37f,   1343.63f,   5.45f },
            { "Jason's Keys House (Key Lento)",     -2349.55f, -5535.81f,   7.10f },
            { "Pegassi Residences (Entrance)",          -27.39f,   -939.87f,   9.70f },
            { "Pegassi Residences (Penthouse)",         -12.13f,   -913.20f, 185.37f },
            { "Pegassi Rooftop Gym",                     -9.59f,   -952.46f, 198.38f },
            { "Pegassi Sky Garage",                     -17.68f,   -899.56f, 164.92f },
            { "Starlet Motel (Kelly County)",       -5339.51f,   3505.03f,  67.00f },
            { "Watson Bay Safehouse",               -4581.84f, -2945.18f,   2.40f },
            { "Y Hotel (Ocean Beach)",                1960.78f,   1572.10f,   4.50f },
        };
        constexpr int kSafehouseCount = static_cast<int>(sizeof(kSafehouses) / sizeof(kSafehouses[0]));

        constexpr LocationPreset kLandmarks[] = {
            { "Abismo Key",                         -4804.04f, -7303.20f,   4.00f },
            { "Ambrosia - Town Center",             -3297.92f,   4247.76f,  31.50f },
            { "Grassrivers Visitor Center",         -2532.20f, -4597.96f,   2.70f },
            { "Hamlet",                             -2645.30f, -3518.75f,  11.00f },
            { "Henry J. Edwards Airport",           -5895.26f, -2456.81f,   2.80f },
            { "Kalaga Lake",                        -1958.65f,   7045.79f,  45.34f },
            { "Kalaga Switchback",                  -2674.79f,   6286.55f, 195.60f },
            { "Leaf Links",                             757.42f,   2343.41f,   8.49f },
            { "Leonida Keys - Key Lento",           -2136.95f, -5535.41f,   5.20f },
            { "Little Cuba",                        -1211.92f,   -262.74f,  14.90f },
            { "McKittrick Airstrip",                -4042.70f,   4068.09f,  38.40f },
            { "Mile Zero Air Station",              -6976.28f, -6600.01f,   3.90f },
            { "Mount Kalaga Peak (280 m)",          -4252.31f,   6547.13f, 279.87f },
            { "Port Gellhorn - Downtown",           -6359.52f,   3589.42f,   8.00f },
            { "Starfish Island",                        590.47f,     520.64f,   3.00f },
            { "Vice Beach / Ocean Beach",             1916.43f,     575.27f,   3.50f },
            { "Vice City - Downtown",                 -914.20f,       90.51f,   2.90f },
            { "Vice City Intl Airport (VCIA)",      -2336.67f,   -764.08f,  10.10f },
            { "Watson Bay Marina",                  -4581.99f, -3289.45f,   2.70f },
            { "Wild Hog Airfield",                  -7240.70f,   3420.19f,   7.47f },
        };
        constexpr int kLandmarkCount = static_cast<int>(sizeof(kLandmarks) / sizeof(kLandmarks[0]));

        constexpr LocationPreset kHotspots[] = {
            { "Ambrosia Raceway",                   -2978.16f,   4638.05f,  25.71f },
            { "Aqua Stadium",                           596.71f, -1857.44f,   2.30f },
            { "BAWSAQ Rooftop",                       -743.62f, -1014.69f, 186.04f },
            { "Boone Speedway",                     -3179.03f, -3364.44f,  10.62f },
            { "Calypso Yacht",                        1287.33f,     -25.63f,   2.40f },
            { "Cougars Cave",                       -3345.10f,     857.12f,   7.00f },
            { "Dock Ring Ferris Wheel",               -304.40f,     -15.84f,   3.89f },
            { "Gellhorn Raceway",                   -6866.63f,   2221.61f,  18.70f },
            { "IAA Black Site",                     -5707.83f, -1637.76f,   5.30f },
            { "Jack of Hearts",                       -676.30f,   1232.42f,   2.93f },
            { "Lazaretto Cruise Ship",                  339.95f,   -288.84f,  37.90f },
            { "Leonida State Prison",               -5140.81f,   1631.15f,  26.06f },
            { "Manatees Stadium",                   -1562.82f,   -194.73f,  16.66f },
            { "National Coast Guard Base",          -7542.88f,   2011.48f,   2.90f },
            { "NINE1NINE Nightclub",                  -668.68f,     473.12f,   4.50f },
            { "Piker Financial Rooftop",              -489.52f,   -463.98f, 243.79f },
            { "Presidential Bunker",                    131.60f,   5293.23f,   3.45f },
            { "Shorefront HQ Rooftop",                -424.07f,   -497.37f, 192.94f },
            { "Underwater Research Facility",       -8783.44f, -6748.31f, -33.60f },
            { "Vice City Casino",                     -107.99f,   3137.20f,   3.00f },
            { "Vice City Oceanarium",                   -13.53f, -1745.79f,   8.61f },
            { "Wildland Zoo",                           380.18f,     424.53f,   4.69f },
        };
        constexpr int kHotspotCount = static_cast<int>(sizeof(kHotspots) / sizeof(kHotspots[0]));

        constexpr LocationPreset kInteriors[] = {
            { "Abandoned Research Facility",        -3957.00f, -4101.82f,   3.50f },
            { "Backyard Wrestling Arena",           -2828.54f, -3350.32f,   5.50f },
            { "Big Shots Gun Store (Hamlet)",       -2314.70f, -3402.58f,   9.40f },
            { "Brian's Boatworks & Marina",         -2519.94f, -5887.44f,   3.70f },
            { "Delights Cabaret (Port Gellhorn)",   -6360.87f,   3588.15f,   8.00f },
            { "Fleeca Bank (Ocean Beach)",            1796.92f,     506.16f,   3.80f },
            { "Hamlet Pawn",                        -2548.73f, -3621.58f,   9.30f },
            { "ICEGEM Jewelry",                       -622.56f,   -183.13f,   4.77f },
            { "J.C. Anglin Courthouse (Roof)",        -709.66f,     801.36f, 101.88f },
            { "King Gator Adventure Golf",          -3885.89f,     697.97f,   5.20f },
            { "Lom Bank High-Rise Suite",           -1135.13f, -1448.54f, 118.39f },
            { "Manatee Motel",                      -3017.51f, -4119.27f,   2.90f },
            { "Maroon Key Air Force Station",       -4472.34f, -6928.53f,   3.90f },
            { "Mill Station Radar Base",            -4930.78f, -2543.68f,   3.00f },
            { "Phil's Ammu-Nation (Easter Egg)",    -1790.53f, -2473.66f,   5.10f },
            { "Port Vice City Terminal",                338.30f,   -402.68f,   5.10f },
            { "Raul's Houseboat (Peacock Bay)",       -785.08f, -1985.60f,   1.31f },
            { "Richardson Jewelry",                   -680.03f,   -100.78f,   4.82f },
            { "Roval Jewelry",                        -333.12f,   2255.86f,   3.20f },
            { "Sahara Arena",                         -368.35f,     467.77f,   7.30f },
            { "Shady Grove Mall",                     -790.98f,   -252.53f,   3.00f },
            { "Sin Frontera National Bank",           -940.59f, -1251.13f,   8.00f },
            { "St. Vitus Medical Center",             1025.95f,   2078.93f,   3.20f },
            { "Stockyard (Raul's District)",          -443.36f,   1745.69f,   3.87f },
            { "The Cherry Popper (Easter Egg)",     -4077.16f, -2521.39f,  20.97f },
            { "The Rusty Anchor (Key Lento)",       -2245.50f, -5274.64f,   4.10f },
            { "The Vault (Downtown VC)",              -784.48f,     490.31f,   3.00f },
            { "Underground Car Showroom",           -1720.28f,     241.11f, -78.00f },
            { "Underwater Burg Facility #1",        -8771.23f, -6755.62f, -42.90f },
            { "Underwater Burg Facility #2",            842.15f,   5488.62f, -28.00f },
            { "Underwater Burg Facility #3",        -9678.44f,   3352.97f, -29.10f },
            { "Underwater Burg Facility #4",        -7626.93f, -4806.83f, -24.10f },
            { "Underwater Burg Facility #5",        -1442.80f, -6875.18f, -37.30f },
            { "VCIA Allied Air Hangar",             -2056.54f,   -483.34f,   5.82f },
            { "VCPD Headquarters",                  -1277.11f, -1415.29f,   4.00f },
            { "Velvet Palm Motel",                  -1138.75f,   -972.29f,   2.40f },
            { "Vice City Hospital",                 -1100.96f,     947.39f,   6.60f },
        };
        constexpr int kInteriorCount = static_cast<int>(sizeof(kInteriors) / sizeof(kInteriors[0]));

        constexpr LocationPreset kShopsAndWrecks[] = {
            { "Acai Dreams Rooftop Pool Bar",         1973.90f,   -306.59f, 132.50f },
            { "Capri Country Club",                 -7227.96f,     165.99f,   6.80f },
            { "Cecilia's Mansion",                  -1417.95f,   3367.23f,  33.70f },
            { "Doigt d'Or Lounge",                    1969.10f,   1121.15f,   7.20f },
            { "Galina Opera House",                   -492.55f,     701.14f,   4.20f },
            { "Kingpin Bowling (Port Gellhorn)",    -6413.98f,   3216.50f,   5.50f },
            { "Malibu Club (Ground Probe)",           1300.54f,   1600.42f,   0.00f },
            { "Muscle Sands Beach Gym",               2016.78f,     404.53f,   4.80f },
            { "Paradise Wines Vineyard Bar",        -3347.87f,   5344.67f,  45.40f },
            { "Pay 'n' Spray (Downtown VC)",          -631.64f,   -254.33f,   3.70f },
            { "Pay 'n' Spray (Ocean Beach)",          1826.11f,     917.75f,   4.80f },
            { "Swampy Sal's Safari",                -3302.57f,   1403.42f,   4.70f },
            { "Three Needles Peak",                 -4760.47f,   5468.47f, 100.00f },
            { "Thrillbilly Mud Club Bar",           -3856.59f,   4975.94f,  18.70f },
            { "Vice City Police Impound",           -1243.34f, -1356.34f,   3.40f },
        };
        constexpr int kShopWreckCount = static_cast<int>(sizeof(kShopsAndWrecks) / sizeof(kShopsAndWrecks[0]));

        struct KeypadCodePreset { const char* label; const char* code; float x, y, z; };
        constexpr KeypadCodePreset kKeypadCodes[] = {
            { "Blanc & Giroux [1632]",              "1632",    -286.87f,   2234.49f,   4.27f },
            { "Brian's Lockup [7700]",              "7700",  -3254.30f, -6553.82f,   1.90f },
            { "Brian's Rent Keypad [0420]",         "0420",  -2951.94f, -6370.21f,   3.10f },
            { "Burg Facility #1 [80085]",           "80085", -8772.47f, -6755.55f, -42.90f },
            { "Casa de Empeno [1680]",              "1680",    1777.31f,   1020.44f,   4.80f },
            { "Covgari [0502]",                     "0502",    -307.58f,   2308.43f,   5.01f },
            { "Crosstown PD Lot [5270]",            "5270",    -856.80f,     784.76f,  14.10f },
            { "Donovan Banks & Co. [0104]",         "0104",  -1215.96f, -1714.88f,   4.00f },
            { "Fleeca Ocean Beach [9283]",          "9283",    1674.38f,       55.68f,   2.50f },
            { "ICEGEM Jewelry [2532]",              "2532",    -620.74f,   -181.75f,   5.00f },
            { "Kowalski [1282]",                    "1282",    -203.05f,   4057.74f,   6.80f },
            { "La Perle Laptop Clue [92665]",       "92665",   -473.11f,   1241.21f,   8.10f },
            { "Nancy's House Garage [6156]",        "6156",  -5248.09f,   5576.01f, 205.20f },
            { "Richardson Jewelry [6815]",          "6815",    -681.33f,   -101.03f,   4.80f },
            { "Rococo Rich [5853]",                 "5853",    1780.77f,     655.04f,   4.00f },
            { "Roval Jewelry [7256]",               "7256",    -334.19f,   2254.13f,   3.20f },
            { "ShoreFront Ambrosia [7468]",         "7468",  -2762.72f,   4375.62f,  23.30f },
            { "ShoreFront Downtown [3101]",         "3101",    -766.76f,   -226.09f,   2.20f },
            { "ShoreFront Ocean Beach [0161]",      "0161",    1620.48f,     230.52f,   9.00f },
            { "Skala [2407]",                       "2407",    -131.81f,   3962.81f,   6.80f },
            { "Tyson Kowalski Safe [7869]",         "7869",    -399.60f,   1274.57f,   3.10f },
        };
        constexpr int kKeypadCodeCount = static_cast<int>(sizeof(kKeypadCodes) / sizeof(kKeypadCodes[0]));

        constexpr uint64_t kKeypadPropModels[] = {
            0xB7CF00AA35C2846Cull, 0xA2ED78721A83F6B9ull, 0xAAD8B432CD9D2EC8ull,
            0x032BC48A0B947B13ull, 0xC9C5BF51B97ED988ull, 0xE0E6E7D0CCF3392Bull,
            0x8CFB053EC9F64948ull, 0xDD67B85D5B973470ull, 0x1BEED6BAC0323AC3ull,
        };

        struct RareAnimalModel { uint64_t model; const char* name; };
        constexpr RareAnimalModel kRareAnimals[] = {
            { 0x75A05266990C8F4Bull, "LEGENDARY AGH DEER"  },
            { 0x3B07B997653A57C7ull, "LEGENDARY ALLIGATOR" },
            { 0x0A96439A006436D6ull, "LEGENDARY BEAR"      },
            { 0x7A838884E2AD865Cull, "LEGENDARY BOAR"      },
            { 0x5BDB951FD578A409ull, "LEGENDARY COYOTE"    },
            { 0x15E27C8DD4E7B55Bull, "LEGENDARY CROCODILE" },
            { 0x37DCBB4393B34BD3ull, "LEGENDARY DEER"      },
            { 0x45B215F3E2E37C29ull, "LEGENDARY FOX"       },
            { 0xE33C86AE4646CB4Eull, "LEGENDARY PANTHER"   },
            { 0x261B04D6FAF12141ull, "MUTATED CROCODILE"   },
            { 0xC8075BDF1823F37Eull, "MUTATED DUCK"        },
            { 0x36AFAD903A6373FBull, "MUTATED GULL"        },
            { 0xFF5E4870D8D101D6ull, "MUTATED PELICAN"     },
        };

        struct FactionPreset { const char* label; uint32_t hash; };
        constexpr FactionPreset kFactions[] = {
            { "Default (Player)",     0x6F0783F5u },
            { "Cash City",            0x471C5F65u },
            { "Civilian",             0xE884F9B9u },
            { "FAP",                  0x7BA5D029u },
            { "Final Chapter",        0x8C74960Fu },
            { "Gravelli Group",       0x3578AAC7u },
            { "Guardia Brothers",     0x2B2C5C38u },
            { "Kingfishers",          0x0072A73Du },
            { "Kolt & Associates",    0xCC7D7358u },
            { "La Polilla Negra",     0x6548CAB1u },
            { "M7",                   0x618CAA60u },
            { "Military",             0xAD7B8C13u },
            { "Pill Gang",            0xC43203B9u },
            { "Police / Law",         0xA49E591Cu },
            { "PTT Youngins",         0x701A77A4u },
            { "San4San",              0x35ABD691u },
            { "Security Guard",       0xB85C6736u },
        };
        constexpr int kFactionCount = static_cast<int>(sizeof(kFactions) / sizeof(kFactions[0]));

        constexpr uint32_t kGangHashes[] = {
            0x0072A73Du, 0x2B2C5C38u, 0x6548CAB1u, 0xCC7D7358u, 0x35ABD691u, 0x8C74960Fu,
            0x618CAA60u, 0x471C5F65u, 0x701A77A4u, 0x7BA5D029u, 0x3578AAC7u, 0xC43203B9u,
            0x36E7325Fu, 0x4BAD542Cu, 0x96C5C46Cu,
        };

        struct DatePreset { const char* label; int day, month, year; };
        constexpr DatePreset kDatePresets[] = {
            { "Spring (Apr 10)", 10,  3, 2026 },
            { "Summer (Jul 15)", 15,  6, 2026 },
            { "Autumn (Oct 20)", 20,  9, 2026 },
            { "Winter (Dec 24)", 24, 11, 2026 },
        };
        constexpr int kDatePresetCount = static_cast<int>(sizeof(kDatePresets) / sizeof(kDatePresets[0]));

        struct WeaponAttachPreset { const char* label; uint32_t itemHash; uint32_t slotHash; bool detachable; };
        constexpr WeaponAttachPreset kWeaponAttachments[] = {
            { "Accessory: Flashlight 2",      0x134E29FEu, 0xC81B0D17u, true  },
            { "Magazine: Extended Mag",       0x2F68482Cu, 0xC5B5BC6Fu, false },
            { "Magazine: Standard Mag",       0x08AC41C7u, 0xC5B5BC6Fu, false },
            { "Muzzle: Compensator",          0x40FA16B8u, 0xF7503AE7u, true  },
            { "Muzzle: Suppressor",           0x91F589DFu, 0xF7503AE7u, true  },
            { "Muzzle: Suppressor 2",         0x68553697u, 0xF7503AE7u, true  },
            { "Optic: Mini Holo Sight",       0xEB644A7Bu, 0xE31B4727u, true  },
            { "Sights: Improved Sights",      0xE5C06049u, 0xC2ECD281u, false },
            { "Sights: Standard Sights",      0xA500EB8Eu, 0xC2ECD281u, false },
            { "Trigger: Fast-Fire Trigger",   0x2F54897Fu, 0xF14EB819u, false },
        };
        constexpr int kWeaponAttachCount = static_cast<int>(sizeof(kWeaponAttachments) / sizeof(kWeaponAttachments[0]));

        constexpr const char* kGravityNames[] = { "Normal", "Low", "Moon", "Zero" };
        constexpr const char* kFollowDistNames[] = { "Game Default", "Near", "Medium", "Far" };
        constexpr const char* kAimZoneNames[] = { "Head", "Chest" };
        constexpr const char* kAimPriorityNames[] = { "Crosshair", "Nearest", "Lowest HP" };
        constexpr const char* kTargetModeNames[] = { "Game Default", "Assisted Aim (Full)", "Assisted Aim (Partial)", "Free Aim (Assisted)", "Free Aim" };
        constexpr const char* kEspModeNames[] = { "DX12 Slate Overlay", "OOTB Game Sprites", "Both (Overlay + Sprites)" };
        constexpr const char* kEspThemeNames[] = { "Sage Slate", "Tactical Cyan", "High-Vis Amber", "Crimson" };
        constexpr const char* kSaveSlotNames[] = { "Slot 1 (INI Saved)", "Slot 2", "Slot 3", "Slot 4", "Slot 5" };
        constexpr const char* kFormationNames[] = { "Default", "Circle Around", "Line Abreast", "Spread Out" };
        constexpr const char* kSeatNames[] = { "Driver (-1)", "Front Passenger (0)", "Rear Left (1)", "Rear Right (2)" };
        constexpr const char* kHeadlightModeNames[] = { "Game Default", "Force Off", "Force On", "Full High Beams" };
        constexpr const char* kShakeModeNames[] = { "Off", "Handheld", "Heavy Rumble", "Earthquake" };
        constexpr float kShakeAmps[] = { 0.0f, 0.35f, 1.8f, 4.0f };
        constexpr const char* kClockSpeedNames[] = { "Real-Time (60s/min)", "Slow (15s/min)", "Default (5s/min)", "Fast (1s/min)", "Timelapse (0.2s/min)", "Ultra-Fast (33ms/min)" };
        constexpr int kClockSpeedMs[] = { 60000, 15000, 5000, 1000, 200, 33 };
        constexpr int kClockSpeedCount = static_cast<int>(sizeof(kClockSpeedMs) / sizeof(kClockSpeedMs[0]));

        struct ExplosionPreset { const char* label; int tag; };
        constexpr ExplosionPreset kExplosionTypes[] = {
            { "Big Fire",            3 },
            { "Car Blast",           5 },
            { "Dynamite",           25 },
            { "Dynamite Arrow",     31 },
            { "Explosive Bullet",   12 },
            { "Fire Arrow",         30 },
            { "Fire Extinguisher",  16 },
            { "Firework",           21 },
            { "Flame Jet",           9 },
            { "Flashbang",          53 },
            { "Grenade",             0 },
            { "Heli Blast",         56 },
            { "Hi-Octane",           4 },
            { "Lightning Strike",   33 },
            { "Molotov Fire",        2 },
            { "Petrol Can",         44 },
            { "Petrol Pump",         7 },
            { "Phosphorous Bullet", 32 },
            { "Plane Blast",         6 },
            { "Proximity Mine",     54 },
            { "Rocket",             38 },
            { "Smoke Cloud",        13 },
            { "Steam Jet",           8 },
            { "Sticky Bomb",         1 },
            { "Tanker Blast",       39 },
            { "Tear Gas",           14 },
            { "Truck Blast",        45 },
            { "Water Hydrant",      10 },
        };
        constexpr int kExplosionTypeCount = static_cast<int>(sizeof(kExplosionTypes) / sizeof(kExplosionTypes[0]));

        struct VehModPreset { const char* label; uint32_t hash; };
        constexpr VehModPreset kVehModPresets[] = {
            { "Armor: Bulletproof Windows",0xB8F23806u },
            { "Boost: Nitro Kit A",        0x1B6F6504u },
            { "Boost: Nitro Kit B",        0x587B20F4u },
            { "Finish 1: Carbon",          0x2DEF39FAu },
            { "Finish 1: Metallic",        0x11682522u },
            { "Finish 2: Carbon",          0x1A73A67Au },
            { "Headlights: Red",           0xAA305136u },
            { "Neon Front: Cyan",          0xC2AE7761u },
            { "Neon Front: Green",         0xD5457B3Fu },
            { "Neon Front: Purple",        0x3526364Fu },
            { "Neon Rear: Blue",           0x175266E7u },
            { "Neon Rear: Mint",           0x592E305Fu },
            { "Neon Rear: Red",            0x3FF528DFu },
            { "Paint 1: Black",            0xCD483452u },
            { "Paint 1: Hickory Brown",    0x005D8CA0u },
            { "Paint 1: White",            0x7607D92Bu },
            { "Paint 2: Black",            0x7D72166Du },
            { "Paint 2: White",            0x9F1B818Eu },
            { "Premix: Sea Green",         0xDBB5378Au },
            { "Window Tint: Blackout",     0xA4BAA01Bu },
        };
        constexpr int kVehModPresetCount = static_cast<int>(sizeof(kVehModPresets) / sizeof(kVehModPresets[0]));

        constexpr uint32_t kNitroRecipeHashes[] = { 0x1B6F6504u, 0x587B20F4u };
        constexpr uint32_t kCleanWearHashes[] = {
            0x0BAF33D1u, 0xF9C270BBu, 0x1DFB7DD6u, 0x1296D630u, 0x94DD81F3u, 0x94B4B4BCu
        };
        constexpr uint32_t kTrackerHashes[] = {
            0x3A402C7Eu, 0xBCD8A25Fu, 0x6CFDDD3Eu, 0x499DEBECu, 0x8BC8BE8Du
        };

        struct VehLookPreset { const char* label; uint32_t presetHash; uint64_t modelHash; };
        constexpr VehLookPreset kVehLookPresets[] = {
            { "1776 Phantom", 0x70792E8Bu, 0xEFA16C1FC306C197ull },
            { "Acid Youga", 0x22FBA983u, 0x96E180FBD7265F71ull },
            { "Allegiance Dorado", 0xEC7E898Fu, 0x109C27150483CB0Full },
            { "Alpha Bison", 0x2F56BEA2u, 0x090032E09079F6FEull },
            { "Ambergris Torlan", 0x6D0B2BEEu, 0x132AA45AE110FEDBull },
            { "Anarchist Dominator", 0xBF21B971u, 0x5C47104599AA0B25ull },
            { "Apocalypse Stallion", 0xE55B138Eu, 0x48AE8B3AD2BCF538ull },
            { "Atlantic Volatus", 0x0DB71D5Fu, 0xD1AC77F0E14DBC67ull },
            { "Avalanche Supervolito", 0x3C230275u, 0x1B71D2901009EB57ull },
            { "Azalea Street Blazer", 0xC7B68315u, 0xF72D33977C9E3BBBull },
            { "Bareback Cypher", 0x01CBDEF4u, 0x321B763D05866BADull },
            { "Battler Picador", 0x3D0AE4D0u, 0x0BF60E4074345147ull },
            { "Beer Buggy Bandito", 0xE4A66ED0u, 0xAE4C6DB4025AB2FEull },
            { "Beer Monster Marshall", 0x38987ADCu, 0x218ED6596DF2B209ull },
            { "Beer Nuts Yosemite", 0x4027CD57u, 0x896C98E9E590C2EBull },
            { "Berserker Sanchez", 0xB5C00EC0u, 0x10D323D555AC74DBull },
            { "Big Cat Furia", 0x297CE0D3u, 0x53A3F4AE497E0C3Bull },
            { "Big Game Airboat", 0xA0D6E555u, 0x10880FEC5B245C35ull },
            { "Big Shot Baller-STD", 0xA8AFCFC9u, 0x40992EE4E6B8203Dull },
            { "Black Dragon Mallard", 0xBCE463CCu, 0xF9C61F0E90752BEDull },
            { "Black Dragon Maverick", 0x774971C3u, 0x7261F9EAA39B720Eull },
            { "Black Moth Kamacho", 0x0D86C547u, 0x42DC813EB4C33611ull },
            { "Black Widow Emerus", 0x12BEE238u, 0x9132B1FA6B156C7Cull },
            { "Blazin' Phoenix", 0x9B7157CFu, 0x7D409A35DAD5745Bull },
            { "Blazing Mallard", 0xC0FDB773u, 0xF9C61F0E90752BEDull },
            { "Blood Fever Sovereign", 0xA00EF733u, 0x9E726DFFC8D22DECull },
            { "Blood Moon Bandito", 0xDF9CBD9Eu, 0xAE4C6DB4025AB2FEull },
            { "Blue Drake Penumbra", 0xD1C6B30Cu, 0xAB82B7E169E2278Eull },
            { "Blue Silk Walton", 0x235764F0u, 0xB74B3DC9EF39491Eull },
            { "Bogskimmer Sea Sparrow", 0x67AD1C63u, 0xA71A14DE62ABC578ull },
            { "Booty Bang Cavalcade", 0x83320098u, 0xE10EC77986103679ull },
            { "Booty Bang Nimbus", 0x633F3DE3u, 0xE083106878133705ull },
            { "Booty FCR 1000", 0xF3BAC7C7u, 0xC7F646CD87F9A2F4ull },
            { "Brimstone Golfer", 0x958CF13Bu, 0xB59FFDA014CF5C1Aull },
            { "Broken Oak Bobcat", 0xA450E72Bu, 0xB9B9435DF4F32CE5ull },
            { "Bubblegum Growler", 0x60BDCFCDu, 0x45F41128D3E3CCE2ull },
            { "Bullion Gauntlet", 0xF6F782C9u, 0x89A0FB6C8537830Eull },
            { "Burning Cypher", 0x13D7A18Du, 0x321B763D05866BADull },
            { "Burnished Alvino", 0xEE805833u, 0x303FCE14BF767611ull },
            { "Buttermilk Comet Retro", 0x71FA6E48u, 0xD13C87879EDBAE35ull },
            { "Camo Caddy", 0x283CA5FBu, 0x7859CDC26928CE2Dull },
            { "Candyman Scorcher", 0xC364F9FDu, 0xB8A9409BD69C586Cull },
            { "Celebration Caddy", 0x67AE2AD1u, 0xB961DE72C18EDF77ull },
            { "Cellerica Caddy", 0x002EB6CDu, 0x7859CDC26928CE2Dull },
            { "Cellerica Shamal", 0xE53B3054u, 0xA12D0ADFB58E0BC1ull },
            { "Chameleon Elegy", 0x53AAEDF4u, 0xD3A19CECE719C563ull },
            { "Cherry Popper Boxville", 0x03149F19u, 0xEFBDE46D13A6E565ull },
            { "Cheshire Rebel", 0xBB27F000u, 0xE6D023B848F1A02Cull },
            { "Chrome Street Blazer", 0x8BCD6C57u, 0xF72D33977C9E3BBBull },
            { "Citrus Ganado", 0x5429B908u, 0x65A46D35B8A9CFADull },
            { "Cold Case L35P", 0xACF677A7u, 0x4788466D317AC90Cull },
            { "Cotton Candy Devanity", 0xFCDD35E0u, 0xE0E74980BEB45423ull },
            { "Cousin Carlo's Akane", 0x5DDB8DEAu, 0x81C17FD1616D25F4ull },
            { "Cultist Nightblade", 0x6B59623Fu, 0xA31EFFE428B7274Cull },
            { "Dante's Vitello", 0x2427C93Du, 0xB6D4DCD1E5ACCBE0ull },
            { "Darkling Dominator", 0x883DA9E1u, 0xC9B18CF6B7CCF553ull },
            { "Diamond Jubilee", 0x6733DE34u, 0xDFEDAFE6AF0544CAull },
            { "Dirt Rocket Zombie Bobber", 0xB6A86885u, 0xABC6A0AF403D7B74ull },
            { "DIY Chavos", 0xA5F685C8u, 0x08B52B6B0C6D8F2Cull },
            { "Dogfight FCR", 0x1BD38367u, 0xC7F646CD87F9A2F4ull },
            { "Dolce Vita RSX", 0xDCFA746Eu, 0xFC18EF4CCE88602Dull },
            { "Donk Boomazoom", 0xFB94D563u, 0x3CBD42C50F146E14ull },
            { "Donk Caddy", 0x9C2859E6u, 0x7859CDC26928CE2Dull },
            { "Donk Verus", 0xFD3E679Du, 0x4B82320CC5293143ull },
            { "Dot Matrix Dibnah", 0x3BAD7C24u, 0x253F459366E7DC59ull },
            { "Double T", 0xEF1D450Au, 0xBBE573F0B7DA49A8ull },
            { "Dr Sheehan's Airboat", 0xA1533EDCu, 0x10880FEC5B245C35ull },
            { "Dragonfly Volatus", 0x34980C21u, 0xD1AC77F0E14DBC67ull },
            { "Drifter Elegy", 0xB3F46357u, 0xD3A19CECE719C563ull },
            { "DriveShaft Banshee", 0xAE1F0B09u, 0x4892BE1F9E76DE37ull },
            { "DriveShaft Devanity", 0xF0A6D024u, 0xE0E74980BEB45423ull },
            { "DriveShaft Gauntlet", 0xD5A96FF8u, 0x89A0FB6C8537830Eull },
            { "DriveShaft Hustler", 0x2FFE9BE7u, 0x2F81C06CC0A606B0ull },
            { "DriveShaft Journey", 0xDBAD8E5Du, 0x21D5061307A28EDCull },
            { "DriveShaft Marshall", 0x9B5807E5u, 0x218ED6596DF2B209ull },
            { "DriveShaft Sovereign", 0x2AAD89EAu, 0x9E726DFFC8D22DECull },
            { "DriveShaft Youga", 0x178F37A4u, 0x96E180FBD7265F71ull },
            { "Emerald Zombie Bobber", 0x6F691726u, 0xABC6A0AF403D7B74ull },
            { "Emilio's Lectro", 0xD9510B52u, 0x3E6C5CF47EB6609Dull },
            { "Enforcer Coquette", 0xA5088879u, 0x96F79E5E3405B7E9ull },
            { "Erotic Journey", 0xDFAD0EA9u, 0x21D5061307A28EDCull },
            { "Fatstaks Dubsta", 0x0D410244u, 0x2E0B7176D1978A5Cull },
            { "Finns Reclaimer", 0x7B2B0A02u, 0x272CFEA2B47C0A26ull },
            { "Flamingo Bobcat", 0x1ED9AB07u, 0x5003005B5D442414ull },
            { "Flipside Enduro", 0x098BD363u, 0xC63881012176A9D4ull },
            { "Flower Child Woodland", 0x14B94CEAu, 0x78BDE0055076A5DEull },
            { "Freddie's Dubsta", 0xBEA54383u, 0x2E0B7176D1978A5Cull },
            { "Fruit Outlet Walton", 0x4B445E4Cu, 0xB74B3DC9EF39491Eull },
            { "Gator Shack Bison", 0x513AD221u, 0x9F29DF31FB88898Full },
            { "Getaway Grouse", 0xAE4E9174u, 0xD9B8ECE077B55D68ull },
            { "Ghost Cruiser", 0x22F02D4Fu, 0xC90B5928E300DA7Full },
            { "Gilded Dubsta", 0x5772EB1Fu, 0x2E0B7176D1978A5Cull },
            { "GILF Windsor", 0x3E07A5D6u, 0xE35F4C932B2E9C3Full },
            { "Glacier Erode", 0xD122E505u, 0x80E3E11FE143AFD4ull },
            { "Glamor Caddy", 0x5FD36BB9u, 0x7859CDC26928CE2Dull },
            { "Glitterbomb APOC", 0x65806164u, 0x460AE9E4BC7992D1ull },
            { "Gold Rush Tempesta", 0x6A3806D9u, 0xC5DFEB180225A12Aull },
            { "Gold Scarab Windsor", 0xEC526709u, 0xE35F4C932B2E9C3Full },
            { "Gravekeeper Walton", 0x77B61B90u, 0xB74B3DC9EF39491Eull },
            { "Hellraiser Avarus", 0x0AA70462u, 0x94A0AD092C470C9Dull },
            { "Henshaw Rhode", 0xCBB02426u, 0x9B5FFA9D722EF2D7ull },
            { "Honeycomb Emerus", 0x6B5CD6BBu, 0x9132B1FA6B156C7Cull },
            { "Hornet Growler", 0xF39A8E8Fu, 0x45F41128D3E3CCE2ull },
            { "Hung Carbon RS", 0x20EEBB17u, 0x736D06980A834213ull },
            { "Immortal BMX", 0x3BBDDBA4u, 0x70D54E4D43616BCBull },
            { "Independence Boomazoom", 0xD46930C2u, 0x3CBD42C50F146E14ull },
            { "Jackals Caracara", 0x9330C9C3u, 0x72FF33CB56CBAFCBull },
            { "Jackals Sanchez", 0xDD3AD68Cu, 0x10D323D555AC74DBull },
            { "Kinetic Dominator", 0xB1C9AB7Cu, 0xC9B18CF6B7CCF553ull },
            { "King of Swing Youga", 0xFDD4B4ADu, 0x9694FFEC76339500ull },
            { "Kowaachobee Airboat", 0xB26CBBB3u, 0x10880FEC5B245C35ull },
            { "Kyle's Mallard", 0xCA82007Fu, 0xF9C61F0E90752BEDull },
            { "Lacewing Maverick", 0x149B25EFu, 0x58FC7079F9A30ABAull },
            { "Lagoon Schafter", 0xC632596Du, 0xFC18BB001EEEAB2Full },
            { "Lipgloss Vitello", 0xA442345Eu, 0xB6D4DCD1E5ACCBE0ull },
            { "Love Buggy Outlaw", 0x9C63A4A4u, 0x047F7E807B407545ull },
            { "Love Fist Shamal", 0xFA2F8C2Fu, 0xA12D0ADFB58E0BC1ull },
            { "Love Fist Youga", 0xF388C1D5u, 0x9694FFEC76339500ull },
            { "Lowrider Boomazoom", 0x71E3D1FCu, 0x3CBD42C50F146E14ull },
            { "Lowrider Caddy", 0xADD130DEu, 0x7859CDC26928CE2Dull },
            { "Lustrous Toros", 0x5016BD80u, 0xA01897A6CC17886Aull },
            { "Meteor Duster", 0x236B45DDu, 0xA44599A225B944EEull },
            { "Millionaire BMX", 0xBA8DFC4Cu, 0x70D54E4D43616BCBull },
            { "Mojito Tempesta", 0x352265CCu, 0xC5DFEB180225A12Aull },
            { "Monster Futo", 0xB5999686u, 0x4C4015FEB328AF2Cull },
            { "Mosaic Dibnah", 0xF9E846DBu, 0x253F459366E7DC59ull },
            { "Muckspreader Bandito", 0x6843C29Cu, 0xAE4C6DB4025AB2FEull },
            { "Mud Crasher Rancher", 0xFD180FC3u, 0xFDC2384703533C75ull },
            { "Murica Dominator", 0x084B316Au, 0xC9B18CF6B7CCF553ull },
            { "Narcos Cavalcade", 0x148E3B60u, 0xE10EC77986103679ull },
            { "Naughty Boy Airboat", 0xDFCD02D2u, 0x10880FEC5B245C35ull },
            { "Nugget Boomazoom", 0x54F80F13u, 0x3CBD42C50F146E14ull },
            { "Ocean Pearl CB69", 0x6D7489A3u, 0x7929BE798B1D0469ull },
            { "Old Glory Caracara", 0xE3517767u, 0x72FF33CB56CBAFCBull },
            { "Oubliette Coquette", 0xBBB49691u, 0xD71B36A1BD18A62Cull },
            { "Oxygen Zombie Bobber", 0x540AA6FDu, 0xABC6A0AF403D7B74ull },
            { "Pacific Manchez", 0x9556B575u, 0x502184DCCEADEC47ull },
            { "Party Girl Penumbra", 0x03DDEEF4u, 0xF213540D1A44A7F7ull },
            { "Partytime Caddy", 0x0AB22D5Bu, 0x7859CDC26928CE2Dull },
            { "Peacock Sovereign", 0xB0D6247Eu, 0x9E726DFFC8D22DECull },
            { "Peppermint Stanier", 0x3390171Fu, 0xBF0A70C52349C98Full },
            { "Pharaoh Sanchez", 0x5B88A42Cu, 0x10D323D555AC74DBull },
            { "Pink Champagne Caddy", 0xD1E4F6C0u, 0x7859CDC26928CE2Dull },
            { "Pink Licorice Astron", 0x993E3CB6u, 0x233129AD7F008CCFull },
            { "Pink Sunset Baller", 0x0420945Du, 0xAC66DA55BED1EB5Full },
            { "Pop Art Cypher", 0x9BF92BEBu, 0x321B763D05866BADull },
            { "Preacher's Moocher", 0xC9C8417Du, 0x071F190F26C024CCull },
            { "Princess Jubilee", 0xB80C8DB9u, 0xDFEDAFE6AF0544CAull },
            { "Punk Putter Caddy", 0xA0C42EB1u, 0x7859CDC26928CE2Dull },
            { "Pussycat Mammatus", 0x955BA150u, 0x67A1CBFE0ADDFD54ull },
            { "Queen Bee Paragon", 0x2858D6BFu, 0xD97CB42A0C5CC67Dull },
            { "Rainbow Ripple L20S", 0xBC1F0515u, 0xAF87F68524660D3Cull },
            { "Rampant Stallion", 0x389FA419u, 0x48AE8B3AD2BCF538ull },
            { "Raul's Tempesta", 0x144530D7u, 0xC5DFEB180225A12Aull },
            { "Red Apple Orchard Rancher", 0x9406B65Du, 0xFDC2384703533C75ull },
            { "Red Queen Dubsta", 0x58E721F3u, 0x2E0B7176D1978A5Cull },
            { "Revenant Gauntlet", 0xCA351FF3u, 0x89A0FB6C8537830Eull },
            { "Revolutionary Azure", 0xAD0B00CDu, 0x56A1339AB42CC155ull },
            { "Rocket Slamvan", 0x0302BD72u, 0xC5101D817A676095ull },
            { "Royal Ruby Emerus", 0xA5871F08u, 0x9132B1FA6B156C7Cull },
            { "Royal Sanchez", 0x4ADB02D1u, 0x10D323D555AC74DBull },
            { "Rudolph Tao", 0x6B189D60u, 0xFA7E8F53297907DCull },
            { "Sandblasted Cliffhanger", 0x1CE31F57u, 0x0664E3ECEF2012C2ull },
            { "Seafoam Picador", 0xB769CBE3u, 0x0BF60E4074345147ull },
            { "Seashell Boomazoom", 0x0E3292E8u, 0x3CBD42C50F146E14ull },
            { "Seaspray Emerus", 0x9CC332FDu, 0x9132B1FA6B156C7Cull },
            { "She's All That Blista", 0x328DCDD4u, 0x2C2AED8CDC208C27ull },
            { "Shining Sea Squalo", 0x1C47E318u, 0x1894B0C683E7E218ull },
            { "Shrimp and Save Shifter", 0x1E64B305u, 0x72B512241F9BB986ull },
            { "Silver Bullet Mallard", 0x4E0F7865u, 0xF9C61F0E90752BEDull },
            { "Smush! Ganado", 0x09695F4Eu, 0x65A46D35B8A9CFADull },
            { "Soaring Phoenix", 0x56E2E2F9u, 0x7D409A35DAD5745Bull },
            { "Spec Ops Boomazoom", 0x20269D0Bu, 0x3CBD42C50F146E14ull },
            { "Speedy Boomazoom", 0x4E013EE0u, 0x3CBD42C50F146E14ull },
            { "Springtime Sungrazer", 0xE39DD5A4u, 0x4491DD0C59FF2889ull },
            { "Status RSX", 0x047844DFu, 0xFC18EF4CCE88602Dull },
            { "Stolen Valor 300-H", 0xE563923Du, 0x01707A893E970344ull },
            { "Street Art Squalo", 0x62135F37u, 0x1894B0C683E7E218ull },
            { "Sunrise Emperor", 0x9CC2E20Eu, 0x8DB3B5E206EACA67ull },
            { "Sunset Sanchez", 0x04364DF2u, 0x10D323D555AC74DBull },
            { "Swampy Sal's Caddy", 0x4DAE8100u, 0x7859CDC26928CE2Dull },
            { "Sweet Land Caddy", 0x503A05A9u, 0x7859CDC26928CE2Dull },
            { "Tactical Caddy", 0xFD3B19DFu, 0x7859CDC26928CE2Dull },
            { "Tap-Tap Walton", 0x4ACFE1DFu, 0xB74B3DC9EF39491Eull },
            { "Thicc Esskey", 0xA5AAF75Fu, 0x87B6C9B709DD0B2Full },
            { "Third Eye Youga", 0x0CDDB44Cu, 0x9694FFEC76339500ull },
            { "Thirsty Grouse", 0xE10576E1u, 0xD9B8ECE077B55D68ull },
            { "Tormentor Street Blazer", 0x1C34E01Fu, 0xF72D33977C9E3BBBull },
            { "Trash Rebel", 0xF916EB7Du, 0xE6D023B848F1A02Cull },
            { "Trippin' Picador", 0x06EC0AECu, 0x0BF60E4074345147ull },
            { "Turbo Ruiner", 0x7BEF7717u, 0xFD7543F31248CA3Aull },
            { "Twinstripe Vigero", 0x1C1470AFu, 0x30034415462A23E1ull },
            { "Valiant Tempesta", 0x1F500350u, 0xC5DFEB180225A12Aull },
            { "Venomous Marshall", 0x5FAFAF2Fu, 0x218ED6596DF2B209ull },
            { "Venturas BLVD Elegy", 0xCBDEC502u, 0xD3A19CECE719C563ull },
            { "Vice Vinyl Coquette", 0xB5B18426u, 0x96F79E5E3405B7E9ull },
            { "Westbound Azure", 0x7F5E17F6u, 0x56A1339AB42CC155ull },
            { "Will O' The Wisp Airboat", 0xB5EEDF9Cu, 0x10880FEC5B245C35ull },
            { "Yesteryear Boomazoom", 0x184543FFu, 0x3CBD42C50F146E14ull },
        };
        constexpr int kVehLookPresetCount = static_cast<int>(sizeof(kVehLookPresets) / sizeof(kVehLookPresets[0]));

        struct LoadoutPreset { const char* label; uint32_t hash; };
        constexpr LoadoutPreset kLoadouts[] = {
            { "Baseball Bats Kit",               0x20B3DA81u },
            { "Compact Grenade Launcher",        0x070D745Du },
            { "Cop Shotgun (2 Weapons)",         0x57E18848u },
            { "Gang Knives Kit",                 0x08D795FFu },
            { "Guard Kit (2 Weapons)",           0x082D3035u },
            { "Heavy LMG Kit",                   0x2D58B65Eu },
            { "Heavy Sniper Kit",                0x3EEA59B1u },
            { "Military Pistol (1 Weapon)",      0x56DB2FB0u },
            { "Military Rifle (2 Weapons)",      0xF53D963Eu },
            { "Moto Cop (Taser + Pistol)",       0x2ACDAC39u },
            { "NOOSE Assault Kit",               0x224DB8CCu },
            { "NOOSE Shotgun Kit",               0x3D3FB981u },
            { "NOOSE SMG Kit",                   0x19DA9F71u },
            { "NOOSE Sniper Kit",                0x4B3C2FFDu },
            { "RPG + Rifle Kit",                 0x4153E663u },
            { "RPG Rocket Squad",                0x232CF73Fu },
            { "Security Guard (2 Weapons)",      0x78C3AB56u },
            { "Speargun Kit",                    0x02AE657Bu },
            { "Street Melee Kit",                0x1A0BF2D0u },
            { "SWAT Tactical (3 Weapons)",       0xF2B974F6u },
            { "Workshop Tools Melee",            0x0B670A1Bu },
        };
        constexpr int kLoadoutCount = static_cast<int>(sizeof(kLoadouts) / sizeof(kLoadouts[0]));

        constexpr uint32_t kAllAmmoHashes[] = {
            0x743D4F54u, 0x64356159u, 0x6C7D23B8u, 0x0D05319Fu, 0x7BCB8955u,
            0x0FBFDA6Fu, 0x4C98087Bu, 0x90083D3Bu, 0x6AA1343Fu, 0x9FC5C882u,
            0x785B097Bu, 0x7EE6CAA1u, 0x171F0CF9u, 0x57BD498Fu, 0x96A68870u,
            0x67E45803u, 0x2144350Eu, 0x5633F9D5u, 0x9AAA64ACu, 0xF84B15C2u,
            0x03B11851u, 0x30240037u, 0x3DF292D0u, 0x4B38F8A1u, 0x58D8D007u,
            0x6D3194F3u, 0x7E2CAA45u, 0x8328416Bu, 0xA1E86D1Bu, 0xBA2D509Bu,
            0xC2A7045Au, 0xEF63BC28u, 0xFC22653Au,
        };

        struct FilterPreset { const char* label; uint32_t hash; };
        constexpr FilterPreset kFilters[] = {
            { "Off (Default)",            0u          },
            { "Acid Chromatic Warp",      0x4C1DB355u },
            { "Adrenaline Rush",          0x4B46D180u },
            { "Aerial Drone Cam",         0x7FC8DBC0u },
            { "Arcade CRT Overlay",       0x4AD65417u },
            { "Binoculars Overlay",       0xBC20DB97u },
            { "Black & White",            0x4F59E1C7u },
            { "Borescope Lens",           0xCE4D20AFu },
            { "Bug Cam Lens",             0x98B1BCCFu },
            { "Bullet Time Look",         0xB1C9AD37u },
            { "CCTV Lens Overlay",        0x5010EBCEu },
            { "Circle of Hell",           0x284FE3D3u },
            { "Clear Horizon (Low Haze)", 0x35ACE1C6u },
            { "Club Drug: Spangled",      0xCB4C2C7Fu },
            { "Concussion Blur",          0x33521483u },
            { "Crimson Pulse",            0x9957219Fu },
            { "Crisp No-Fog & No-Bloom",  0xC202BDB6u },
            { "Deep Abyss",               0x8EB53546u },
            { "Door Peephole Overlay",    0x08E02CDAu },
            { "Dreamscape Trip",          0xEC11363Du },
            { "Drone Lens Overlay",       0xA8B53E1Au },
            { "Drug Trip Distort",        0xF0BC04E7u },
            { "Drunk Distort",            0x926B7772u },
            { "Film Grain",               0x7D3D97DAu },
            { "Filmic Tonemap",           0x5148E955u },
            { "Flashback Grade",          0xDC7BD633u },
            { "Fog: Dense Fog",           0x97F0EE9Fu },
            { "Fog: Dust Storm",          0xACF74FC1u },
            { "Fog: Heavy Haze",          0x5593FA80u },
            { "Fog: Mist",                0xDDC4EB33u },
            { "Fog: Pitch Black",         0xB0FF784Cu },
            { "Fog: Sea Fog",             0x4D71A6C0u },
            { "Fog: Smog",                0x21B4A78Au },
            { "FPS: Low Detail (0.1x)",   0x878ABDF9u },
            { "FPS: Low Grass",           0x652D0729u },
            { "FPS: Low Shadows",         0x6FC8F456u },
            { "FPS: No Reflections",      0xFFC4ED39u },
            { "FPS: Short Draw Dist",     0xEF67FB79u },
            { "Full Bright (+2 EV)",      0x44219129u },
            { "Ghost Hotel Look",         0xF2813C17u },
            { "Golden Sunset Grade",      0x1EE68881u },
            { "Haunted Possession",       0x74DBA8B5u },
            { "Hell World Overlay",       0x0A33CD7Bu },
            { "Hyper-Vivid (2x Sat)",     0x62954B8Eu },
            { "Inferno Hell Trip",        0x41FE5D25u },
            { "Kill Cam Grade",           0xBCC680D1u },
            { "MKU Psychedelic Trip",     0xD554BCE7u },
            { "Muted Cinema",             0x27B86BE7u },
            { "Night Vision Grade",       0x8074D52Bu },
            { "Nightclub Trip",           0xBD7DE50Eu },
            { "Nitrous Boost Look",       0xB2DF0F32u },
            { "No Bloom",                 0x65045375u },
            { "Ocean Underwater",         0xA2663418u },
            { "Party Mode Glow",          0x4DE35220u },
            { "Pastel Lime-Pink",         0xEA12CDDEu },
            { "Photo: Chromatic Aberr",   0x82AE3E2Fu },
            { "Photo: Cool Temp",         0x61518456u },
            { "Photo: High Exposure",     0x759D8DA0u },
            { "Photo: High Vibrancy",     0x1975F908u },
            { "Photo: Low Exposure",      0x35D0A993u },
            { "Photo: Mirror X",          0xC70ED517u },
            { "Photo: Special 1",         0x24772447u },
            { "Photo: Special 2",         0x15E8872Au },
            { "Photo: Special 3",         0xFC28D3ABu },
            { "Photo: Special 4",         0xB1723E3Fu },
            { "Photo: Special 5",         0xE6D8290Au },
            { "Photo: Special 6",         0xBDE6340Bu },
            { "Photo: Warm Temp",         0x1F215203u },
            { "Police Blue Grade",        0xEA4D4BFFu },
            { "Prism Hallucination",      0x04E40025u },
            { "Rampage Look",             0xDBFE834Eu },
            { "Red Room Trip",            0x8C119028u },
            { "Retro Scanline Cam",       0x340C3607u },
            { "Scuba Mask Overlay",       0xD4479D4Cu },
            { "Security Camera",          0x93787E89u },
            { "Sniper Scope Overlay",     0x3BCC8C7Eu },
            { "Spy Cam (Green)",          0xF5AE4A07u },
            { "Stimulant Crash (Dark)",   0x60E7C04Cu },
            { "Stimulant Rush (Clean)",   0x1F06240Bu },
            { "Superjump Sky Trip",       0xE9928D30u },
            { "Tactical Night Vision",    0x8655EAC1u },
            { "Taser Shock FX",           0xCF161C27u },
            { "Telescope Overlay",        0x062D8915u },
            { "Toxic Neon Green",         0xFE313221u },
            { "UFO / Alien Trip",         0x18EAD869u },
            { "UFO Fire Room",            0x551667ACu },
            { "UFO Milk / Whiteout",      0xC54D1965u },
            { "UFO Radiation Room",       0x67B4F541u },
            { "UV Blacklight Club",       0x7F140945u },
            { "Vice Electric Cyan",       0x1DD11506u },
            { "Vivid Color",              0x95A58E67u },
            { "Warm Noir B&W",            0x35E3B679u },
            { "Warm Sunglasses",          0x686DAA86u },
            { "Wasted / Busted B&W",      0xB10B8920u },
            { "Weed Haze",                0x03E4B6C9u },
        };
        constexpr int kFilterCount = static_cast<int>(sizeof(kFilters) / sizeof(kFilters[0]));

        constexpr uint32_t kWorldFxHashes[] = {
            0u,
            0xDF663C05u, 0xA53CC7B3u, 0xB6F9EB2Du, 0x88C70EC8u,
            0x1AAC3290u, 0xEBE65505u, 0xFDB1789Bu, 0xCF829C3Eu,
            0x2314C321u, 0x5546A784u, 0xC6AF96D0u, 0x1FEC494Cu,
            0x115AAC29u, 0x8B90A093u, 0x88E59B3Du, 0xFB36FFDEu,
        };
        constexpr const char* kWorldFxNames[] = {
            "Off",
            "Golden Hour", "Powdered Sugar", "Pinhole", "Neon Jungle",
            "Yesteryear", "Cataclysm", "Videotape", "Dark Mirror",
            "Migraine", "Dollhouse", "Bubblegum", "Fast Forward",
            "Fisheye", "Faded Glory", "Pixel Art", "Hellscape",
        };
        constexpr int kWorldFxCount = static_cast<int>(sizeof(kWorldFxHashes) / sizeof(kWorldFxHashes[0]));

        struct SpecialGunPreset { const char* label; int modeId; };
        constexpr SpecialGunPreset kSpecialGuns[] = {
            { "Off", 0 },
            { "Airstrike Gun (RPG Rain)", 10 },
            { "Car Slingshot Gun", 14 },
            { "Crimson Execution Gun", 19 },
            { "Custom Explosion Type Gun", 13 },
            { "Custom-VFX Blast Gun", 20 },
            { "Demolition Shatter & Scorch Gun", 18 },
            { "Disarm & Surrender Gun", 17 },
            { "Explosive Gun", 2 },
            { "Fire-Impact Gun (Molotov)", 7 },
            { "Force-Push Gun", 4 },
            { "Freeze-Target Gun", 6 },
            { "Ghost / Vanish Gun", 11 },
            { "Grappling Hook / Zip-Line Gun", 21 },
            { "Grenade Launcher Gun", 9 },
            { "Head-Pop Gun", 15 },
            { "Launch-Sky Gun", 5 },
            { "Lightning Strike Gun", 3 },
            { "Revive & Heal Gun", 12 },
            { "Rocket Cannon (RPG)", 8 },
            { "Teleport Gun", 1 },
            { "Tranq / Knockout Gun", 16 },
        };

        struct VfxBlastPreset { const char* label; Hash vfxHash; int explType; };
        constexpr VfxBlastPreset kVfxBlasts[] = {
            { "Barrel Fireball", 0xA52E7514u, 2 },
            { "Cash Burst", 0x9BA6BAC9u, 2 },
            { "Firework Burst", 0x52C2791Fu, 2 },
            { "Flashbang Pop", 0x09830D19u, 2 },
            { "RPG Airburst", 0xD5929C8Du, 2 },
            { "Water Geyser", 0x4F45B437u, 13 },
        };
        constexpr int kVfxBlastCount = static_cast<int>(sizeof(kVfxBlasts) / sizeof(kVfxBlasts[0]));

        constexpr const char* kPartnerOrderNames[] = {
            "Board My Vehicle", "Engage Hostiles", "Exit Vehicle", "Follow Me", "Hold Position", "Stand Down"
        };
        constexpr const char* kDefenseTierNames[] = {
            "Default (1.0x)", "Kevlar (0.5x)", "Juggernaut (0.15x)", "Glass Cannon (2.5x)"
        };
        constexpr const char* kCapsuleModeNames[] = {
            "Default", "Slim Squeeze (0.18m)", "Crowd Bulldozer (1.35m)"
        };
        constexpr const char* kElsStageNames[] = {
            "Off (0)", "Stage 1", "Stage 2", "Stage 3", "Stage 4", "Stage 5"
        };
        constexpr const char* kVehStuntNames[] = {
            "Burnout Launch", "Hard Brake", "Left J-Turn", "Reverse Spin", "Right J-Turn", "Swinging Swerve"
        };
        constexpr int kVehStuntActions[] = { 30, 27, 7, 28, 8, 25 };
        constexpr const char* kCamRigModeNames[] = {
            "Default", "360 Auto-Orbit", "Front Selfie Cam", "Top-Down Classic"
        };
        constexpr const char* kAvianModeNames[] = {
            "Off", "Circling Bird Halo", "Dive-Bomb Aimed Spot", "Scatter Birds"
        };
        constexpr const char* kCrowdWaveNames[] = {
            "Climb Wave", "Duck Wave", "Evasive Dive Wave", "Guard-Dog Bark Chorus", "Wander Calmly"
        };
        struct SpeechPreset { const char* label; const char* name; };
        constexpr SpeechPreset kSpeechLines[] = {
            { "Curse", "GENERIC_CURSE_HIGH" },
            { "Greet (Hi)", "GENERIC_HI" },
            { "Insult", "GENERIC_INSULT_HIGH" },
            { "Provoke", "PROVOKE_GENERIC" },
            { "Scream", "SCREAM_SHOCKED" },
            { "Thanks", "GENERIC_THANKS" },
        };
        constexpr int kSpeechLineCount = static_cast<int>(sizeof(kSpeechLines) / sizeof(kSpeechLines[0]));
        constexpr int kSpecialGunCount = static_cast<int>(sizeof(kSpecialGuns) / sizeof(kSpecialGuns[0]));

        constexpr const char* kVehLightColorNames[] = {
            "Off", "Rainbow Cycle", "Neon Cyan", "Vice Magenta", "Sunset Gold", "Crimson Red", "Toxic Lime", "Pure White"
        };
        constexpr const char* kTrafficLightNames[] = {
            "Default", "All Green", "All Red", "All Amber", "Disco Cycle"
        };
        constexpr const char* kStreetlightModeNames[] = {
            "Default", "Local Blackout", "Rainbow Neon", "Overdrive Glow"
        };
        constexpr const char* kTrafficChaosNames[] = {
            "Off", "Reckless Speeders", "All Cars Swerve", "Out-of-Control", "Pit-Crew Turbo", "Eject Drivers"
        };
        constexpr const char* kDriftGearNames[] = {
            "Auto (Stock)", "Lock 1st Gear", "Lock 2nd Gear", "Lock 3rd Gear", "Lock 4th Gear", "Lock 5th Gear", "Lock 6th Gear"
        };
        constexpr const char* kFpsPresetNames[] = {
            "Off", "Low Grass (FPS)", "Low Detail (Max FPS)", "Fullbright Clarity", "Night Vision Boost"
        };
        constexpr uint32_t kFpsPresetHashes[] = {
            0u, 0x652D0729u, 0x878ABDF9u, 0x44219129u, 0x8074D52Bu
        };
        struct MusicCuePreset { const char* label; uint32_t hash; };
        constexpr MusicCuePreset kMusicCues[] = {
            { "Activity Cue A",       0xC136BC63u },
            { "Activity Cue B",       0xD7851C2Fu },
            { "Ambient Event Cue A",  0xDECF8C2Eu },
            { "Ambient Event Cue B",  0x54A628A8u },
            { "Ambient Event Cue C",  0x68806E25u },
            { "Ambient Event Cue D",  0xD84A2E7Eu },
            { "Freeroam Score Cue",   0x06D3CEB6u },
            { "Mission Cue A",        0x964DEB90u },
            { "Mission Cue B",        0xA83B8F6Bu },
            { "Mission Cue C",        0xB067E4E3u },
            { "Story Controller Cue", 0x22678133u },
            { "World Score Cue 1",    0xCA0545F0u },
            { "World Score Cue 2",    0x6450D5A0u },
            { "World Score Cue 3",    0xBFD8293Au },
            { "World Score Cue 4",    0x22094C0Fu },
        };
        constexpr int kMusicCueCount = static_cast<int>(sizeof(kMusicCues) / sizeof(kMusicCues[0]));

        struct ScenarioPreset { const char* label; uint32_t hash; };
        constexpr ScenarioPreset kScenarios[] = {
            { "Arms Crossed",         0x03F4C5C7u },
            { "Cheer (Standing)",     0x739EC644u },
            { "Drink (Standing)",     0x68AA60CBu },
            { "Inspect (Standing)",   0xA1784D18u },
            { "Kneel & Inspect",      0x0E726ECFu },
            { "Kneel & Inspect Alt",  0x1A9338C9u },
            { "Lean + Phone",         0x21E44859u },
            { "Lean Casual",          0x3A3DEBC6u },
            { "Lean Counter + Text",  0xBCD362C5u },
            { "Lean Idle",            0x7DD88E09u },
            { "Lean on Bar",          0x22244739u },
            { "Lean on Counter",      0xE713B2CAu },
            { "Lean on Wall",         0xF0BC5E67u },
            { "Lean Side Idle",       0x26C08D85u },
            { "Phone Camera",         0xF7356024u },
            { "Sit + Phone",          0x14B8208Eu },
            { "Sit Exhausted",        0xF27A5834u },
            { "Sit on Ground",        0xA1D77BBFu },
            { "Sit Relaxed",          0x889397D6u },
            { "Smoke",                0x9C6DD335u },
            { "Smoke (Standing)",     0x53C5566Fu },
            { "Stand Generic",        0x219B88D6u },
            { "Stand Idle",           0xE6B77638u },
            { "Stand Neutral",        0xCE7F7450u },
            { "Stressed (Standing)",  0x151CCB19u },
            { "Use Phone",            0x0681068Au },
            { "Wait",                 0x27800188u },
            { "Wait (Standing)",      0xC6315488u },
        };
        constexpr int kScenarioCount = static_cast<int>(sizeof(kScenarios) / sizeof(kScenarios[0]));

        struct PainPreset { const char* label; int id; };
        constexpr PainPreset kPainVoices[] = {
            { "Bullet Hit", 3 },
            { "Burn / Fire", 5 },
            { "Cough", 9 },
            { "Death", 12 },
            { "Drown / Choke", 8 },
            { "Fall / Impact", 7 },
            { "Gasp", 10 },
            { "Melee Hit", 4 },
            { "Pain (High)", 2 },
            { "Pain (Low)", 0 },
            { "Pain (Medium)", 1 },
            { "Scream", 11 },
            { "Shock / Taser", 6 },
            { "Special", 13 },
        };
        constexpr int kPainCount = static_cast<int>(sizeof(kPainVoices) / sizeof(kPainVoices[0]));

        struct AnimPreset { const char* label; uint32_t dictHash; uint32_t clipHash; };
        constexpr uint32_t kClipBase = 0x44E21C90u;
        constexpr AnimPreset kAnims[] = {
            { "Dance: Drunk",               0xECC06FB9u, kClipBase },
            { "Dance: Hip Hop (Female)",    0x434DEDEEu, kClipBase },
            { "Dance: Hip Hop (Male)",      0x2CEBB2A8u, kClipBase },
            { "Dance: Hip Hop Chill",       0x2D1E34C3u, kClipBase },
            { "Dance: Hip Hop Cringe",      0x5F0CA9B2u, kClipBase },
            { "Dance: Latin (Female)",      0xC5AB6F52u, kClipBase },
            { "Dance: Latin (Male)",        0x3B963227u, kClipBase },
            { "Dance: Rock (Female)",       0x494AA8DFu, kClipBase },
            { "Dance: Rock (Male)",         0x5C8E85A1u, kClipBase },
            { "Dance: Techno (Female)",     0x8675E147u, kClipBase },
            { "Dance: Techno (Male)",       0xFEDE5FB8u, kClipBase },
            { "Dance: Techno Max (Female)", 0x9730739Cu, kClipBase },
            { "Dance: Techno Max (Male)",   0x5689ABC2u, kClipBase },
            { "Dance: Twerk",               0x2BAB5202u, kClipBase },
            { "Fun: Cheer (Female)",        0x101FE1C1u, kClipBase },
            { "Fun: Cheer (Male)",          0x87D32656u, kClipBase },
            { "Fun: Drunk Vomit",           0xEACD2B51u, kClipBase },
            { "Fun: Selfie",                0xC8C1F464u, kClipBase },
            { "Fun: Sunbathe",              0xFD645E54u, kClipBase },
            { "Gesture: Cower",             0x023C2361u, kClipBase },
            { "Workout: Meditate",          0x5DA5BFAFu, kClipBase },
            { "Workout: Push-ups",          0x02957F12u, kClipBase },
            { "Workout: Sit-ups",           0x4FD35842u, kClipBase },
            { "Workout: Yoga",              0xBA6BA533u, kClipBase },
        };
        constexpr int kAnimCount = static_cast<int>(sizeof(kAnims) / sizeof(kAnims[0]));

        struct FacePreset { const char* label; uint32_t clipHash; bool isOneShot; };
        constexpr uint32_t kFaceDictLuciaMood = 0xE9C742BDu;
        constexpr uint32_t kFaceDictJasonMood = 0x72A81D99u;
        constexpr uint32_t kFaceDictLuciaOne  = 0x95B11155u;
        constexpr uint32_t kFaceDictJasonOne  = 0xBA93031Au;
        constexpr FacePreset kFaces[] = {
            { "Mood: Aiming",        0x834CA961u, false },
            { "Mood: Angry",         0x17B74CFDu, false },
            { "Mood: Dancing",       0x61729DA0u, false },
            { "Mood: Drunk",         0xBB33DC85u, false },
            { "Mood: Happy",         0x94D9B795u, false },
            { "Mood: Injured",       0xA138CC3Eu, false },
            { "Mood: Sleeping",      0xCE11D378u, false },
            { "Mood: Smug",          0x320E8164u, false },
            { "Mood: Stressed",      0xF5B477B2u, false },
            { "Mood: Sulk",          0x52D0D3BFu, false },
            { "Mood: Talking",       0x687876D8u, false },
            { "Reaction: Coughing",  0x0D7AB534u, true  },
            { "Reaction: Effort",    0x53F25C16u, true  },
            { "Reaction: Pain",      0xA6BABF70u, true  },
            { "Reaction: Shocked",   0x25329695u, true  },
        };
        constexpr int kFaceCount = static_cast<int>(sizeof(kFaces) / sizeof(kFaces[0]));

        constexpr const char* kToggleKeyNames[] = {
            "Universal (Ins/F4/F8/Num*/RB+Left)",
            "Add F1", "Add F2", "Add F3", "Add F5", "Add F6", "Add F7", "Add F9", "Add F10"
        };
        constexpr uint32_t kToggleKeyVks[] = { 0, 0x70, 0x71, 0x72, 0x74, 0x75, 0x76, 0x78, 0x79 };
        constexpr int kToggleKeyCount = static_cast<int>(sizeof(kToggleKeyVks) / sizeof(kToggleKeyVks[0]));

        constexpr NodSprite kSprHeart     = { TXD::kTxdBlip, TXD::kBlipHeart,      NOD_ICON_HEART    };
        constexpr NodSprite kSprWaypoint  = { TXD::kTxdBlip, TXD::kBlipWaypoint,   NOD_ICON_WAYPOINT };
        constexpr NodSprite kSprGun       = { TXD::kTxdBlip, TXD::kBlipPistol,     NOD_ICON_GUN      };
        constexpr NodSprite kSprCar       = { TXD::kTxdBlip, TXD::kBlipCar,        NOD_ICON_CAR      };
        constexpr NodSprite kSprWorld     = { TXD::kTxdBlip, TXD::kBlipUmbrella,   NOD_ICON_WORLD    };
        constexpr NodSprite kSprWeather   = { TXD::kTxdBlip, TXD::kBlipClock,      NOD_ICON_WEATHER  };
        constexpr NodSprite kSprRadio     = { TXD::kTxdBlip, TXD::kBlipMusic,      NOD_ICON_RADIO    };
        constexpr NodSprite kSprSettings  = { TXD::kTxdBlip, TXD::kBlipToolbox,    NOD_ICON_SETTINGS };
        constexpr NodSprite kSprStar      = { TXD::kTxdBlip, TXD::kBlipWantedStar, NOD_ICON_STAR     };
        constexpr NodSprite kSprHouse     = { TXD::kTxdBlip, TXD::kBlipSafehouse,  NOD_ICON_HOUSE    };
        constexpr NodSprite kSprWrench    = { TXD::kTxdBlip, TXD::kBlipPayNSpray,  NOD_ICON_WRENCH   };
        constexpr NodSprite kSprBolt      = { TXD::kTxdBlip, TXD::kBlipWater,      NOD_ICON_BOLT     };

        constexpr ui::TabDef kTabs[] = {
            { "Player", kSprHeart },
            { "Movement", kSprBolt },
            { "Wanted", kSprStar },
            { "Actions", kSprHeart },
            { "Teleport", kSprWaypoint },
            { "Weapons", kSprGun },
            { "Vehicle", kSprCar },
            { "Driving", kSprBolt },
            { "World", kSprWorld },
            { "Chaos", kSprStar },
            { "Visuals", kSprWaypoint },
            { "Weather", kSprWeather },
            { "Radio", kSprRadio },
            { "Settings", kSprSettings },
        };
        constexpr int kTabCount = static_cast<int>(sizeof(kTabs) / sizeof(kTabs[0]));

        enum class Cmd : uint32_t
        {
            None = 0,
            HealPlayer,
            ResetStamina,
            TriggerSpecialAbility,
            ApplyBodyMuscle,
            ApplyBodyWeight,
            ApplyRelLevel,
            ApplyRelScore,
            ClearWanted,
            ApplyWanted,
            ClearHeatId,
            CancelPoliceAudio,
            CleanPlayer,
            ApplyWetness,
            ApplySweat,
            SuperHop,
            SuperDash,
            RocketLaunch,
            SkyDrop,
            DeployParachute,
            ReviveNearbyNpcs,
            RecruitBodyguard,
            RecruitAimedGuard,
            SummonBodyguards,
            SquadAttackAimed,
            SquadHoldPosition,
            SquadStandDown,
            SquadWarpToVeh,
            DismissBodyguards,
            PlayAnim,
            StopAnim,
            ApplyFace,
            ResetFace,
            StartScenario,
            PlayPainVoice,
            RagdollFlop,
            ClearTasks,
            TpWaypoint,
            TpForward,
            TpUp,
            TpNudgeUp,
            TpNudgeDown,
            TpNearestVeh,
            TpNearestNpc,
            TpNextToLastVeh,
            SummonLastVeh,
            TpSafehouse,
            TpLandmark,
            TpHotspot,
            TpInterior,
            TpShopWreck,
            TpKeypadCode,
            SavePos,
            LoadPos,
            StartFowReveal,
            ResetFowMap,
            RefillClip,
            RefillActiveWpn,
            RefillAllAmmo,
            GiveLoadout,
            DropHeldWeapon,
            EquipAttachment,
            DetachAttachment,
            ExplodeAhead,
            ExplosionRing,
            ExplosionBarrage,
            ExplodeNearbyVehs,
            LaunchNearbyVehs,
            LaunchNearbyNpcs,
            KillNearbyNpcs,
            PullNearestNpc,
            LaunchNearestNpc,
            ExplodeNearestNpc,
            FreezeNearestNpc,
            TakeHighQualityPhoto,
            ShockwaveBlast,
            RagdollWave,
            AttachAimedEntity,
            DetachAllEntities,
            ClearNearbyArea,
            ExtinguishFires,
            ClearDecals,
            StopAllFx,
            VehFix,
            VehFixTyres,
            VehWash,
            VehFactoryClean,
            VehStealthClean,
            VehApplyMod,
            VehInstallNitro,
            VehNextPreset,
            VehBulletproofWin,
            VehBlackoutTint,
            VehBoost,
            VehSuperDash,
            VehSkyLaunch,
            VehSpin360,
            VehBarrelRoll,
            VehUTurn180,
            VehFlipUpright,
            VehHop,
            VehStop,
            VehUnlock,
            VehEngineOn,
            VehEngineOff,
            VehCycleSeat,
            VehEnterSeat,
            VehToggleExtra,
            VehDoorsOpen,
            VehDoorsClose,
            VehDoorsPop,
            VehAlarmTrigger,
            VehBurstTyres,
            VehHeliBladesFull,
            VehToggleGear,
            VehWindowsDown,
            VehWindowsUp,
            VehSmashWindows,
            VehWarpLast,
            TrainLeaveStation,
            SetClockNow,
            ApplyTimePreset,
            ApplyDatePreset,
            HourForward,
            HourBack,
            ApplyWeather,
            NextWeather,
            ClearWeather,
            ForceLightning,
            DryRoadsNow,
            RadioTuneStation,
            RadioOn,
            RadioOff,
            RadioVehOn,
            RadioVehOff,
            RadioSkip,
            RadioFastFwd,
            RadioFreeze,
            RadioUnfreeze,
            MusicStop,
            ApplyBodyStrength,
            KnockOffProps,
            BailOutVehicle,
            EvadeActiveLaw,
            StripEnemiesAmmo,
            VehRoofLower,
            VehRoofRaise,
            VehDetachTrailer,
            VehRandomizeTraffic,
            BoatResetBuoyancy,
            TrainWhistle,
            WorldEmpPulse,
            WorldResetLoot,
            WorldShatterProps,
            WorldRepairProps,
            WorldSkyDropCrowd,
            WorldTriggerCarAlarms,
            WorldFillPeds,
            WorldFillTraffic,
            WorldDeleteTrains,
            RandomWeather,
            RadioBroadcastAll,
            RadioMuteTraffic,
            RadioRestartTrack,
            RadioRewind30s,
            RadioUnlockAll,
            RadioSilenceNpcs,
            HeliRappelNow,
            VehDeepRepair,
            VehResetWheels,
            VehStripGlass,
            WorldCowerWave,
            WorldSleepWave,
            WorldEjectRiders,
            WorldRoadRageSquad,
            WorldCitizensArrest,
            WorldCrowdHopWave,
            WorldWildlifeCharge,
            WorldUnanchorProps,
            WorldKillSpinner,
            WorldUnlockMinimap,
            WorldKillCamAimed,
            BlendWeatherSlow,
            RadioSkipDialogue,
            RadioPlayMusicCue,
            PartnerBring,
            PartnerTeleportTo,
            PartnerHealClean,
            PartnerArmAll,
            PartnerIssueOrder,
            ArmourRefillNow,
            ArmourShatterEnemies,
            SpecialAbilityFill,
            SpecialAbilityReset,
            RetrieveDroppedHat,
            DropAmbientProp,
            SetGpsToPreset,
            ClearGpsWaypoint,
            SnapRoadsideCurb,
            PauseMapFocusPreset,
            PauseMapResetFocus,
            MassDisarmHostiles,
            VehInstantRescue,
            VehUnlockCopRadio,
            VehCargobobRopeToggle,
            VehCargobobDropCargo,
            VehTowHookNearest,
            VehTowReleaseAll,
            VehTriggerStunt,
            VehDetonateAimed,
            WorldCalmPanic,
            WorldSonicGlassShatter,
            WorldEraseAimedObstacle,
            WorldRestoreObstacles,
            WorldMassHandcuff,
            WorldMassUncuff,
            WorldIntimidateWave,
            WorldTrafficFireDrill,
            WorldTriggerCrowdWave,
            AudioScannerPlayer,
            AudioScannerVehicle,
            AudioScannerCoord,
            AudioScannerChirp,
            AudioPlaySpeech,
            AudioStopSpeech,
            HudCloseUiApps,
            HudClearObjective,
            HudReplayObjective,
            HudDismissLoading,
            ReloadPlugins,
            UnloadRuntime,
        };

        struct State
        {
            bool  godMode        = false;
            bool  autoHeal       = false;
            bool  damageProofs   = false;
            bool  infStamina     = false;
            float stamRechMult   = 1.0f;
            bool  infBreath      = false;
            bool  noRagdoll      = false;
            bool  noCritHits     = false;
            bool  elementImmune  = false;
            bool  antiGrab       = false;
            bool  blastImmunity  = false;
            bool  mutePainAudio  = false;
            bool  noSeatShuffle  = false;
            bool  blockPhone     = false;
            bool  playerInvis    = false;
            bool  playerGhost    = false;
            bool  playerNoCol    = false;
            bool  everyoneIgnore = false;
            bool  silentSteps    = false;
            float regenMult      = 1.0f;
            float playerTimeScale = 1.0f;
            int   bodyMuscle     = 40;
            int   bodyWeight     = 40;
            int   relLevel       = 4;
            int   relScore       = 100;
            bool  walkOnWater    = false;
            bool  superRun       = false;
            float superRunSpeed  = 16.0f;
            float superJumpMult  = 1.0f;
            bool  superPunch     = false;
            bool  explosiveMelee = false;
            bool  meleeAutoBlock = false;
            bool  ragdollCtrl    = false;
            bool  playerLight    = false;
            float swimBoost      = 1.0f;
            float wetnessHeight  = 0.0f;
            float sweatLevel     = 0.0f;
            bool  drunkWalk      = false;
            bool  injuredWalk    = false;
            bool  actionStance   = false;
            int   animIdx        = 0;
            bool  animLoop       = true;
            int   faceIdx        = 0;
            int   scenarioIdx    = 0;
            int   painIdx        = 0;
            int   bgFormation    = 0;
            int   bgLoadoutIdx   = 0;
            bool  bgGodMode      = false;
            bool  neverWanted    = false;
            bool  antiArrest     = false;
            bool  policeOff      = false;
            bool  noReports      = false;
            int   wantedLevel    = 0;
            int   maxWantedCap   = 6;
            float wantedDiff     = -1.0f;
            bool  friendlyGangs  = false;
            int   factionIdx     = 0;
            bool  gangWars       = false;
            bool  stormtrooperAi = false;

            float tpForwardDist = 35.0f;
            int   safehouseIdx  = 0;
            int   landmarkIdx   = 0;
            int   hotspotIdx    = 0;
            int   interiorIdx   = 0;
            int   shopWreckIdx  = 0;
            int   keypadIdx     = 0;
            bool  showKeypadHud = false;
            bool  freezePlayer  = false;
            bool  zeroGravity   = false;
            bool  noclip        = false;
            float noclipSpeed   = 20.0f;
            int   saveSlotIdx   = 0;
            bool  hasSavedPos[5] = {};
            Vec3  savedPos[5]{};

            bool  noReload       = false;
            bool  rapidFire      = false;
            bool  hideWeapon     = false;
            int   loadoutIdx     = 0;
            int   attachIdx      = 0;
            int   specialGunMode = 0;
            int   explTypeIdx    = 0;
            bool  gravityGun     = false;
            bool  adsBulletTime  = false;
            bool  aimAssist      = false;
            int   aimZone        = 0;
            int   aimPriority    = 0;
            bool  aimIgnoreAllies = true;
            bool  aimVisCheck    = true;
            int   targetModeIdx  = 0;
            float aimFovDeg      = 10.0f;
            float aimSmooth      = 0.25f;
            float aimMaxDist     = 85.0f;
            bool  showFovCircle  = false;
            bool  showCrosshair  = false;

            int   espDrawMode    = 0;
            int   espThemeIdx    = 0;
            bool  espPeds        = false;
            bool  espVehicles    = false;
            bool  espItems       = false;
            bool  espRareAnimals = false;
            bool  espSnaplines   = false;
            bool  espShowNames   = true;
            bool  espNamedLootOnly = true;
            bool  espNativeGlow  = false;
            float chamsHaloSize  = 0.20f;
            float espMaxDist     = 140.0f;
            float espSyncTrim    = 0.0f;

            bool  vehGod         = false;
            bool  vehBulletTyres = false;
            bool  vehInfFuel     = false;
            bool  vehNoFires     = false;
            bool  vehNoExplode   = false;
            bool  vehAutoHotwire = false;
            bool  vehAutoFix     = false;
            bool  vehAutoFlip    = false;
            bool  vehDriveWater  = false;
            bool  vehHydraulics  = false;
            bool  vehAutopilot   = false;
            bool  vehCruise      = false;
            bool  vehVelCruise   = false;
            float vehVelKmh      = 90.0f;
            bool  vehHornBoost   = false;
            float vehHornSpd     = 65.0f;
            bool  vehRockets     = false;
            float vehAutoSpeed   = 28.0f;
            float vehSpeedLimit  = 0.0f;
            bool  vehSeatbelt    = false;
            bool  vehNoGrav      = false;
            bool  vehInvis       = false;
            bool  vehGhost       = false;
            bool  vehBurnout     = false;
            bool  vehHandbrake   = false;
            bool  vehAntiLockon  = false;
            bool  vehNoDegrade   = false;
            bool  vehKeepEngOn   = false;
            bool  vehSirenNoDrv  = false;
            bool  vehNoStallSnd  = false;
            bool  boatAnchor     = false;
            bool  vehSiren       = false;
            bool  vehMuteSiren   = false;
            bool  vehHazards     = false;
            bool  vehIntLight    = false;
            int   vehLightMode   = 0;
            int   vehModIdx      = 0;
            int   vehSeatIdx     = 0;
            int   vehExtraIdx    = 1;
            bool  vehExtraDisable = false;
            bool  boatNoSink     = false;
            bool  hoodView       = false;
            float vehPowerMult   = 1.0f;
            float vehTopSpeedPct = 0.0f;
            float vehBoostSpd    = 45.0f;
            float vehGrip        = -1.0f;
            float vehDirt        = -0.1f;
            float vehMud         = -0.1f;
            float trainSpeed     = -5.0f;
            bool  trainStops     = true;
            bool  trainDestruct  = true;

            float timeScale     = 1.0f;
            int   gravityMode   = 0;
            float aiMeleeMult   = 1.0f;
            float pedDensity    = 1.0f;
            float vehDensity    = 1.0f;
            bool  randomCops    = true;
            bool  randomTrains  = true;
            bool  randomBoats   = true;
            bool  farBlackout   = false;
            bool  calmCity      = false;
            bool  allPedsFlee   = false;
            bool  tornadoVortex = false;
            bool  repelField    = false;
            bool  meteorShower  = false;
            bool  iceCorpses    = false;
            bool  npcRiot       = false;
            bool  worldZeroG    = false;
            bool  worldFreeze   = false;
            bool  npcDance      = false;
            bool  nightVision   = false;
            bool  focusFx       = false;
            int   filterIdx     = 0;
            float filterStr     = 1.0f;
            bool  smoothFilters = true;
            int   worldFxIdx    = 0;
            int   camShakeIdx   = 0;
            bool  firstPerson   = false;
            int   followCamDist = 0;
            bool  noCamShake    = false;

            int   clockHour     = 12;
            int   clockMin      = 0;
            int   timePresetIdx = 2;
            int   datePresetIdx = 1;
            int   clockSpeedIdx = 2;
            bool  freezeClock   = false;
            bool  syncSysClock  = false;
            int   weatherIdx    = 19;
            bool  weatherLock   = false;
            float windSpeed     = -1.0f;
            float rainOverride  = -0.1f;
            float roadWetness   = -0.1f;
            float puddleLevel   = -0.1f;
            bool  calmWaterZone = false;
            float seaLevel      = 0.0f;
            int   oceanBeaufort = -1;
            float waveCalm      = 1.0f;

            bool  mobileRadio   = false;
            int   stationIdx    = 0;

            bool  lockControls     = true;
            bool  showMiniHud      = false;
            bool  liveGameSprite   = false;
            int   toggleKeyIdx     = 0;
            float uiScale          = 1.0f;
            float menuPosX         = 50.0f;
            float menuPosY         = 50.0f;

            int   pedHeightCm      = 0;
            int   maxHealthBonus   = 0;
            float pedMoveRate      = 1.0f;
            float aiDmgTakenMult   = 1.0f;
            bool  infTrailVision   = false;
            bool  autoParachute    = false;
            float pedEmissive      = -1.0f;
            bool  noWeaponDecals   = false;
            bool  hostileKillAura  = false;
            bool  cashPinata       = false;
            bool  disableLawResp   = false;
            int   bodyStrength     = 40;

            bool  infAmmoAll       = false;
            float wpnDmgMult       = 1.0f;
            float accFloorMult     = 1.0f;
            bool  blanksAura       = false;
            bool  trophySystem     = false;

            float vehWet           = -0.1f;
            float vehWear          = -0.1f;
            float vehLightGlow     = 1.0f;
            int   vehLightColor    = 0;
            bool  vehLowered       = false;
            bool  vehWheelie       = false;
            bool  vehGhostSiren    = false;
            bool  vehRamSmash      = false;
            bool  vehSlipstream    = false;
            bool  vehSuperBrake    = false;
            bool  vehPlowAura      = false;
            bool  vehNoBreakDoors  = false;
            float boatStability    = -1.0f;
            bool  boatLandProbeOff = false;

            int   trafficLightMode = 0;
            int   streetlightMode  = 0;
            int   trafficChaosMode = 0;
            bool  vehicleMagnet    = false;
            bool  pedGravityOrbit  = false;
            bool  pacifyHandsUp    = false;
            bool  drunkCity        = false;
            bool  smartLootMagnet  = false;

            bool  zeusStormAura    = false;

            bool  mutePoliceScanner = false;
            float vehRadioGain      = 1.0f;
            int   musicCueIdx       = 0;

            bool  bulletproofInVeh  = false;
            bool  ironJaw           = false;
            bool  skydiveBail       = false;
            bool  infSpecialAbility = false;
            bool  interiorSprint    = false;
            bool  autoSprint        = false;
            bool  silentKills       = false;
            bool  offDutyCops       = false;
            bool  noEnemyMelee      = false;
            bool  bowlingBall       = false;
            bool  politeCarjack     = false;
            bool  oneTapHeadshots   = false;
            bool  headshotLockon    = false;
            bool  throughCoverLock  = false;
            bool  weaponFlashlight  = false;
            bool  returnToSender    = false;
            int   vehTintColor      = 0;
            bool  ghostTraffic      = false;
            bool  flamingTires      = false;
            bool  vehDriftMode      = false;
            int   vehDriftGear      = 0;
            bool  vehBrakeLock      = false;
            bool  heliFlightAssist  = true;
            bool  boatAnchorDrive   = false;
            bool  vehAntiClimb      = false;
            bool  vehDanceDoors     = false;
            bool  ghostHighway      = false;
            bool  quicksandTraffic  = false;
            bool  foliageClearer    = false;
            bool  trafficLodBoost   = false;
            int   fpsBoostPreset    = 0;
            bool  muteNearbyPeds    = false;

            bool  partnerGod        = false;
            bool  partnerInfAmmo    = false;
            bool  partnerOverdrive  = false;
            int   partnerOrderIdx   = 3;

            bool  infBodyArmour     = false;
            int   defenseTier       = 0;
            bool  upperBodyOnly     = false;
            bool  infWaterTime      = false;
            bool  noDownedWrithing  = false;
            bool  antiGrapple       = false;
            bool  antiCarjack       = false;
            bool  qteTurboMash      = false;
            bool  autoUnlockVeh     = false;
            bool  silentBreakIn     = false;

            bool  autoWalk          = false;
            int   capsuleMode       = 0;
            bool  stiffNoIk         = false;
            bool  spotlessShield    = false;
            bool  keepEngOnExitPcf  = false;
            bool  wildlifeTruce     = false;
            bool  agileVehBail      = false;
            bool  ignoreAutoDoors   = false;
            bool  noPadShake        = false;

            bool  smartNoclipSnap   = false;
            bool  lockInteriorRoom  = false;
            bool  pauseMapZoomLock  = false;

            int   vfxBlastIdx       = 0;
            float bulletVfxScale    = 1.0f;
            bool  apEngineBuster    = false;
            bool  enemiesDropWpns   = false;
            bool  fireSanctuary     = false;

            bool  vehUnderglow      = false;
            int   vehUnderglowCol   = 2;
            float vehAirDragMult    = 1.0f;
            int   vehElsStage       = 0;
            bool  vehTaxiSign       = false;
            bool  vehForceHd        = false;
            bool  vehShockBumper    = false;
            bool  vehUntargetable   = false;
            bool  vehAutoCopRadio   = false;
            float vehVtolNozzle     = -0.1f;
            float vehForkHeight     = -0.1f;
            bool  boatForceAnchor   = false;
            float vehTowArmHeight   = -0.1f;
            int   vehStuntIdx       = 0;

            int   camRigMode        = 0;
            int   hardCamDist       = 0;
            bool  autoClearGrade    = false;
            bool  hunterTrails      = false;
            bool  navmeshBubble     = false;
            bool  tameWildlife      = false;
            int   avianMode         = 0;
            bool  piedPiperCrowd    = false;
            bool  stareDownAura     = false;
            int   crowdWaveIdx      = 0;
            bool  policeSanctuary   = false;
            bool  publicEnemyNo1    = false;
            bool  buoyantRagdolls   = false;
            bool  noPedCarDodge     = false;
            bool  bgConvoyEscort    = false;
            bool  bgAggroDecoy      = false;
            float parkedVehDensity  = 1.0f;
            float trafficVehDensity = 1.0f;
            float scenarioPedDens   = 1.0f;

            int   speechLineIdx     = 1;
            bool  persistCarConv    = false;
            bool  muteScriptSpeech  = false;
            bool  vehHornEnabled    = true;

            bool  showTacticalRadar = false;
            bool  showTopCompass    = false;
            bool  showAimInspector  = false;
            bool  autoMatchUnits    = true;
            bool  minimapZoomOver   = false;
            bool  hideAltimeter     = false;
            bool  hideInfoCards     = false;
            bool  movieSubtitles    = true;
            bool  autoClearSpinner  = false;
        };

        struct Applied
        {
            bool  godMode        = false;
            bool  damageProofs   = false;
            bool  infStamina     = false;
            float stamRechMult   = 1.0f;
            bool  noRagdoll      = false;
            bool  noCritHits     = false;
            bool  elementImmune  = false;
            bool  antiGrab       = false;
            bool  blastImmunity  = false;
            bool  mutePainAudio  = false;
            bool  noSeatShuffle  = false;
            bool  playerInvis    = false;
            bool  playerGhost    = false;
            bool  playerNoCol    = false;
            bool  everyoneIgnore = false;
            bool  silentSteps    = false;
            float regenMult      = 1.0f;
            float playerTimeScale = 1.0f;
            bool  explosiveMelee = false;
            bool  ragdollCtrl    = false;
            bool  drunkWalk      = false;
            bool  injuredWalk    = false;
            bool  actionStance   = false;
            bool  hideWeapon     = false;
            bool  neverWanted    = false;
            int   maxWantedCap   = 6;
            bool  policeOff      = false;
            bool  noReports      = false;
            float wantedDiff     = -1.0f;
            bool  friendlyGangs  = false;
            int   factionIdx     = 0;
            bool  gangWars       = false;
            bool  stormtrooperAi = false;
            bool  freezePlayer   = false;
            bool  zeroGravity    = false;
            bool  noclip         = false;
            bool  gravityGun     = false;
            bool  adsBulletTime  = false;
            bool  bulletActive   = false;
            int   targetModeIdx  = 0;
            bool  vehGod         = false;
            bool  vehBulletTyres = false;
            bool  vehNoFires     = false;
            bool  vehNoExplode   = false;
            bool  vehAutopilot   = false;
            bool  vehCruise      = false;
            bool  vehSeatbelt    = false;
            bool  vehNoGrav      = false;
            bool  vehInvis       = false;
            bool  vehGhost       = false;
            bool  vehBurnout     = false;
            bool  vehHandbrake   = false;
            bool  vehAntiLockon  = false;
            bool  vehNoDegrade   = false;
            bool  vehKeepEngOn   = false;
            bool  vehSirenNoDrv  = false;
            bool  vehNoStallSnd  = false;
            bool  boatAnchor     = false;
            bool  vehSiren       = false;
            bool  vehMuteSiren   = false;
            bool  vehHazards     = false;
            bool  vehIntLight    = false;
            int   vehLightMode   = 0;
            bool  boatNoSink     = false;
            bool  hoodView       = false;
            bool  trainStops     = true;
            bool  trainDestruct  = true;
            bool  nightVision    = false;
            bool  focusFx        = false;
            int   filterIdx      = 0;
            float filterStr      = 1.0f;
            int   worldFxIdx     = 0;
            int   camShakeIdx    = 0;
            bool  espNativeGlow  = false;
            float chamsHaloSize  = 0.20f;
            bool  firstPerson    = false;
            bool  randomCops     = true;
            bool  randomTrains   = true;
            bool  randomBoats    = true;
            bool  farBlackout    = false;
            bool  npcRiot        = false;
            bool  worldZeroG     = false;
            bool  worldFreeze    = false;
            bool  npcDance       = false;
            bool  freezeClock    = false;
            int   clockSpeedIdx  = 2;
            bool  weatherLock    = false;
            bool  calmWaterZone  = false;
            bool  mobileRadio    = false;
            float timeScale      = 1.0f;
            float aiMeleeMult    = 1.0f;
            int   gravityMode    = 0;
            int   followCamDist  = 0;
            int   oceanBeaufort  = -1;
            float vehPowerMult   = 1.0f;
            float vehTopSpeedPct = 0.0f;
            float vehGrip        = -1.0f;
            float vehDirt        = -0.1f;
            float vehMud         = -0.1f;
            float windSpeed      = -1.0f;
            float rainOverride   = -0.1f;
            float roadWetness    = -0.1f;
            float puddleLevel    = -0.1f;
            float seaLevel       = 0.0f;
            float waveCalm       = 1.0f;
            bool  densityCapBoost = false;
            int   pedHeightCm      = 0;
            int   maxHealthBonus   = 0;
            float pedMoveRate      = 1.0f;
            float aiDmgTakenMult   = 1.0f;
            bool  infTrailVision   = false;
            float pedEmissive      = -1.0f;
            bool  noWeaponDecals   = false;
            bool  disableLawResp   = false;
            bool  noReload         = false;
            bool  infAmmoAll       = false;
            float wpnDmgMult       = 1.0f;
            Hash  wpnDmgHash       = 0;
            float accFloorMult     = 1.0f;
            bool  blanksAura       = false;
            float vehWet           = -0.1f;
            float vehWear          = -0.1f;
            float vehLightGlow     = 1.0f;
            int   vehLightColor    = 0;
            bool  vehLowered       = false;
            bool  vehWheelie       = false;
            bool  vehGhostSiren    = false;
            bool  vehRamSmash      = false;
            bool  vehSlipstream    = false;
            bool  vehNoBreakDoors  = false;
            float boatStability    = -1.0f;
            bool  boatLandProbeOff = false;
            int   trafficLightMode = 0;
            int   streetlightMode  = 0;
            int   trafficChaosMode = 0;
            bool  vehicleMagnet    = false;
            bool  pedGravityOrbit  = false;
            bool  drunkCity        = false;
            bool  mutePoliceScanner = false;
            float vehRadioGain      = 1.0f;
            bool  vehIsTrain        = false;
            bool  bulletproofInVeh  = false;
            bool  ironJaw           = false;
            bool  skydiveBail       = false;
            bool  interiorSprint    = false;
            bool  autoSprint        = false;
            bool  silentKills       = false;
            bool  offDutyCops       = false;
            bool  noEnemyMelee      = false;
            bool  bowlingBall       = false;
            bool  politeCarjack     = false;
            bool  oneTapHeadshots   = false;
            bool  headshotLockon    = false;
            bool  throughCoverLock  = false;
            int   vehTintColor      = 0;
            bool  flamingTires      = false;
            bool  vehDriftMode      = false;
            int   vehDriftGear      = 0;
            bool  vehBrakeLock      = false;
            bool  heliFlightAssist  = true;
            bool  boatAnchorDrive   = false;
            bool  vehAntiClimb      = false;
            bool  ghostHighway      = false;
            bool  quicksandTraffic  = false;
            bool  foliageClearer    = false;
            bool  trafficLodBoost   = false;
            int   fpsBoostPreset    = 0;
            bool  muteNearbyPeds    = false;
            bool  infBreath         = false;
            bool  vehDanceDoors     = false;
            bool  partnerGod        = false;
            bool  partnerInfAmmo    = false;
            bool  partnerOverdrive  = false;
            int   defenseTier       = 0;
            bool  upperBodyOnly     = false;
            bool  infWaterTime      = false;
            bool  noDownedWrithing  = false;
            bool  autoWalk          = false;
            int   capsuleMode       = 0;
            bool  stiffNoIk         = false;
            bool  spotlessShield    = false;
            bool  keepEngOnExitPcf  = false;
            bool  wildlifeTruce     = false;
            bool  agileVehBail      = false;
            bool  ignoreAutoDoors   = false;
            bool  lockInteriorRoom  = false;
            bool  pauseMapZoomLock  = false;
            float bulletVfxScale    = 1.0f;
            float vehAirDragMult    = 1.0f;
            int   vehElsStage       = 0;
            bool  vehTaxiSign       = false;
            bool  vehForceHd        = false;
            bool  vehUntargetable   = false;
            bool  vehAutoCopRadio   = false;
            bool  boatForceAnchor   = false;
            int   hardCamDist       = 0;
            bool  navmeshBubble     = false;
            bool  policeSanctuary   = false;
            bool  publicEnemyNo1    = false;
            bool  buoyantRagdolls   = false;
            bool  noPedCarDodge     = false;
            bool  bgAggroDecoy      = false;
            bool  muteScriptSpeech  = false;
            bool  persistCarConv    = false;
            bool  vehHornEnabled    = true;
            bool  minimapZoomOver   = false;
            bool  hideAltimeter     = false;
            bool  hideInfoCards     = false;
            bool  movieSubtitles    = true;
            bool  bgGodMode         = false;
            int   bgFormIdx         = -1;
            int   camRigMode        = 0;
            Ped     lastPed{};
            Vehicle lastVeh{};
        };

        struct LiveStation
        {
            uint32_t hash = 0;
            char     label[48] = {};
        };

        struct Telemetry
        {
            Vec3     pos{};
            float    heading       = 0.0f;
            float    speed         = 0.0f;
            int      hp            = 0;
            int      maxHp         = 200;
            float    armour        = 0.0f;
            float    stamina       = 0.0f;
            float    maxStamina    = 100.0f;
            int64_t  pocketCash    = -1;
            int      wanted        = 0;
            int      wantedScore   = 0;
            bool     witnesses     = false;
            float    lastSeenLaw   = 0.0f;
            bool     gpsFound      = false;
            int      gpsLen        = 0;
            int      hour          = 0;
            int      minute        = 0;
            float    fps           = 0.0f;
            bool     inVeh         = false;
            float    vehEngHp      = 1.0f;
            float    vehBodyHp     = 1.0f;
            bool     vehEngOn      = false;
            int      vehPass       = 0;
            int      vehMaxPass    = 0;
            bool     radioActive   = false;
            uint32_t radioStation  = 0;
            uint32_t radioTrack    = 0;
            float    radioElapsed  = 0.0f;
            float    radioDuration = 0.0f;
            bool     musicPlaying  = false;
            bool     useMetric     = true;
            bool     use24h        = true;
            float    windSpeed     = 0.0f;
            float    rainLevel     = 0.0f;
            float    cityDensity   = 0.0f;
            int      streamReqs    = 0;
            int      poolPeds      = 0;
            int      poolVehs      = 0;
            int      poolObjs      = 0;
            bool     onRoad        = false;
            int      interiorId    = 0;
            uint32_t roomKey       = 0;
            bool     aimValid      = false;
            uint64_t aimModel      = 0;
            int      aimType       = 0;
            int      aimHp         = 0;
            int      aimMaxHp      = 0;
            float    aimSpeed      = 0.0f;
            float    aimDist       = 0.0f;
            bool     valid         = false;
        };

        struct EspMarker
        {
            Entity      ent{};
            Vec3        pos{};
            float       dist   = 0.0f;
            float       speed  = 0.0f;
            float       armour = 0.0f;
            bool        locked = false;
            uint8_t     kind   = 0;
            const char* tag    = nullptr;
        };

        struct EspNameCacheEntry
        {
            uint64_t    lo      = 0;
            uint64_t    hi      = 0;
            uint32_t    tick    = 0;
            uint8_t     kind    = 0;
            uint8_t     used    = 0;
            uint8_t     isHuman = 0;
            const char* name    = nullptr;
        };
        constexpr uint32_t kEspNameCacheMask  = 1023u;
        constexpr uint32_t kItemNameCacheMask = 511u;
        constexpr int      kEspRingSize       = 8;
        EspNameCacheEntry  g_espNameCache[1024]{};
        EspNameCacheEntry  g_itemNameCache[512]{};
        std::atomic<uint32_t> g_hudGen{ 0 };
        uint32_t           g_hudRenderGen = 0;
        bool               g_hudHasData   = false;
        uint32_t           g_lastEspFrameTag = 0;
        int                g_lastKeypadIdx = -1;
        bool               g_lastEspShowNames = true;

        struct HudSnapshot
        {
            uint32_t frameTag = 0;
            double   timeSec  = 0.0;
            float    aspect   = 1.7777778f;
            bool  camValid = false;
            bool  vpValid  = false;
            float vpMat[16]{};
            Vec3  camPos{};
            Vec3  camFwd{ 0.0f, 1.0f, 0.0f };
            Vec3  camRight{ 1.0f, 0.0f, 0.0f };
            Vec3  camUp{ 0.0f, 0.0f, 1.0f };
            float tanHalfX = 0.8f;
            float tanHalfY = 0.45f;
            bool        hasNearKeypad = false;
            const char* nearKeypadLabel = nullptr;
            const char* nearKeypadCode  = nullptr;
            Vec3        nearKeypadPos{};
            float       nearKeypadDist = 0.0f;
            std::vector<EspMarker> peds;
            std::vector<EspMarker> vehs;
            std::vector<EspMarker> items;
            std::vector<EspMarker> animals;
            bool  grappleActive = false;
            Vec3  grappleAnchor{};
            Vec3  grappleOrigin{};
        };

        double NowQpcSec() noexcept
        {
            return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
        }

        struct CachedEspEnt
        {
            Entity      ent{};
            Vec3        pos{};
            float       dist = 0.0f;
            float       speed = 0.0f;
            float       armour = 0.0f;
            uint8_t     kind = 0;
            const char* tag = nullptr;
        };

        struct FramePools
        {
            ShviGuid peds[256]{};
            ShviGuid vehs[192]{};
            ShviGuid objs[256]{};
            int32_t  pedCount = 0;
            int32_t  vehCount = 0;
            int32_t  objCount = 0;
            bool     hasPeds  = false;
            bool     hasVehs  = false;
            bool     hasObjs  = false;

            void Reset() noexcept
            {
                pedCount = vehCount = objCount = 0;
                hasPeds = hasVehs = hasObjs = false;
            }
            int32_t GetPeds(const ShviGuid*& out) noexcept
            {
                if (!hasPeds)
                {
                    pedCount = shviIsWorldPoolReady() ? worldGetAllPeds(peds, 256) : 0;
                    hasPeds  = true;
                }
                out = peds;
                return pedCount;
            }
            int32_t GetVehs(const ShviGuid*& out) noexcept
            {
                if (!hasVehs)
                {
                    vehCount = shviIsWorldPoolReady() ? worldGetAllVehicles(vehs, 192) : 0;
                    hasVehs  = true;
                }
                out = vehs;
                return vehCount;
            }
            int32_t GetObjs(const ShviGuid*& out) noexcept
            {
                if (!hasObjs)
                {
                    objCount = shviIsWorldPoolReady() ? worldGetAllObjects(objs, 256) : 0;
                    hasObjs  = true;
                }
                out = objs;
                return objCount;
            }
        };

        const NodHostBridge* g_bridge = nullptr;
        ui::Context          g_ui{};
        std::mutex           g_stateMutex;
        std::mutex           g_hudMutex;
        State                g_state{};
        Applied              g_applied{};
        Telemetry            g_tele{};
        HudSnapshot          g_hud{};
        HudSnapshot          g_espSnap{};
        HudSnapshot          g_hudRender{};
        HudSnapshot          g_hudRing[kEspRingSize]{};
        HudSnapshot          g_hudRingRender[kEspRingSize]{};
        int                  g_hudRingHead = -1;
        int                  g_hudRingCount = 0;
        int                  g_hudRingRenderHead = -1;
        int                  g_hudRingRenderCount = 0;
        std::vector<CachedEspEnt> g_cachedEspPeds;
        std::vector<CachedEspEnt> g_cachedEspAnimals;
        std::vector<CachedEspEnt> g_cachedEspVehs;
        std::vector<EspMarker> g_cachedItems;
        uint32_t             g_pendingMusicHash = 0;
        const char*          g_pendingMusicLabel = nullptr;
        int                  g_pendingMusicTicks = 0;
        Vec3                 g_cachedKeypadPos{};
        bool                 g_hasCachedKeypadProp = false;
        std::vector<Entity>  g_glowMarked;
        std::vector<Entity>  g_newGlowScratch;
        std::atomic<float>   g_lastTickMs{ 0.0f };
        uint32_t             g_espTick = 0;
        uint32_t             g_teleTick = 0;
        Telemetry            g_teleSlow{};
        Entity               g_noclipMover{};
        Entity               g_freezeMover{};
        int                  g_noclipDebounce = 0;
        bool                 g_wasMenuOpen = false;
        std::vector<Ped>     g_bodyguards;
        std::vector<Entity>  g_attachedEnts;
        std::vector<Ped>     g_riotPeds;
        std::vector<Ped>     g_friendlyGangPeds;
        std::vector<Ped>     g_gangWarPeds;
        std::vector<Ped>     g_stormPeds;
        std::vector<Entity>  g_zeroGEnts;
        std::vector<Entity>  g_frozenEnts;
        std::vector<Ped>     g_dancePeds;
        std::vector<Ped>     g_blanksPeds;
        std::vector<Ped>     g_drunkPeds;
        std::vector<Ped>     g_orbitPeds;
        std::vector<Vehicle> g_orbitVehs;
        std::vector<Entity>  g_modLights;
        std::vector<Entity>  g_modTrafficLights;
        std::vector<Entity>  g_cachedLootHandles;
        std::vector<Vehicle> g_swerveVehs;
        std::vector<Vehicle> g_quicksandVehs;
        std::vector<Vehicle> g_lodVehs;
        std::vector<Ped>     g_w11Peds;
        FramePools           g_framePools{};
        std::atomic<bool>    g_clearAutopilotReq{ false };
        std::atomic<bool>    g_clearCruiseReq{ false };
        std::atomic<bool>    g_clearWeatherLockReq{ false };
        std::vector<Hash>    g_frozenStations;
        Ped                  g_mobilePed{};
        int                  g_stationsScanTicks = 0;
        struct HiddenObstacle { Vec3 pos; float radius; uint64_t model; };
        std::vector<HiddenObstacle> g_hiddenObstacles;
        bool                 g_controlsWereLocked = false;
        int                  g_navBlockId = -1;
        Vec3                 g_navBlockPos{};
        int                  g_sancVol = 0;
        int                  g_sancBlock = -1;
        Vec3                 g_sancPos{};
        int                  g_lockedInteriorId = 0;
        uint32_t             g_lockedRoomKey = 0;
        Ped                  g_lastPartner{};
        bool                 g_grappleActive = false;
        Vec3                 g_grappleAnchor{};
        Entity               g_grappleEnt{};
        Vec3                 g_grappleLocalOff{};
        int                  g_grappleTicks = 0;
        bool                 g_cargobobRopeOut = false;
        float                g_camOrbitDeg = 0.0f;
        uint32_t             g_w12Tick = 0;
        std::vector<Ped>     g_w12ScriptMutedPeds;
        std::vector<Ped>     g_w12PcfPeds;
        int                  g_vegHandle = -1;
        Vec3                 g_vegLastPos{};
        bool                 g_petrolActive = false;
        Vec3                 g_lastPetrolPos{};
        int                  g_autoFixTicks = 0;
        uint32_t             g_meleeBlockTick = 0;
        bool                 g_autoBlockIncoming = false;
        uint32_t             g_w10Tick = 0;
        int                  g_zeusTicks = 0;
        std::vector<Ped>     g_ragdollQueue;
        std::vector<LiveStation> g_liveStations;
        std::vector<std::string> g_pendingToasts;
        bool                 g_stationsScanned = false;
        Entity               g_tkTarget{};
        Ped                  g_frozenNpc{};
        Vehicle              g_lastHotwireVeh{};
        float                g_tkHoldDist   = 9.0f;
        int                  g_tkThrowCd    = 0;
        int                  g_riotTicks    = 0;
        int                  g_gangTicks    = 0;
        int                  g_gangWarTicks = 0;
        int                  g_stormTicks   = 0;
        int                  g_zeroGTicks   = 0;
        int                  g_freezeTicks  = 0;
        int                  g_danceTicks   = 0;
        bool                 g_danceDictReqM = false;
        bool                 g_danceDictReqF = false;
        int                  g_lastLocCategory = 0;
        int                  g_hdAreaTicks = 0;
        bool                 g_pendingGroundWarp = false;
        Vec3                 g_pendingWarpXy{};
        int                  g_pendingWarpTicks = 0;
        int                  g_pinnedClockH = 12;
        int                  g_pinnedClockM = 0;
        int                  g_pinnedClockS = 0;
        int                  g_lastRandTrafficTick = -999;
        std::vector<Cmd>     g_cmdQueue;
        std::atomic<bool>    g_running{ false };
        std::atomic<bool>    g_menuOpen{ false };
        std::atomic<int>     g_activeTabAtomic{ 0 };
        bool                 g_txdRequested = false;
        int                  g_gunCooldown  = 0;
        int                  g_explMeleeCd  = 0;
        int                  g_rapidCd      = 0;
        int                  g_vortexTicks  = 0;
        int                  g_repelTicks   = 0;
        int                  g_meteorTicks  = 0;
        int                  g_iceTicks     = 0;
        int                  g_flipTicks    = 0;
        int                  g_punchCd      = 0;
        int                  g_hydroTicks   = 0;
        int                  g_autoHealTicks = 0;
        int                  g_superRunJumpPause = 0;
        int                  g_autoBlockTicks = 0;
        int                  g_hornBoostCd  = 0;
        int                  g_vehRocketCd  = 0;
        int                  g_velCruiseTicks = 0;
        int                  g_presetCd     = 0;
        int                  g_presetMatchIdx = 0;
        int                  g_sysClockTicks = 0;
        int                  g_photoPhase   = 0;
        int                  g_photoTicks   = 0;
        int                  g_origMaxWanted = 5;
        bool                 g_origMaxWantedValid = false;
        bool                 g_jumpBoosted  = false;
        Vec3                 g_noclipPos{};
        bool                 g_fowActive    = false;
        int                  g_fowIdx       = 0;

        enum class StreamPhase : int { Idle = 0, Loading, Active };
        StreamPhase g_animPhase     = StreamPhase::Idle;
        uint32_t    g_animDict      = 0;
        uint32_t    g_animClip      = 0;
        bool        g_animLooping   = false;
        bool        g_animRefHeld   = false;
        int         g_animLoadTicks = 0;
        const char* g_animLabel     = nullptr;

        StreamPhase g_facePhase     = StreamPhase::Idle;
        uint32_t    g_faceDict      = 0;
        uint32_t    g_faceClip      = 0;
        bool        g_faceRefHeld   = false;
        int         g_faceLoadTicks = 0;
        const char* g_faceLabel     = nullptr;

        void PostToastLocked(const char* text)
        {
            if (text && text[0] && g_pendingToasts.size() < 8)
                g_pendingToasts.emplace_back(text);
        }

        void PostToast(const char* text)
        {
            std::lock_guard<std::mutex> lock(g_stateMutex);
            PostToastLocked(text);
        }

        bool BuildConfigPath(char* out, size_t cap)
        {
            if (!g_bridge || !g_bridge->getConfigDir) return false;
            const char* dir = g_bridge->getConfigDir();
            if (!dir || !dir[0]) return false;
            std::snprintf(out, cap, "%s/NodMenu.ini", dir);
            return true;
        }

        bool SaveConfigToDisk(const State& s)
        {
            char path[320] = {};
            if (!BuildConfigPath(path, sizeof(path))) return false;
            FILE* f = std::fopen(path, "w");
            if (!f) return false;

            const int gunId = kSpecialGuns[std::clamp(s.specialGunMode, 0, kSpecialGunCount - 1)].modeId;
            std::fprintf(f, "[NodMenu]\n");
            std::fprintf(f, "ui_scale=%.2f\n", s.uiScale);
            std::fprintf(f, "menu_pos_x=%.1f\n", s.menuPosX);
            std::fprintf(f, "menu_pos_y=%.1f\n", s.menuPosY);
            std::fprintf(f, "toggle_key_idx=%d\n", s.toggleKeyIdx);
            std::fprintf(f, "lock_controls=%d\n", s.lockControls ? 1 : 0);
            std::fprintf(f, "show_mini_hud=%d\n", s.showMiniHud ? 1 : 0);
            std::fprintf(f, "show_keypad_hud=%d\n", s.showKeypadHud ? 1 : 0);
            std::fprintf(f, "show_tactical_radar=%d\n", s.showTacticalRadar ? 1 : 0);
            std::fprintf(f, "show_top_compass=%d\n", s.showTopCompass ? 1 : 0);
            std::fprintf(f, "show_aim_inspector=%d\n", s.showAimInspector ? 1 : 0);
            std::fprintf(f, "auto_match_units=%d\n", s.autoMatchUnits ? 1 : 0);
            std::fprintf(f, "minimap_zoom_over=%d\n", s.minimapZoomOver ? 1 : 0);
            std::fprintf(f, "hide_altimeter=%d\n", s.hideAltimeter ? 1 : 0);
            std::fprintf(f, "hide_info_cards=%d\n", s.hideInfoCards ? 1 : 0);
            std::fprintf(f, "movie_subtitles=%d\n", s.movieSubtitles ? 1 : 0);
            std::fprintf(f, "auto_clear_spinner=%d\n", s.autoClearSpinner ? 1 : 0);
            std::fprintf(f, "esp_draw_mode=%d\n", s.espDrawMode);
            std::fprintf(f, "esp_theme_idx=%d\n", s.espThemeIdx);
            std::fprintf(f, "esp_show_names=%d\n", s.espShowNames ? 1 : 0);
            std::fprintf(f, "esp_snaplines=%d\n", s.espSnaplines ? 1 : 0);
            std::fprintf(f, "esp_max_dist=%.1f\n", s.espMaxDist);
            std::fprintf(f, "esp_sync_trim=%.2f\n", s.espSyncTrim);
            std::fprintf(f, "god_mode=%d\n", s.godMode ? 1 : 0);
            std::fprintf(f, "inf_stamina=%d\n", s.infStamina ? 1 : 0);
            std::fprintf(f, "inf_breath=%d\n", s.infBreath ? 1 : 0);
            std::fprintf(f, "no_ragdoll=%d\n", s.noRagdoll ? 1 : 0);
            std::fprintf(f, "never_wanted=%d\n", s.neverWanted ? 1 : 0);
            std::fprintf(f, "no_reload=%d\n", s.noReload ? 1 : 0);
            std::fprintf(f, "special_gun_id=%d\n", gunId);
            std::fprintf(f, "walk_water=%d\n", s.walkOnWater ? 1 : 0);
            std::fprintf(f, "veh_god=%d\n", s.vehGod ? 1 : 0);
            std::fprintf(f, "veh_auto_flip=%d\n", s.vehAutoFlip ? 1 : 0);
            std::fprintf(f, "veh_seatbelt=%d\n", s.vehSeatbelt ? 1 : 0);
            std::fprintf(f, "veh_power=%.2f\n", s.vehPowerMult);
            std::fprintf(f, "night_vision=%d\n", s.nightVision ? 1 : 0);
            std::fprintf(f, "no_cam_shake=%d\n", s.noCamShake ? 1 : 0);
            std::fprintf(f, "tp_forward=%.1f\n", s.tpForwardDist);
            std::fprintf(f, "has_saved_pos=%d\n", s.hasSavedPos[0] ? 1 : 0);
            std::fprintf(f, "saved_x=%.3f\nsaved_y=%.3f\nsaved_z=%.3f\n", s.savedPos[0].x, s.savedPos[0].y, s.savedPos[0].z);
            std::fclose(f);
            return true;
        }

        void LoadConfigLocked()
        {
            char path[320] = {};
            if (!BuildConfigPath(path, sizeof(path))) return;
            FILE* f = std::fopen(path, "r");
            if (!f) return;

            auto safeFloat = [](const char* v, float def, float lo, float hi) -> float {
                const float x = static_cast<float>(std::atof(v));
                return std::isfinite(x) ? std::clamp(x, lo, hi) : def;
            };

            char line[256] = {};
            while (std::fgets(line, sizeof(line), f))
            {
                char* eq = std::strchr(line, '=');
                if (!eq) continue;
                *eq = '\0';
                const char* key = line;
                const char* val = eq + 1;

                if (std::strcmp(key, "ui_scale") == 0)
                    g_state.uiScale = safeFloat(val, 1.0f, 0.80f, 1.40f);
                else if (std::strcmp(key, "menu_pos_x") == 0)
                    g_state.menuPosX = safeFloat(val, 100.0f, 0.0f, 100.0f);
                else if (std::strcmp(key, "menu_pos_y") == 0)
                    g_state.menuPosY = safeFloat(val, 0.0f, 0.0f, 100.0f);
                else if (std::strcmp(key, "toggle_key_idx") == 0)
                    g_state.toggleKeyIdx = std::clamp(std::atoi(val), 0, kToggleKeyCount - 1);
                else if (std::strcmp(key, "lock_controls") == 0)  g_state.lockControls  = std::atoi(val) != 0;
                else if (std::strcmp(key, "show_mini_hud") == 0)  g_state.showMiniHud   = std::atoi(val) != 0;
                else if (std::strcmp(key, "show_keypad_hud") == 0) g_state.showKeypadHud = std::atoi(val) != 0;
                else if (std::strcmp(key, "show_tactical_radar") == 0) g_state.showTacticalRadar = std::atoi(val) != 0;
                else if (std::strcmp(key, "show_top_compass") == 0) g_state.showTopCompass = std::atoi(val) != 0;
                else if (std::strcmp(key, "show_aim_inspector") == 0) g_state.showAimInspector = std::atoi(val) != 0;
                else if (std::strcmp(key, "auto_match_units") == 0) g_state.autoMatchUnits = std::atoi(val) != 0;
                else if (std::strcmp(key, "minimap_zoom_over") == 0) g_state.minimapZoomOver = std::atoi(val) != 0;
                else if (std::strcmp(key, "hide_altimeter") == 0) g_state.hideAltimeter = std::atoi(val) != 0;
                else if (std::strcmp(key, "hide_info_cards") == 0) g_state.hideInfoCards = std::atoi(val) != 0;
                else if (std::strcmp(key, "movie_subtitles") == 0) g_state.movieSubtitles = std::atoi(val) != 0;
                else if (std::strcmp(key, "auto_clear_spinner") == 0) g_state.autoClearSpinner = std::atoi(val) != 0;
                else if (std::strcmp(key, "esp_draw_mode") == 0) g_state.espDrawMode = std::clamp(std::atoi(val), 0, 2);
                else if (std::strcmp(key, "esp_theme_idx") == 0) g_state.espThemeIdx = std::clamp(std::atoi(val), 0, 3);
                else if (std::strcmp(key, "esp_show_names") == 0) g_state.espShowNames = std::atoi(val) != 0;
                else if (std::strcmp(key, "esp_snaplines") == 0) g_state.espSnaplines = std::atoi(val) != 0;
                else if (std::strcmp(key, "esp_max_dist") == 0) g_state.espMaxDist = safeFloat(val, 140.0f, 30.0f, 350.0f);
                else if (std::strcmp(key, "esp_sync_trim") == 0) g_state.espSyncTrim = safeFloat(val, 0.0f, -2.0f, 2.0f);
                else if (std::strcmp(key, "god_mode") == 0)       g_state.godMode       = std::atoi(val) != 0;
                else if (std::strcmp(key, "inf_stamina") == 0)    g_state.infStamina    = std::atoi(val) != 0;
                else if (std::strcmp(key, "inf_breath") == 0)     g_state.infBreath     = std::atoi(val) != 0;
                else if (std::strcmp(key, "no_ragdoll") == 0)     g_state.noRagdoll     = std::atoi(val) != 0;
                else if (std::strcmp(key, "never_wanted") == 0)   g_state.neverWanted   = std::atoi(val) != 0;
                else if (std::strcmp(key, "no_reload") == 0)      g_state.noReload      = std::atoi(val) != 0;
                else if (std::strcmp(key, "special_gun_id") == 0)
                {
                    const int id = std::atoi(val);
                    g_state.specialGunMode = 0;
                    for (int i = 0; i < kSpecialGunCount; ++i)
                        if (kSpecialGuns[i].modeId == id) { g_state.specialGunMode = i; break; }
                }
                else if (std::strcmp(key, "special_gun") == 0)
                    g_state.specialGunMode = std::clamp(std::atoi(val), 0, kSpecialGunCount - 1);
                else if (std::strcmp(key, "walk_water") == 0)     g_state.walkOnWater   = std::atoi(val) != 0;
                else if (std::strcmp(key, "veh_god") == 0)        g_state.vehGod        = std::atoi(val) != 0;
                else if (std::strcmp(key, "veh_auto_flip") == 0)  g_state.vehAutoFlip   = std::atoi(val) != 0;
                else if (std::strcmp(key, "veh_seatbelt") == 0)   g_state.vehSeatbelt   = std::atoi(val) != 0;
                else if (std::strcmp(key, "veh_power") == 0)
                    g_state.vehPowerMult = safeFloat(val, 1.0f, 1.0f, 5.0f);
                else if (std::strcmp(key, "night_vision") == 0)   g_state.nightVision   = std::atoi(val) != 0;
                else if (std::strcmp(key, "no_cam_shake") == 0)   g_state.noCamShake    = std::atoi(val) != 0;
                else if (std::strcmp(key, "tp_forward") == 0)
                    g_state.tpForwardDist = safeFloat(val, 35.0f, 5.0f, 200.0f);
                else if (std::strcmp(key, "has_saved_pos") == 0)  g_state.hasSavedPos[0] = std::atoi(val) != 0;
                else if (std::strcmp(key, "saved_x") == 0)        g_state.savedPos[0].x  = safeFloat(val, 0.0f, -20000.0f, 20000.0f);
                else if (std::strcmp(key, "saved_y") == 0)        g_state.savedPos[0].y  = safeFloat(val, 0.0f, -20000.0f, 20000.0f);
                else if (std::strcmp(key, "saved_z") == 0)        g_state.savedPos[0].z  = safeFloat(val, 0.0f, -2000.0f, 10000.0f);
            }
            std::fclose(f);
            if (!std::isfinite(g_state.savedPos[0].x) || !std::isfinite(g_state.savedPos[0].y) || !std::isfinite(g_state.savedPos[0].z))
                g_state.hasSavedPos[0] = false;

            if (g_bridge && g_bridge->setToggleKeyVk)
                g_bridge->setToggleKeyVk(kToggleKeyVks[g_state.toggleKeyIdx]);
        }

        void FormatStationName(uint32_t hash, char* out, size_t cap)
        {
            for (int i = 0; i < kKnownStationCount; ++i)
            {
                if (kKnownStations[i].hash == hash)
                {
                    std::snprintf(out, cap, "%s", kKnownStations[i].name);
                    return;
                }
            }
            std::snprintf(out, cap, "Station 0x%08X", hash);
        }

        void EnsureStationsScanned()
        {
            if (g_stationsScanned) return;
            if (g_stationsScanTicks > 0) { --g_stationsScanTicks; return; }

            std::vector<LiveStation> found;
            found.reserve(32);
            const uint32_t offSentinel = AUDIO::GET_STATION_NAME(255);
            for (int idx = 0; idx < 32; ++idx)
            {
                const uint32_t h = AUDIO::GET_STATION_NAME(idx);
                if (h == 0u || h == offSentinel || h == 0x077E9145u || h == 0x2BA428DEu)
                    break;
                bool dup = false;
                for (const auto& s : found)
                {
                    if (s.hash == h) { dup = true; break; }
                }
                if (dup) continue;
                LiveStation ls{};
                ls.hash = h;
                FormatStationName(h, ls.label, sizeof(ls.label));
                found.push_back(ls);
            }

            if (!found.empty())
            {
                g_stationsScanned = true;
            }
            else
            {
                g_stationsScanTicks = 120;
                for (int i = 0; i < kKnownStationCount; ++i)
                {
                    LiveStation ls{};
                    ls.hash = kKnownStations[i].hash;
                    std::snprintf(ls.label, sizeof(ls.label), "%s", kKnownStations[i].name);
                    found.push_back(ls);
                }
            }

            std::sort(found.begin(), found.end(), [](const LiveStation& a, const LiveStation& b) {
                return _stricmp(a.label, b.label) < 0;
            });

            std::lock_guard<std::mutex> lock(g_stateMutex);
            g_liveStations = std::move(found);
            if (!g_liveStations.empty())
                g_state.stationIdx = std::clamp(g_state.stationIdx, 0, static_cast<int>(g_liveStations.size()) - 1);
        }

        bool HasAnyActiveLoop(const State& s)
        {
            return s.godMode || s.autoHeal || s.damageProofs || s.infStamina || std::fabs(s.stamRechMult - 1.0f) > 0.05f
                || s.infBreath || s.noRagdoll || s.noCritHits
                || s.elementImmune || s.antiGrab || s.blastImmunity || s.mutePainAudio
                || s.noSeatShuffle || s.blockPhone
                || s.playerInvis || s.playerGhost || s.playerNoCol || s.everyoneIgnore || s.silentSteps
                || std::fabs(s.regenMult - 1.0f) > 0.05f || std::fabs(s.playerTimeScale - 1.0f) > 0.02f
                || s.walkOnWater || s.superRun || std::fabs(s.swimBoost - 1.0f) > 0.01f
                || s.superJumpMult > 1.01f || s.superPunch || s.explosiveMelee || s.meleeAutoBlock || s.ragdollCtrl || s.playerLight
                || s.drunkWalk || s.injuredWalk || s.actionStance
                || s.neverWanted || s.antiArrest || s.policeOff || s.noReports || s.wantedDiff >= 0.0f || s.maxWantedCap != 6
                || s.friendlyGangs || s.factionIdx != 0 || s.gangWars || s.stormtrooperAi
                || s.freezePlayer || s.zeroGravity || s.noclip || g_fowActive || s.showKeypadHud
                || s.noReload || s.rapidFire || s.hideWeapon || s.specialGunMode != 0 || s.gravityGun || s.adsBulletTime
                || s.aimAssist || s.targetModeIdx != 0
                || s.espPeds || s.espVehicles || s.espItems || s.espRareAnimals || s.espNativeGlow || s.showFovCircle || s.showCrosshair
                || s.showMiniHud
                || s.vehGod || s.vehBulletTyres || s.vehInfFuel || s.vehNoFires || s.vehNoExplode || s.vehAutoHotwire
                || s.vehAutoFix || s.vehAutoFlip || s.vehDriveWater || s.vehHydraulics
                || s.vehAutopilot || s.vehCruise || s.vehVelCruise || s.vehHornBoost || s.vehRockets
                || s.vehSpeedLimit > 0.5f || s.vehSeatbelt
                || s.vehNoGrav || s.vehInvis || s.vehGhost || s.vehBurnout || s.vehHandbrake
                || s.vehAntiLockon || s.vehNoDegrade || s.vehKeepEngOn || s.vehSirenNoDrv || s.vehNoStallSnd
                || s.boatAnchor || s.vehSiren || s.vehMuteSiren || s.vehHazards || s.vehIntLight || s.vehLightMode != 0
                || s.boatNoSink || s.hoodView || std::fabs(s.vehPowerMult - 1.0f) > 0.01f
                || s.vehTopSpeedPct > 0.5f || s.vehGrip >= 0.0f || s.vehDirt >= 0.0f || s.vehMud >= 0.0f
                || s.trainSpeed >= -4.5f || !s.trainStops || !s.trainDestruct
                || std::fabs(s.timeScale - 1.0f) > 0.01f || s.gravityMode != 0 || std::fabs(s.aiMeleeMult - 1.0f) > 0.05f
                || std::fabs(s.pedDensity - 1.0f) > 0.01f || std::fabs(s.vehDensity - 1.0f) > 0.01f
                || !s.randomCops || !s.randomTrains || !s.randomBoats || s.farBlackout
                || s.calmCity || s.allPedsFlee || s.tornadoVortex || s.repelField || s.meteorShower || s.iceCorpses
                || s.npcRiot || s.worldZeroG || s.worldFreeze || s.npcDance || !g_ragdollQueue.empty()
                || s.nightVision || s.focusFx || s.filterIdx != 0 || s.worldFxIdx != 0 || s.camShakeIdx != 0
                || s.firstPerson || s.followCamDist != 0 || s.noCamShake
                || s.freezeClock || s.syncSysClock || s.clockSpeedIdx != 2 || s.weatherLock || s.windSpeed >= 0.0f
                || s.rainOverride >= 0.0f || s.roadWetness >= 0.0f || s.puddleLevel >= 0.0f || s.calmWaterZone
                || std::fabs(s.seaLevel) > 0.05f || s.oceanBeaufort >= 0 || std::fabs(s.waveCalm - 1.0f) > 0.01f
                || s.mobileRadio
                || s.pedHeightCm != 0 || s.maxHealthBonus != 0 || std::fabs(s.pedMoveRate - 1.0f) > 0.01f
                || std::fabs(s.aiDmgTakenMult - 1.0f) > 0.05f || s.infTrailVision || s.autoParachute
                || s.pedEmissive >= 0.0f || s.noWeaponDecals || s.hostileKillAura || s.cashPinata || s.disableLawResp
                || s.infAmmoAll || s.wpnDmgMult > 1.05f || std::fabs(s.accFloorMult - 1.0f) > 0.05f
                || s.blanksAura || s.trophySystem
                || s.vehWet >= 0.0f || s.vehWear >= 0.0f || std::fabs(s.vehLightGlow - 1.0f) > 0.05f || s.vehLightColor != 0
                || s.vehLowered || s.vehWheelie || s.vehGhostSiren || s.vehRamSmash || s.vehSlipstream
                || s.vehSuperBrake || s.vehPlowAura || s.vehNoBreakDoors || s.boatStability >= 0.0f || s.boatLandProbeOff
                || s.trafficLightMode != 0 || s.streetlightMode != 0 || s.trafficChaosMode != 0
                || s.vehicleMagnet || s.pedGravityOrbit || s.pacifyHandsUp || s.drunkCity || s.smartLootMagnet
                || s.zeusStormAura || s.mutePoliceScanner || std::fabs(s.vehRadioGain - 1.0f) > 0.05f
                || s.bulletproofInVeh || s.ironJaw || s.skydiveBail || s.infSpecialAbility
                || s.interiorSprint || s.autoSprint || s.silentKills || s.offDutyCops
                || s.noEnemyMelee || s.bowlingBall || s.politeCarjack
                || s.oneTapHeadshots || s.headshotLockon || s.throughCoverLock
                || s.weaponFlashlight || s.returnToSender
                || s.vehTintColor != 0 || s.ghostTraffic || s.flamingTires
                || s.vehDriftMode || s.vehDriftGear != 0 || s.vehBrakeLock
                || !s.heliFlightAssist || s.boatAnchorDrive || s.vehAntiClimb || s.vehDanceDoors
                || s.ghostHighway || s.quicksandTraffic || s.foliageClearer
                || s.trafficLodBoost || s.fpsBoostPreset != 0 || s.muteNearbyPeds
                || s.partnerGod || s.partnerInfAmmo || s.partnerOverdrive
                || s.infBodyArmour || s.defenseTier != 0 || s.upperBodyOnly || s.infWaterTime || s.noDownedWrithing
                || s.antiGrapple || s.antiCarjack || s.qteTurboMash || s.autoUnlockVeh || s.silentBreakIn
                || s.autoWalk || s.capsuleMode != 0 || s.stiffNoIk || s.spotlessShield || s.keepEngOnExitPcf
                || s.wildlifeTruce || s.agileVehBail || s.ignoreAutoDoors || s.noPadShake
                || s.lockInteriorRoom || s.pauseMapZoomLock
                || std::fabs(s.bulletVfxScale - 1.0f) > 0.05f || s.apEngineBuster || s.bgGodMode
                || s.enemiesDropWpns || s.fireSanctuary || g_grappleActive
                || s.vehUnderglow || std::fabs(s.vehAirDragMult - 1.0f) > 0.05f || s.vehElsStage != 0 || s.vehTaxiSign || s.vehForceHd
                || s.vehShockBumper || s.vehUntargetable || s.vehAutoCopRadio || s.boatForceAnchor
                || s.vehVtolNozzle >= 0.0f || s.vehForkHeight >= 0.0f || s.vehTowArmHeight >= 0.0f
                || s.camRigMode != 0 || s.hardCamDist != 0 || s.autoClearGrade
                || s.hunterTrails || s.navmeshBubble || s.tameWildlife || s.avianMode != 0
                || s.piedPiperCrowd || s.stareDownAura || s.policeSanctuary || s.publicEnemyNo1
                || s.buoyantRagdolls || s.noPedCarDodge || s.bgConvoyEscort || s.bgAggroDecoy
                || std::fabs(s.parkedVehDensity - 1.0f) > 0.01f || std::fabs(s.trafficVehDensity - 1.0f) > 0.01f
                || std::fabs(s.scenarioPedDens - 1.0f) > 0.01f
                || s.persistCarConv || s.muteScriptSpeech || !s.vehHornEnabled
                || s.showTacticalRadar || s.showTopCompass || s.showAimInspector
                || s.minimapZoomOver || s.hideAltimeter || s.hideInfoCards || !s.movieSubtitles || s.autoClearSpinner
                || g_photoPhase != 0 || g_pendingMusicHash != 0 || g_pendingGroundWarp || g_hdAreaTicks > 0
                || g_animPhase == StreamPhase::Loading || g_facePhase == StreamPhase::Loading;
        }

        void StopActiveAnim(Ped ped)
        {
            if (ped.valid())
            {
                if (g_animPhase == StreamPhase::Active && g_animDict && g_animClip)
                    PED::STOP_ANIM_TASK(ped, g_animDict, g_animClip, 0.25f);
                PED::CLEAR_PED_TASKS(ped, false);
            }
            if (g_animRefHeld && g_animDict)
                STREAMING::REMOVE_ANIM_DICT(g_animDict);
            g_animRefHeld   = false;
            g_animPhase     = StreamPhase::Idle;
            g_animDict      = 0;
            g_animClip      = 0;
            g_animLoadTicks = 0;
            g_animLabel     = nullptr;
        }

        void ClearActiveFace(Ped ped)
        {
            if (ped.valid())
            {
                if (g_facePhase == StreamPhase::Active)
                    PED::CLEAR_FACIAL_IDLE_ANIM_OVERRIDE(ped);
            }
            if (g_faceRefHeld && g_faceDict)
                STREAMING::REMOVE_ANIM_DICT(g_faceDict);
            g_faceRefHeld   = false;
            g_facePhase     = StreamPhase::Idle;
            g_faceDict      = 0;
            g_faceClip      = 0;
            g_faceLoadTicks = 0;
            g_faceLabel     = nullptr;
        }

        void TickAnimAndFaceStreams(Ped ped, Vehicle veh)
        {
            if (g_animPhase == StreamPhase::Loading)
            {
                if (!ped.valid() || veh.valid())
                {
                    StopActiveAnim(ped);
                }
                else if (STREAMING::HAS_ANIM_DICT_LOADED(g_animDict))
                {
                    PED::TASK_PLAY_ANIM(ped, g_animDict, g_animClip, 0.25f, 0.25f, -1, g_animLooping ? 1ull : 0ull);
                    if (g_animRefHeld) { STREAMING::REMOVE_ANIM_DICT(g_animDict); g_animRefHeld = false; }
                    g_animPhase = StreamPhase::Active;
                    char msg[96];
                    std::snprintf(msg, sizeof(msg), "Playing: %s", g_animLabel ? g_animLabel : "Emote");
                    PostToast(msg);
                }
                else if (++g_animLoadTicks >= 180)
                {
                    if (g_animRefHeld && g_animDict) { STREAMING::REMOVE_ANIM_DICT(g_animDict); g_animRefHeld = false; }
                    g_animPhase     = StreamPhase::Idle;
                    g_animDict      = 0;
                    g_animLoadTicks = 0;
                    PostToast("Animation dict timed out loading");
                }
                else if ((g_animLoadTicks % 30) == 0 && g_animDict)
                {
                    STREAMING::REQUEST_ANIM_DICT(g_animDict);
                    g_animRefHeld = true;
                }
            }
            else if (g_animPhase == StreamPhase::Active && (!ped.valid() || veh.valid()))
            {
                g_animPhase = StreamPhase::Idle;
                g_animDict  = 0;
                g_animClip  = 0;
            }

            if (g_facePhase == StreamPhase::Loading)
            {
                if (!ped.valid())
                {
                    ClearActiveFace(ped);
                }
                else if (STREAMING::HAS_ANIM_DICT_LOADED(g_faceDict))
                {
                    PED::PLAY_FACIAL_ANIM(ped, g_faceClip, g_faceDict);
                    if (g_faceRefHeld) { STREAMING::REMOVE_ANIM_DICT(g_faceDict); g_faceRefHeld = false; }
                    g_facePhase = StreamPhase::Active;
                    char msg[96];
                    std::snprintf(msg, sizeof(msg), "Expression: %s", g_faceLabel ? g_faceLabel : "Applied");
                    PostToast(msg);
                }
                else if (++g_faceLoadTicks >= 150)
                {
                    if (g_faceRefHeld && g_faceDict) { STREAMING::REMOVE_ANIM_DICT(g_faceDict); g_faceRefHeld = false; }
                    PED::PLAY_FACIAL_ANIM(ped, g_faceClip, 0u);
                    g_facePhase     = StreamPhase::Active;
                    g_faceLoadTicks = 0;
                    char msg[96];
                    std::snprintf(msg, sizeof(msg), "Expression: %s", g_faceLabel ? g_faceLabel : "Applied");
                    PostToast(msg);
                }
                else if ((g_faceLoadTicks % 30) == 0 && g_faceDict)
                {
                    STREAMING::REQUEST_ANIM_DICT(g_faceDict);
                    g_faceRefHeld = true;
                }
            }

            if (g_pendingMusicHash != 0)
            {
                if (AUDIO::PREPARE_MUSIC_EVENT(g_pendingMusicHash) || ++g_pendingMusicTicks >= 45)
                {
                    const bool ok = AUDIO::TRIGGER_MUSIC_EVENT_WITH_HASH(g_pendingMusicHash);
                    char msg[88];
                    std::snprintf(msg, sizeof(msg), ok ? "Triggered music cue: %s" : "Music cue unavailable in this area: %s",
                        g_pendingMusicLabel ? g_pendingMusicLabel : "Cue");
                    PostToast(msg);
                    g_pendingMusicHash  = 0;
                    g_pendingMusicLabel = nullptr;
                    g_pendingMusicTicks = 0;
                }
            }
        }

        float WrapPi(float a)
        {
            if (!std::isfinite(a)) return 0.0f;
            constexpr float kPi  = 3.14159265359f;
            constexpr float k2Pi = 6.28318530718f;
            a = std::fmod(a + kPi, k2Pi);
            if (a < 0.0f) a += k2Pi;
            return a - kPi;
        }

        void ClearNativeGlow()
        {
            for (const Entity& e : g_glowMarked)
                if (e.valid() && ENTITY::DOES_ENTITY_EXIST(e)) GRAPHICS::REMOVE_ENTITY_FROM_ENTITY_MASK(e);
            g_glowMarked.clear();
            if (g_applied.espNativeGlow)
            {
                GRAPHICS::RESET_ENTITY_MASK_GLOW_PARAMS();
                GRAPHICS::DISABLE_ENTITYMASK();
                GRAPHICS::SET_ENTITY_MASK_ENABLED(false);
                g_applied.espNativeGlow = false;
            }
        }

        const char* FindRareAnimalName(uint64_t model)
        {
            if (model == 0ull) return nullptr;
            for (const auto& ra : kRareAnimals)
                if (ra.model == model) return ra.name;
            return nullptr;
        }

        uint32_t EspCacheIndex(Entity e, uint32_t mask) noexcept
        {
            uint64_t h = e.lo ^ (e.hi * 0x9E3779B97F4A7C15ull);
            h ^= h >> 30;
            h *= 0xBF58476D1CE4E5B9ull;
            h ^= h >> 27;
            return static_cast<uint32_t>(h) & mask;
        }

        EspNameCacheEntry* EspCacheLookup(EspNameCacheEntry* table, uint32_t mask, Entity e, uint32_t nowTick, uint32_t ttl = 0u) noexcept
        {
            const uint32_t base = EspCacheIndex(e, mask);
            for (uint32_t p = 0; p < 8u; ++p)
            {
                auto& c = table[(base + p) & mask];
                if (c.used && c.lo == e.lo && c.hi == e.hi)
                {
                    if (ttl != 0u && (nowTick - c.tick) > ttl)
                        return nullptr;
                    return &c;
                }
            }
            return nullptr;
        }

        void EspCacheStore(EspNameCacheEntry* table, uint32_t mask, Entity e, const char* name, uint8_t kind, uint32_t nowTick, uint8_t isHuman = 0) noexcept
        {
            const uint32_t base = EspCacheIndex(e, mask);
            EspNameCacheEntry* victim = &table[base];
            uint32_t oldestAge = 0;
            for (uint32_t p = 0; p < 8u; ++p)
            {
                auto& c = table[(base + p) & mask];
                if (!c.used || (c.lo == e.lo && c.hi == e.hi))
                {
                    victim = &c;
                    break;
                }
                const uint32_t age = nowTick - c.tick;
                if (age >= oldestAge)
                {
                    oldestAge = age;
                    victim = &c;
                }
            }
            victim->lo      = e.lo;
            victim->hi      = e.hi;
            victim->tick    = nowTick;
            victim->kind    = kind;
            victim->used    = 1;
            victim->isHuman = isHuman;
            victim->name    = name;
        }

        const char* ResolvePedEspInfo(Entity e, Ped playerPed, float armour, uint8_t& outKind)
        {
            if (auto* c = EspCacheLookup(g_espNameCache, kEspNameCacheMask, e, g_espTick, 180u))
            {
                outKind = c->kind;
                return c->name;
            }
            uint8_t kind = 0;
            const char* name = nullptr;
            const uint64_t m64 = ENTITY::GET_ENTITY_MODEL(e);
            if (const char* story = nod::esp::FindStoryCharName(m64))
            {
                name = story;
                kind = 1;
            }
            else
            {
                const Hash rel = PED::GET_PED_RELATIONSHIP_GROUP_HASH(e);
                if (const auto* rg = nod::esp::FindRelGroupInfo(rel))
                {
                    name = (rg->kind == 2 && armour >= 40.0f && std::strcmp(rg->name, "Cop") == 0) ? "SWAT" : rg->name;
                    kind = rg->kind;
                }
                else if (PED::GET_RELATIONSHIP_BETWEEN_PEDS(e, playerPed) >= 4)
                {
                    name = "Hostile";
                    kind = 5;
                }
                else if (PED::IS_PED_FRIENDLY_WITH(e, playerPed, true, true))
                {
                    name = "Ally";
                    kind = 1;
                }
                else
                {
                    name = "Civilian";
                    kind = 0;
                }
            }
            EspCacheStore(g_espNameCache, kEspNameCacheMask, e, name, kind, g_espTick, 1);
            outKind = kind;
            return name;
        }

        const char* ResolveAnimalEspInfo(Entity e, uint8_t& outKind)
        {
            if (auto* c = EspCacheLookup(g_espNameCache, kEspNameCacheMask, e, g_espTick, 0u))
            {
                outKind = c->kind;
                return c->name;
            }
            uint8_t kind = 0;
            const char* name = nullptr;
            const uint64_t m64 = ENTITY::GET_ENTITY_MODEL(e);
            if (const auto* info = nod::esp::FindAnimalInfo(m64))
            {
                name = info->name;
                kind = info->kind;
            }
            else if (const char* rare = FindRareAnimalName(m64))
            {
                name = rare;
                kind = 1;
            }
            EspCacheStore(g_espNameCache, kEspNameCacheMask, e, name, kind, g_espTick, 0);
            outKind = kind;
            return name;
        }

        const char* ResolveVehicleEspName(Entity e)
        {
            if (auto* c = EspCacheLookup(g_espNameCache, kEspNameCacheMask, e, g_espTick, 0u))
                return c->name;
            const uint64_t m64 = ENTITY::GET_ENTITY_MODEL(e);
            const char* name = nullptr;
            if (const auto* direct = nod::esp::BinaryFind64(
                    nod::esp::kVehicleModelNames,
                    sizeof(nod::esp::kVehicleModelNames) / sizeof(nod::esp::kVehicleModelNames[0]),
                    m64))
            {
                name = direct->name;
            }
            else
            {
                const Hash gn = VEHICLE::GET_DISPLAY_NAME_FROM_VEHICLE_MODEL(m64);
                const int  vc = VEHICLE::GET_VEHICLE_CLASS(e);
                name = nod::esp::FindVehicleName(m64, gn, vc);
            }
            EspCacheStore(g_espNameCache, kEspNameCacheMask, e, name, 0, g_espTick, 0);
            return name;
        }

        const char* ResolveItemEspName(Entity e)
        {
            const uint32_t nowTick = g_espTick + g_w10Tick;
            if (auto* c = EspCacheLookup(g_itemNameCache, kItemNameCacheMask, e, nowTick, 0u))
                return c->name;
            const uint64_t m64 = ENTITY::GET_ENTITY_MODEL(e);
            const char* name = nod::esp::FindPickupName(m64);
            EspCacheStore(g_itemNameCache, kItemNameCacheMask, e, name, 0, nowTick, 0);
            return name;
        }

        bool IsKeypadPropModel(uint64_t model)
        {
            if (model == 0ull) return false;
            for (uint64_t k : kKeypadPropModels)
                if (k == model) return true;
            return false;
        }

        bool HasLineOfSightPure(Vec3 from, Vec3 to, Ped ignorePed, Entity targetEnt)
        {
            const int probe = SHAPETEST::START_EXPENSIVE_SYNCHRONOUS_SHAPE_TEST_LOS_PROBE(from, to, 19, ignorePed, 3);
            if (probe == 0 || probe == -1) return true;
            int32_t hit = 0;
            alignas(16) float pos4[4]  = {};
            alignas(16) float norm4[4] = {};
            Entity hitEnt{};
            const int st = SHAPETEST::GET_SHAPE_TEST_RESULT(probe, &hit, pos4, norm4, &hitEnt, true);
            if (st != 2 || hit == 0) return true;
            return hitEnt.valid() && hitEnt == targetEnt;
        }

        void TickEspChamsAndAim(const State& s, bool menuOpen, Ped ped, Vehicle veh)
        {
            const bool needMask = s.espNativeGlow || s.playerLight;
            const bool needPeds = s.espPeds || s.espRareAnimals || s.espNativeGlow || s.aimAssist || s.showTacticalRadar;
            const bool needAny  = needPeds || needMask || s.espVehicles || s.espItems || s.showFovCircle || s.showKeypadHud || s.showCrosshair || s.showTacticalRadar || s.showTopCompass || g_grappleActive;

            if (!needMask && g_applied.espNativeGlow)
                ClearNativeGlow();

            if (!needAny || !ped.valid() || CAMERA::IS_SCREEN_FADED_OUT())
            {
                if (g_hudHasData)
                {
                    std::lock_guard<std::mutex> hl(g_hudMutex);
                    g_hud.camValid = false;
                    g_hud.hasNearKeypad = false;
                    g_hud.peds.clear();
                    g_hud.vehs.clear();
                    g_hud.items.clear();
                    g_hud.animals.clear();
                    g_hudRingHead = -1;
                    g_hudRingCount = 0;
                    g_cachedEspPeds.clear();
                    g_cachedEspAnimals.clear();
                    g_cachedEspVehs.clear();
                    g_cachedItems.clear();
                    g_hasCachedKeypadProp = false;
                    g_lastKeypadIdx = -1;
                    g_hudHasData = false;
                    g_hudGen.fetch_add(1u, std::memory_order_release);
                }
                return;
            }

            const uint32_t ftag = shviGetFrameTag();
            if (ftag != 0u && ftag == g_lastEspFrameTag && g_hudHasData)
                return;
            g_lastEspFrameTag = ftag;

            ++g_espTick;
            HudSnapshot& snap = g_espSnap;
            snap.frameTag = ftag;
            snap.timeSec  = NowQpcSec();
            snap.camValid = false;
            snap.vpValid  = false;
            snap.hasNearKeypad = false;
            snap.nearKeypadLabel = nullptr;
            snap.nearKeypadCode  = nullptr;
            snap.nearKeypadDist  = 0.0f;
            snap.peds.clear();
            snap.vehs.clear();
            snap.items.clear();
            snap.animals.clear();

            const bool gpCam = CAMERA::IS_GAMEPLAY_CAM_RENDERING();
            const float aspect = std::clamp(GRAPHICS::GET_ASPECT_RATIO(), 0.5f, 4.0f);
            snap.aspect = aspect;
            Vec3 camPos{};
            Vec3 camRot{};
            float camMat[16]{};
            float camFov = 50.0f;
            if (shviGetRenderCamFrame(camMat, &camFov))
            {
                snap.camValid = true;
                snap.camRight = { camMat[0],  camMat[1],  camMat[2] };
                snap.camFwd   = { camMat[4],  camMat[5],  camMat[6] };
                snap.camUp    = { camMat[8],  camMat[9],  camMat[10] };
                snap.camPos   = { camMat[12], camMat[13], camMat[14] };
                snap.tanHalfY = std::tan(std::clamp(camFov, 5.0f, 130.0f) * 0.5f * 0.0174532925f);
                snap.tanHalfX = snap.tanHalfY * aspect;
                camPos = snap.camPos;
                if (s.aimAssist && gpCam) camRot = CAMERA::GET_GAMEPLAY_CAM_ROT(2);
            }
            else
            {
                camPos = gpCam ? CAMERA::GET_GAMEPLAY_CAM_COORD() : CAMERA::GET_FINAL_RENDERED_CAM_COORD();
                camRot = gpCam ? CAMERA::GET_GAMEPLAY_CAM_ROT(2)  : CAMERA::GET_FINAL_RENDERED_CAM_ROT(2);
                const float rawFov = gpCam ? CAMERA::GET_GAMEPLAY_CAM_FOV() : CAMERA::GET_FINAL_RENDERED_CAM_FOV();
                const float fovDeg = std::clamp(rawFov, 5.0f, 130.0f);
                if (std::isfinite(camPos.x) && std::isfinite(camRot.x))
                {
                    const float cp = std::cos(camRot.x), sp = std::sin(camRot.x);
                    const float cy = std::cos(camRot.z), sy = std::sin(camRot.z);
                    snap.camValid = true;
                    snap.camPos   = camPos;
                    snap.camFwd   = { -sy * cp, cy * cp, sp };
                    snap.camRight = {  cy,      sy,      0.0f };
                    snap.camUp    = {  sy * sp, -cy * sp, cp };
                    snap.tanHalfY = std::tan(fovDeg * 0.5f * 0.0174532925f);
                    snap.tanHalfX = snap.tanHalfY * aspect;
                }
            }

            const Vec3 myPos = ENTITY::GET_ENTITY_COORDS(ped);
            const float maxDist2 = s.espMaxDist * s.espMaxDist;
            const bool poolsReady = (shviIsWorldPoolReady() != 0);

            if (s.showKeypadHud && std::isfinite(myPos.x))
            {
                float bestKd2 = 25.0f * 25.0f;
                int bestIdx = -1;
                for (int i = 0; i < kKeypadCodeCount; ++i)
                {
                    const float dx = kKeypadCodes[i].x - myPos.x;
                    const float dy = kKeypadCodes[i].y - myPos.y;
                    const float dz = kKeypadCodes[i].z - myPos.z;
                    const float d2 = dx * dx + dy * dy + dz * dz;
                    if (d2 < bestKd2) { bestKd2 = d2; bestIdx = i; }
                }
                if (bestIdx != g_lastKeypadIdx)
                {
                    g_hasCachedKeypadProp = false;
                    g_lastKeypadIdx = bestIdx;
                }
                if (bestIdx >= 0)
                {
                    snap.hasNearKeypad   = true;
                    snap.nearKeypadLabel = kKeypadCodes[bestIdx].label;
                    snap.nearKeypadCode  = kKeypadCodes[bestIdx].code;
                    snap.nearKeypadPos   = { kKeypadCodes[bestIdx].x, kKeypadCodes[bestIdx].y, kKeypadCodes[bestIdx].z };
                    snap.nearKeypadDist  = std::sqrt(bestKd2);
                }
            }

            if (needMask)
            {
                const float h = std::clamp(s.chamsHaloSize, 0.045f, 0.50f);
                if (!g_applied.espNativeGlow || std::fabs(h - g_applied.chamsHaloSize) > 0.01f || !GRAPHICS::GET_USINGSEETHROUGH())
                {
                    GRAPHICS::SET_ENTITY_MASK_GLOW_PARAMS(1.0f, std::clamp(h * 16.0f, 1.0f, 12.0f), 0.0f, 1.0f, 1.0f);
                    GRAPHICS::ENABLE_ENTITYMASK();
                    GRAPHICS::SET_ENTITY_MASK_ENABLED(true);
                    g_applied.espNativeGlow = true;
                    g_applied.chamsHaloSize = h;
                }
                shviSetEntityMaskLayerColor(0, 1.00f, 0.78f, 0.18f, 1.0f, 10.0f, 1.0f);
                shviSetEntityMaskLayerColor(1, 0.20f, 0.65f, 1.00f, 1.0f, 10.0f, 1.0f);
                shviSetEntityMaskLayerColor(2, 1.00f, 0.18f, 0.18f, 1.0f, 10.0f, 1.0f);
                shviSetEntityMaskLayerColor(3, 0.22f, 0.95f, 0.45f, 1.0f, 10.0f, 1.0f);
            }

            struct AimCand
            {
                Entity ent;
                Vec3   aimPos;
                float  score;
                float  reqH;
                float  reqP;
            };
            AimCand aimTop[4]{};
            int aimTopCount = 0;

            bool aiming = false;
            if (s.aimAssist && !menuOpen && gpCam && snap.camValid)
            {
                const float lookX = std::fabs(PAD::GET_CONTROL_UNBOUND_NORMAL(0, 0xA987235Fu));
                const float lookY = std::fabs(PAD::GET_CONTROL_UNBOUND_NORMAL(0, 0xD2047988u));
                if (lookX < 0.45f && lookY < 0.45f)
                    aiming = PLAYER::IS_PLAYER_FREE_AIMING(0);
            }

            const bool namesChanged = (s.espShowNames != g_lastEspShowNames);
            g_lastEspShowNames = s.espShowNames;

            bool refreshedGlow = false;
            if (needPeds && poolsReady)
            {
                const bool fullPedScan = ((g_espTick % 6u) == 0u) || aiming || namesChanged ||
                    (g_cachedEspPeds.empty() && g_cachedEspAnimals.empty()) ||
                    (s.espNativeGlow && g_glowMarked.empty());
                const float rareDist2 = maxDist2 * 2.25f;
                const float aimDist2  = s.aimMaxDist * s.aimMaxDist;
                float pedMaxD2 = maxDist2;
                if (s.espRareAnimals && rareDist2 > pedMaxD2) pedMaxD2 = rareDist2;
                if (aiming && aimDist2 > pedMaxD2) pedMaxD2 = aimDist2;

                if (fullPedScan)
                {
                    if (needMask)
                    {
                        g_newGlowScratch.clear();
                        if (s.playerLight)
                        {
                            GRAPHICS::SET_ENTITY_MASK_LAYER(ped, 3);
                            g_newGlowScratch.push_back(ped);
                        }
                        refreshedGlow = true;
                    }
                    g_cachedEspPeds.clear();
                    g_cachedEspAnimals.clear();
                    const ShviGuid* rawPeds = nullptr;
                    const int32_t n = (std::min)(g_framePools.GetPeds(rawPeds), 192);
                    for (int32_t i = 0; i < n; ++i)
                    {
                        const Entity e{ rawPeds[i].lo, rawPeds[i].hi };
                        if (!e.valid() || e == ped) continue;

                        const Vec3 p = ENTITY::GET_ENTITY_COORDS(e);
                        if (!std::isfinite(p.x)) continue;
                        const float dx = p.x - myPos.x, dy = p.y - myPos.y, dz = p.z - myPos.z;
                        const float d2 = dx * dx + dy * dy + dz * dz;
                        if (d2 > pedMaxD2 || d2 <= 0.25f) continue;

                        if (ENTITY::IS_ENTITY_DEAD(e)) continue;

                        const float dist = std::sqrt(d2);
                        const bool isHuman = PED::IS_PED_HUMAN(e);
                        uint8_t animalKind = 0;
                        const char* animalName = (!isHuman && (s.espRareAnimals || s.espNativeGlow))
                            ? ResolveAnimalEspInfo(e, animalKind) : nullptr;
                        const bool isRareAnimal = (animalName != nullptr && animalKind >= 1);

                        if (animalName && s.espRareAnimals)
                        {
                            const float lim2 = isRareAnimal ? rareDist2 : maxDist2;
                            if (d2 <= lim2)
                                g_cachedEspAnimals.push_back({ e, p, dist, 0.0f, 0.0f, animalKind, animalName });
                        }

                        if ((s.espPeds || s.showTacticalRadar) && isHuman && d2 <= maxDist2)
                        {
                            const float arm = s.espPeds ? PED::GET_PED_ARMOUR(e) : 0.0f;
                            const float safeArm = std::isfinite(arm) ? arm : 0.0f;
                            uint8_t pedKind = 0;
                            const char* resolvedTag = ResolvePedEspInfo(e, ped, safeArm, pedKind);
                            const char* pedTag = s.espShowNames ? resolvedTag : nullptr;
                            g_cachedEspPeds.push_back({ e, p, dist, 0.0f, safeArm, pedKind, pedTag });
                        }

                        if (s.espNativeGlow && d2 <= maxDist2 && g_newGlowScratch.size() < 32)
                        {
                            int layer = 0;
                            if (isRareAnimal || std::find(g_bodyguards.begin(), g_bodyguards.end(), e) != g_bodyguards.end())
                                layer = 3;
                            else if (PED::GET_RELATIONSHIP_BETWEEN_PEDS(e, ped) >= 4)
                                layer = 2;
                            else if (PED::IS_PED_FRIENDLY_WITH(e, ped, true, true))
                                layer = 1;
                            GRAPHICS::SET_ENTITY_MASK_LAYER(e, layer);
                            g_newGlowScratch.push_back(e);
                        }

                        if (aiming && isHuman && dist >= 1.5f && dist <= s.aimMaxDist)
                        {
                            if (s.aimIgnoreAllies && (std::find(g_bodyguards.begin(), g_bodyguards.end(), e) != g_bodyguards.end() ||
                                PED::IS_PED_FRIENDLY_WITH(e, ped, true, true)))
                                continue;

                            Vec3 ap{ p.x, p.y, p.z + (s.aimZone == 0 ? 0.62f : 0.15f) };
                            int bIdx = PED::GET_PED_BONE_INDEX(e, static_cast<int>(s.aimZone == 0 ? 0x34C53E77u : 0x2B3FA955u));
                            if (bIdx < 0)
                                bIdx = PED::GET_PED_BONE_INDEX(e, static_cast<int>(s.aimZone == 0 ? 0x216B0232u : 0xF242374Fu));
                            if (bIdx >= 0)
                            {
                                const Vec3 bp = ENTITY::GET_WORLD_POSITION_OF_ENTITY_BONE(e, bIdx);
                                if (std::isfinite(bp.x) && std::fabs(bp.x - p.x) < 2.5f && std::fabs(bp.y - p.y) < 2.5f && std::fabs(bp.z - p.z) < 2.5f)
                                    ap = bp;
                            }
                            const float adx = ap.x - camPos.x, ady = ap.y - camPos.y, adz = ap.z - camPos.z;
                            const float horiz = std::sqrt(adx * adx + ady * ady);
                            if (horiz > 0.1f)
                            {
                                const float tH = std::atan2(-adx, ady);
                                const float tP = std::atan2(adz, horiz);
                                const float eH = WrapPi(tH - camRot.z);
                                const float eP = tP - camRot.x;
                                const float errDeg = std::sqrt(eH * eH + eP * eP) * 57.2957795f;
                                if (errDeg < s.aimFovDeg)
                                {
                                    float score = errDeg;
                                    if (s.aimPriority == 1) score = dist;
                                    else if (s.aimPriority == 2) score = static_cast<float>((std::max)(1, ENTITY::GET_ENTITY_HEALTH(e)));
                                    const AimCand cand{
                                        e, ap, score,
                                        WrapPi(camRot.z + eH * s.aimSmooth),
                                        std::clamp(camRot.x + eP * s.aimSmooth, -1.35f, 1.35f)
                                    };
                                    int ins = aimTopCount < 4 ? aimTopCount++ : 3;
                                    if (ins == 3 && cand.score >= aimTop[3].score) continue;
                                    aimTop[ins] = cand;
                                    while (ins > 0 && aimTop[ins].score < aimTop[ins - 1].score)
                                    {
                                        std::swap(aimTop[ins], aimTop[ins - 1]);
                                        --ins;
                                    }
                                }
                            }
                        }
                    }

                    if (g_cachedEspPeds.size() > 48)
                    {
                        std::partial_sort(g_cachedEspPeds.begin(), g_cachedEspPeds.begin() + 48, g_cachedEspPeds.end(),
                            [](const CachedEspEnt& a, const CachedEspEnt& b) { return a.dist < b.dist; });
                        g_cachedEspPeds.resize(48);
                    }
                    if (g_cachedEspAnimals.size() > 24)
                    {
                        std::partial_sort(g_cachedEspAnimals.begin(), g_cachedEspAnimals.begin() + 24, g_cachedEspAnimals.end(),
                            [](const CachedEspEnt& a, const CachedEspEnt& b) { return a.dist < b.dist; });
                        g_cachedEspAnimals.resize(24);
                    }

                    for (const auto& c : g_cachedEspPeds)
                        snap.peds.push_back({ c.ent, c.pos, c.dist, 0.0f, c.armour, false, c.kind, c.tag });
                    for (const auto& c : g_cachedEspAnimals)
                        snap.animals.push_back({ c.ent, c.pos, c.dist, 0.0f, 0.0f, false, c.kind, c.tag });

                    Entity bestAimEnt{};
                    float bestReqH = 0.0f, bestReqP = 0.0f;
                    const Entity losIgn = veh.valid() ? Entity{ veh.lo, veh.hi } : Entity{ ped.lo, ped.hi };
                    for (int k = 0; k < aimTopCount; ++k)
                    {
                        if (!s.aimVisCheck || HasLineOfSightPure(camPos, aimTop[k].aimPos, losIgn, aimTop[k].ent))
                        {
                            bestAimEnt = aimTop[k].ent;
                            bestReqH   = aimTop[k].reqH;
                            bestReqP   = aimTop[k].reqP;
                            break;
                        }
                    }

                    if (bestAimEnt.valid() && std::isfinite(bestReqH) && std::isfinite(bestReqP))
                    {
                        CAMERA::REQUEST_CAM_AIM(bestReqH, bestReqP, 1.0f, false);
                        for (auto& m : snap.peds)
                        {
                            if (m.ent == bestAimEnt) { m.locked = true; break; }
                        }
                    }
                }
                else
                {
                    for (auto& c : g_cachedEspPeds)
                    {
                        if (!c.ent.valid() || !ENTITY::DOES_ENTITY_EXIST(c.ent)) continue;
                        const Vec3 p = ENTITY::GET_ENTITY_COORDS(c.ent);
                        if (!std::isfinite(p.x)) continue;
                        const float dx = p.x - myPos.x, dy = p.y - myPos.y, dz = p.z - myPos.z;
                        const float d2 = dx * dx + dy * dy + dz * dz;
                        if (d2 > maxDist2 || d2 <= 0.25f) continue;
                        c.pos  = p;
                        c.dist = std::sqrt(d2);
                        snap.peds.push_back({ c.ent, p, c.dist, 0.0f, c.armour, false, c.kind, c.tag });
                    }
                    for (auto& c : g_cachedEspAnimals)
                    {
                        if (!c.ent.valid() || !ENTITY::DOES_ENTITY_EXIST(c.ent)) continue;
                        const Vec3 p = ENTITY::GET_ENTITY_COORDS(c.ent);
                        if (!std::isfinite(p.x)) continue;
                        const float dx = p.x - myPos.x, dy = p.y - myPos.y, dz = p.z - myPos.z;
                        const float d2 = dx * dx + dy * dy + dz * dz;
                        const float lim2 = (c.kind >= 1) ? rareDist2 : maxDist2;
                        if (d2 > lim2 || d2 <= 0.25f) continue;
                        c.pos  = p;
                        c.dist = std::sqrt(d2);
                        snap.animals.push_back({ c.ent, p, c.dist, 0.0f, 0.0f, false, c.kind, c.tag });
                    }
                }
            }
            else
            {
                g_cachedEspPeds.clear();
                g_cachedEspAnimals.clear();
            }

            if (needMask && !refreshedGlow && s.playerLight && !s.espNativeGlow)
            {
                g_newGlowScratch.clear();
                GRAPHICS::SET_ENTITY_MASK_LAYER(ped, 3);
                g_newGlowScratch.push_back(ped);
                refreshedGlow = true;
            }

            if (needMask && refreshedGlow)
            {
                for (const Entity& oldE : g_glowMarked)
                {
                    if (std::find(g_newGlowScratch.begin(), g_newGlowScratch.end(), oldE) == g_newGlowScratch.end())
                        if (oldE.valid() && ENTITY::DOES_ENTITY_EXIST(oldE))
                            GRAPHICS::REMOVE_ENTITY_FROM_ENTITY_MASK(oldE);
                }
                g_glowMarked.swap(g_newGlowScratch);
            }

            if ((s.espVehicles || s.showTacticalRadar) && poolsReady)
            {
                if ((g_espTick % 6u) == 3u || namesChanged || g_cachedEspVehs.empty())
                {
                    g_cachedEspVehs.clear();
                    const ShviGuid* rawVehs = nullptr;
                    const int32_t n = (std::min)(g_framePools.GetVehs(rawVehs), 128);
                    for (int32_t i = 0; i < n; ++i)
                    {
                        const Entity e{ rawVehs[i].lo, rawVehs[i].hi };
                        if (!e.valid() || e == veh) continue;
                        const Vec3 p = ENTITY::GET_ENTITY_COORDS(e);
                        if (!std::isfinite(p.x)) continue;
                        const float dx = p.x - myPos.x, dy = p.y - myPos.y, dz = p.z - myPos.z;
                        const float d2 = dx * dx + dy * dy + dz * dz;
                        if (d2 <= maxDist2 && d2 > 1.0f)
                        {
                            const char* vehName = s.espShowNames ? ResolveVehicleEspName(e) : nullptr;
                            g_cachedEspVehs.push_back({ e, p, std::sqrt(d2), ENTITY::GET_ENTITY_SPEED(e), 0.0f, 0, vehName });
                        }
                    }
                    if (g_cachedEspVehs.size() > 32)
                    {
                        std::partial_sort(g_cachedEspVehs.begin(), g_cachedEspVehs.begin() + 32, g_cachedEspVehs.end(),
                            [](const CachedEspEnt& a, const CachedEspEnt& b) { return a.dist < b.dist; });
                        g_cachedEspVehs.resize(32);
                    }
                    for (const auto& c : g_cachedEspVehs)
                        snap.vehs.push_back({ c.ent, c.pos, c.dist, c.speed, 0.0f, false, 0, c.tag });
                }
                else
                {
                    for (auto& c : g_cachedEspVehs)
                    {
                        if (!c.ent.valid() || !ENTITY::DOES_ENTITY_EXIST(c.ent) || c.ent == veh) continue;
                        const Vec3 p = ENTITY::GET_ENTITY_COORDS(c.ent);
                        if (!std::isfinite(p.x)) continue;
                        const float dx = p.x - myPos.x, dy = p.y - myPos.y, dz = p.z - myPos.z;
                        const float d2 = dx * dx + dy * dy + dz * dz;
                        if (d2 > maxDist2 || d2 <= 1.0f) continue;
                        c.pos  = p;
                        c.dist = std::sqrt(d2);
                        snap.vehs.push_back({ c.ent, p, c.dist, c.speed, 0.0f, false, 0, c.tag });
                    }
                }
            }
            else
            {
                g_cachedEspVehs.clear();
            }

            if ((s.espItems || snap.hasNearKeypad) && poolsReady)
            {
                if ((g_espTick % 12u) == 1u || namesChanged || (s.espItems && g_cachedItems.empty()))
                {
                    g_cachedItems.clear();
                    g_hasCachedKeypadProp = false;
                    const ShviGuid* rawObjs = nullptr;
                    const int32_t n = (std::min)(g_framePools.GetObjs(rawObjs), 256);
                    const float itemRange = (std::min)(s.espMaxDist, 90.0f);
                    const float itemRange2 = itemRange * itemRange;
                    float bestPropD2 = 144.0f;
                    for (int32_t i = 0; i < n; ++i)
                    {
                        const Entity e{ rawObjs[i].lo, rawObjs[i].hi };
                        if (!e.valid()) continue;
                        const Vec3 p = ENTITY::GET_ENTITY_COORDS(e);
                        if (!std::isfinite(p.x)) continue;

                        if (snap.hasNearKeypad)
                        {
                            const float kdx = p.x - snap.nearKeypadPos.x;
                            const float kdy = p.y - snap.nearKeypadPos.y;
                            const float kdz = p.z - snap.nearKeypadPos.z;
                            const float kd2 = kdx * kdx + kdy * kdy + kdz * kdz;
                            if (kd2 < bestPropD2 && IsKeypadPropModel(ENTITY::GET_ENTITY_MODEL(e)))
                            {
                                bestPropD2 = kd2;
                                g_cachedKeypadPos = p;
                                g_hasCachedKeypadProp = true;
                            }
                        }

                        if (!s.espItems) continue;
                        const float dx = p.x - myPos.x, dy = p.y - myPos.y, dz = p.z - myPos.z;
                        const float d2 = dx * dx + dy * dy + dz * dz;
                        if (d2 > itemRange2 || d2 <= 0.5f) continue;
                        if (ENTITY::IS_ENTITY_FULLY_LOOTED(e) || ENTITY::IS_ENTITY_ATTACHED_TO_ANY_PED(e)) continue;
                        const char* itemName = ResolveItemEspName(e);
                        if (s.espNamedLootOnly && !itemName) continue;
                        g_cachedItems.push_back({ e, p, std::sqrt(d2), 0.0f, 0.0f, false, 0, s.espShowNames ? itemName : nullptr });
                    }
                    if (g_cachedItems.size() > 48)
                    {
                        std::partial_sort(g_cachedItems.begin(), g_cachedItems.begin() + 48, g_cachedItems.end(),
                            [](const EspMarker& a, const EspMarker& b) { return a.dist < b.dist; });
                        g_cachedItems.resize(48);
                    }
                }
                if (snap.hasNearKeypad && g_hasCachedKeypadProp)
                    snap.nearKeypadPos = g_cachedKeypadPos;
                if (s.espItems)
                    snap.items = g_cachedItems;
            }
            else
            {
                g_cachedItems.clear();
                g_hasCachedKeypadProp = false;
            }

            if (s.espDrawMode >= 1 && (s.espPeds || s.espVehicles || s.espItems || s.espRareAnimals || s.showCrosshair))
            {
                if (!TXD::HAS_STREAMED_TXD_LOADED(TXD::kTxdBlip))
                {
                    if (!g_txdRequested || (g_espTick % 60u) == 0u)
                    {
                        TXD::REQUEST_STREAMED_TXD(TXD::kTxdBlip, true);
                        g_txdRequested = true;
                    }
                }
                else
                {
                    GRAPHICS::SET_SCRIPT_GFX_DRAW_ORDER(4);
                    auto drawWorldSprite = [&](Vec3 wp, uint32_t spr, float h, int r, int g, int b, int a) {
                        if (!snap.camValid) return;
                        const float dx = wp.x - snap.camPos.x, dy = wp.y - snap.camPos.y, dz = wp.z - snap.camPos.z;
                        const float cz = dx * snap.camFwd.x + dy * snap.camFwd.y + dz * snap.camFwd.z;
                        if (cz <= 0.35f) return;
                        const float cx = dx * snap.camRight.x + dy * snap.camRight.y + dz * snap.camRight.z;
                        const float cy = dx * snap.camUp.x    + dy * snap.camUp.y    + dz * snap.camUp.z;
                        const float nx = 0.5f + 0.5f * (cx / (cz * snap.tanHalfX));
                        const float ny = 0.5f - 0.5f * (cy / (cz * snap.tanHalfY));
                        if (nx < 0.01f || nx > 0.99f || ny < 0.01f || ny > 0.99f) return;
                        const float w = h / (std::max)(0.5f, aspect);
                        GRAPHICS::DRAW_SPRITE_UV(TXD::kTxdBlip, spr, nx, ny, w, h, 0.0f, r, g, b, a);
                    };

                    if (s.espPeds)
                    {
                        for (const auto& m : snap.peds)
                        {
                            const float sz = std::clamp(0.42f / (std::max)(12.0f, m.dist), 0.014f, 0.032f);
                            if (m.locked)
                                drawWorldSprite({ m.pos.x, m.pos.y, m.pos.z + 0.95f }, TXD::kBlipTarget, sz * 1.25f, 245, 202, 92, 245);
                            else
                                drawWorldSprite({ m.pos.x, m.pos.y, m.pos.z + 0.95f }, TXD::kBlipHeart, sz, 189, 219, 144, 225);
                        }
                    }
                    if (s.espRareAnimals)
                    {
                        for (const auto& m : snap.animals)
                        {
                            const float sz = std::clamp(0.40f / (std::max)(12.0f, m.dist), 0.014f, 0.032f);
                            drawWorldSprite({ m.pos.x, m.pos.y, m.pos.z + 0.55f }, TXD::kBlipWantedStar, sz, 250, 158, 56, 235);
                        }
                    }
                    if (s.espVehicles)
                    {
                        for (const auto& m : snap.vehs)
                        {
                            const float sz = std::clamp(0.48f / (std::max)(14.0f, m.dist), 0.015f, 0.034f);
                            drawWorldSprite({ m.pos.x, m.pos.y, m.pos.z + 0.65f }, TXD::kBlipCar, sz, 124, 199, 217, 225);
                        }
                    }
                    if (s.espItems)
                    {
                        for (const auto& m : snap.items)
                        {
                            const float sz = std::clamp(0.32f / (std::max)(10.0f, m.dist), 0.012f, 0.024f);
                            drawWorldSprite(m.pos, TXD::kBlipChest, sz, 232, 193, 112, 220);
                        }
                    }
                    if (s.showCrosshair)
                    {
                        const float chH = 0.026f;
                        const float chW = chH / (std::max)(0.5f, aspect);
                        GRAPHICS::DRAW_SPRITE_UV(TXD::kTxdBlip, TXD::kBlipTarget, 0.5f, 0.5f, chW, chH, 0.0f, 189, 219, 144, 220);
                    }
                }
            }

            snap.grappleActive = g_grappleActive;
            snap.grappleAnchor = g_grappleAnchor;
            snap.grappleOrigin = myPos;
            {
                std::lock_guard<std::mutex> hl(g_hudMutex);
                g_hudRingHead = (g_hudRingHead + 1) % kEspRingSize;
                g_hudRing[g_hudRingHead] = snap;
                if (g_hudRingCount < kEspRingSize) ++g_hudRingCount;
                std::swap(g_hud, g_espSnap);
                g_hudHasData = true;
                g_hudGen.fetch_add(1u, std::memory_order_release);
            }
        }

        bool WorldToScreen(const HudSnapshot& h, Vec3 p, float sw, float sh, float& outX, float& outY)
        {
            if (h.vpValid)
            {
                const float* m = h.vpMat;
                const float cx = p.x * m[0] + p.y * m[4] + p.z * m[8]  + m[12];
                const float cy = p.x * m[1] + p.y * m[5] + p.z * m[9]  + m[13];
                const float cw = p.x * m[3] + p.y * m[7] + p.z * m[11] + m[15];
                if (cw <= 0.1f) return false;
                const float invW = 1.0f / cw;
                const float ndcX = cx * invW;
                const float ndcY = cy * invW;
                if (!std::isfinite(ndcX) || !std::isfinite(ndcY) || ndcX < -1.25f || ndcX > 1.25f || ndcY < -1.25f || ndcY > 1.25f)
                    return false;
                outX = (0.5f + 0.5f * ndcX) * sw;
                outY = (0.5f - 0.5f * ndcY) * sh;
                return true;
            }
            if (!h.camValid) return false;
            const float dx = p.x - h.camPos.x, dy = p.y - h.camPos.y, dz = p.z - h.camPos.z;
            const float cz = dx * h.camFwd.x + dy * h.camFwd.y + dz * h.camFwd.z;
            if (cz <= 0.25f) return false;
            const float cx = dx * h.camRight.x + dy * h.camRight.y + dz * h.camRight.z;
            const float cy = dx * h.camUp.x    + dy * h.camUp.y    + dz * h.camUp.z;
            const float ndcX = cx / (cz * h.tanHalfX);
            const float ndcY = cy / (cz * h.tanHalfY);
            if (ndcX < -1.25f || ndcX > 1.25f || ndcY < -1.25f || ndcY > 1.25f) return false;
            outX = (0.5f + 0.5f * ndcX) * sw;
            outY = (0.5f - 0.5f * ndcY) * sh;
            return true;
        }

        const char* HeadingToCompass(float h)
        {
            if (!std::isfinite(h)) return "N";
            h = std::fmod(h, 360.0f);
            if (h < 0.0f) h += 360.0f;
            static constexpr const char* kDirs[8] = { "N", "NW", "W", "SW", "S", "SE", "E", "NE" };
            return kDirs[static_cast<int>((h + 22.5f) / 45.0f) & 7];
        }

        void DrawWorldHud(const NodDrawApi* draw, const NodInput* input, const State& s, const Telemetry& tele)
        {
            if (!draw || !input) return;

            const float sw = input->screenW;
            const float sh = input->screenH;
            const float cx = sw * 0.5f;
            const float cy = sh * 0.5f;

            constexpr NodColor kThemePed[4] = {
                { 0.7412f, 0.8588f, 0.5647f, 0.92f },
                { 0.3600f, 0.8700f, 0.9600f, 0.92f },
                { 0.9800f, 0.7800f, 0.2800f, 0.92f },
                { 0.9500f, 0.3400f, 0.3400f, 0.92f },
            };
            const int th = std::clamp(s.espThemeIdx, 0, 3);
            const NodColor kColPed        = kThemePed[th];
            constexpr NodColor kColLocked = { 0.9600f, 0.7900f, 0.3600f, 0.98f };
            constexpr NodColor kColVeh    = { 0.4860f, 0.7800f, 0.8510f, 0.88f };
            constexpr NodColor kColItem   = { 0.9100f, 0.7570f, 0.4390f, 0.85f };
            constexpr NodColor kColRare   = { 0.9800f, 0.6200f, 0.2200f, 0.96f };
            constexpr NodColor kColDim    = { 0.0902f, 0.1098f, 0.1020f, 0.84f };
            constexpr NodColor kColBorder = { 0.1961f, 0.2392f, 0.2118f, 0.92f };
            constexpr NodColor kColText   = { 0.9300f, 0.9500f, 0.9400f, 0.95f };
            constexpr NodColor kColSub    = { 0.6431f, 0.6941f, 0.6549f, 0.95f };
            const NodColor kColRing       = { kColPed.r, kColPed.g, kColPed.b, 0.52f };

            if (s.showMiniHud && tele.valid)
            {
                const float sc = std::clamp(input->dpiScale, 0.85f, 2.0f);
                const float pw = std::floor(264.0f * sc);
                const float ph = std::floor(62.0f * sc);
                const float px = sw - pw - std::floor(18.0f * sc);
                const float py = sh - ph - std::floor(18.0f * sc);
                draw->fillRect(draw->user, px, py, pw, ph, kColDim, 3.0f);
                draw->strokeRect(draw->user, px, py, pw, ph, kColBorder, 1.0f, 3.0f);
                draw->fillRect(draw->user, px, py + 6.0f * sc, 2.5f * sc, ph - 12.0f * sc, kColPed, 1.0f);

                char l1[112], l2[112], tbuf[20];
                if (s.autoMatchUnits && !tele.use24h)
                {
                    const int h12 = (tele.hour % 12 == 0) ? 12 : (tele.hour % 12);
                    std::snprintf(tbuf, sizeof(tbuf), "%d:%02d%s", h12, tele.minute, tele.hour >= 12 ? "PM" : "AM");
                }
                else
                {
                    std::snprintf(tbuf, sizeof(tbuf), "%02d:%02d", tele.hour, tele.minute);
                }
                if (tele.inVeh)
                {
                    const float kmh = tele.speed * 3.6f;
                    const float mph = tele.speed * 2.23694f;
                    if (s.autoMatchUnits)
                        std::snprintf(l1, sizeof(l1), tele.useMetric ? "%.0f km/h  [%s]" : "%.0f mph  [%s]",
                            tele.useMetric ? kmh : mph, HeadingToCompass(tele.heading));
                    else
                        std::snprintf(l1, sizeof(l1), "%.0f km/h | %.0f mph [%s]", kmh, mph, HeadingToCompass(tele.heading));
                    if (tele.gpsFound && tele.gpsLen > 0)
                        std::snprintf(l2, sizeof(l2), "ENG %.0f%% | GPS %dm | %s | %.0f FPS",
                            std::clamp(tele.vehEngHp * 100.0f, 0.0f, 100.0f), tele.gpsLen, tbuf, tele.fps);
                    else
                        std::snprintf(l2, sizeof(l2), "ENG %.0f%% BODY %.0f%% | %s | %.0f FPS",
                            std::clamp(tele.vehEngHp * 100.0f, 0.0f, 100.0f),
                            std::clamp(tele.vehBodyHp * 100.0f, 0.0f, 100.0f),
                            tbuf, tele.fps);
                }
                else
                {
                    if (tele.pocketCash >= 0)
                        std::snprintf(l1, sizeof(l1), "HP %d/%d  $%lld  [%s]",
                            tele.hp, tele.maxHp, static_cast<long long>(tele.pocketCash), HeadingToCompass(tele.heading));
                    else
                        std::snprintf(l1, sizeof(l1), "HP %d/%d  ARM %.0f  [%s]",
                            tele.hp, tele.maxHp, tele.armour, HeadingToCompass(tele.heading));
                    std::snprintf(l2, sizeof(l2), "%s | STAM %.0f%% | %s | %.0f FPS",
                        tbuf,
                        tele.maxStamina > 0.1f ? std::clamp(tele.stamina * 100.0f / tele.maxStamina, 0.0f, 100.0f) : 100.0f,
                        tele.interiorId != 0 ? "INT" : (tele.onRoad ? "ROAD" : "OUT"),
                        tele.fps);
                }
                if (draw->pushClip) draw->pushClip(draw->user, px + 4.0f * sc, py, pw - 8.0f * sc, ph);
                draw->drawText(draw->user, px + 10.0f * sc, py + 11.0f * sc, 13.0f * sc, kColText, l1);
                draw->drawText(draw->user, px + 10.0f * sc, py + 34.0f * sc, 11.0f * sc, kColSub, l2);
                if (draw->popClip) draw->popClip(draw->user);
            }

            if (s.showAimInspector && tele.valid && tele.aimValid)
            {
                const float sc = std::clamp(input->dpiScale, 0.85f, 2.0f);
                const float iw = std::floor(248.0f * sc);
                const float ih = std::floor(52.0f * sc);
                const float ix = cx + std::floor(22.0f * sc);
                const float iy = cy - ih * 0.5f;
                draw->fillRect(draw->user, ix, iy, iw, ih, kColDim, 3.0f);
                draw->strokeRect(draw->user, ix, iy, iw, ih, kColPed, 1.0f, 3.0f);
                const char* et = (tele.aimType == 1) ? "PED" : (tele.aimType == 2 ? "VEHICLE" : "OBJECT");
                char a1[96], a2[96];
                std::snprintf(a1, sizeof(a1), "%s | 0x%llX | %.1fm", et, static_cast<unsigned long long>(tele.aimModel), tele.aimDist);
                std::snprintf(a2, sizeof(a2), "HP %d/%d | %.1f m/s", tele.aimHp, tele.aimMaxHp, tele.aimSpeed);
                if (draw->pushClip) draw->pushClip(draw->user, ix + 4.0f * sc, iy, iw - 8.0f * sc, ih);
                draw->drawText(draw->user, ix + 8.0f * sc, iy + 8.0f * sc, 11.5f * sc, kColText, a1);
                draw->drawText(draw->user, ix + 8.0f * sc, iy + 28.0f * sc, 10.5f * sc, kColSub, a2);
                if (draw->popClip) draw->popClip(draw->user);
            }

            if (!s.espPeds && !s.espVehicles && !s.espItems && !s.espRareAnimals && !s.showFovCircle && !s.showCrosshair && !s.showKeypadHud && !s.showTacticalRadar && !s.showTopCompass && !g_grappleActive)
                return;

            HudSnapshot& h = g_hudRender;
            const bool needRing = s.espPeds || s.espVehicles || s.espItems || s.espRareAnimals || s.showFovCircle || s.showCrosshair || s.showKeypadHud || s.showTacticalRadar || s.showTopCompass || g_grappleActive;
            if (needRing)
            {
                const uint32_t curGen = g_hudGen.load(std::memory_order_acquire);
                if (curGen != g_hudRenderGen)
                {
                    std::lock_guard<std::mutex> hl(g_hudMutex);
                    g_hudRingRenderHead  = g_hudRingHead;
                    g_hudRingRenderCount = g_hudRingCount;
                    for (int i = 0; i < g_hudRingCount; ++i)
                        g_hudRingRender[i] = g_hudRing[i];
                    g_hudRenderGen = curGen;
                }

                if (g_hudRingRenderCount > 0 && g_hudRingRenderHead >= 0)
                {
                    const double nowSec = NowQpcSec();
                    const HudSnapshot& newest = g_hudRingRender[g_hudRingRenderHead];

                    static double   s_fgWinStart = 0.0;
                    static uint32_t s_fgStartTag = 0;
                    static int      s_fgPresents = 0;
                    static bool     s_fgDetected = false;
                    static float    s_frameDur   = 1.0f / 30.0f;

                    ++s_fgPresents;
                    if (s_fgWinStart <= 0.0 || newest.frameTag < s_fgStartTag)
                    {
                        s_fgWinStart = nowSec;
                        s_fgStartTag = newest.frameTag;
                        s_fgPresents = 0;
                    }
                    else if ((nowSec - s_fgWinStart) >= 0.40)
                    {
                        const uint32_t dtTag = newest.frameTag - s_fgStartTag;
                        if (dtTag >= 4u)
                        {
                            const float ratio = static_cast<float>(s_fgPresents) / static_cast<float>(dtTag);
                            s_fgDetected = (ratio > 1.45f);
                            s_frameDur   = std::clamp(static_cast<float>((nowSec - s_fgWinStart) / static_cast<double>(dtTag)), 0.004f, 0.125f);
                        }
                        s_fgWinStart = nowSec;
                        s_fgStartTag = newest.frameTag;
                        s_fgPresents = 0;
                    }

                    const float baseLag = s_fgDetected ? 3.06f : 2.33f;
                    const float targetLag = std::clamp(baseLag + s.espSyncTrim, 0.0f, static_cast<float>(kEspRingSize - 2));
                    const float ageFrames = std::clamp(static_cast<float>((nowSec - newest.timeSec) / s_frameDur), 0.0f, 3.0f);
                    const double phi = static_cast<double>(newest.frameTag) + static_cast<double>(ageFrames) - static_cast<double>(targetLag);

                    const int oldestIdx = (g_hudRingRenderHead - (g_hudRingRenderCount - 1) + kEspRingSize) % kEspRingSize;
                    int idxA = oldestIdx;
                    int idxB = oldestIdx;
                    if (phi >= static_cast<double>(newest.frameTag))
                    {
                        idxA = g_hudRingRenderHead;
                        idxB = g_hudRingRenderHead;
                    }
                    else if (phi > static_cast<double>(g_hudRingRender[oldestIdx].frameTag))
                    {
                        for (int step = 0; step + 1 < g_hudRingRenderCount; ++step)
                        {
                            const int a = (oldestIdx + step) % kEspRingSize;
                            const int b = (oldestIdx + step + 1) % kEspRingSize;
                            if (phi >= static_cast<double>(g_hudRingRender[a].frameTag) &&
                                phi <= static_cast<double>(g_hudRingRender[b].frameTag))
                            {
                                idxA = a;
                                idxB = b;
                                break;
                            }
                        }
                    }

                    const HudSnapshot& sA = g_hudRingRender[idxA];
                    const HudSnapshot& sB = g_hudRingRender[idxB];
                    const double span = static_cast<double>(sB.frameTag) - static_cast<double>(sA.frameTag);
                    const float alpha = (idxA == idxB || span <= 0.0)
                        ? 1.0f
                        : std::clamp(static_cast<float>((phi - static_cast<double>(sA.frameTag)) / span), 0.0f, 1.0f);

                    h = sB;
                    const float asp = std::clamp(sw / (std::max)(1.0f, sh), 0.5f, 4.0f);
                    if (sA.camValid && sB.camValid && idxA != idxB)
                    {
                        auto norm3 = [](Vec3 v) -> Vec3 {
                            const float l = std::sqrt(v.x * v.x + v.y * v.y + v.z * v.z);
                            return (l > 1e-5f) ? Vec3{ v.x / l, v.y / l, v.z / l } : v;
                        };
                        auto lerp3 = [](Vec3 a, Vec3 b, float t) -> Vec3 {
                            return { a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.z + (b.z - a.z) * t };
                        };
                        const float cdx = sB.camPos.x - sA.camPos.x;
                        const float cdy = sB.camPos.y - sA.camPos.y;
                        const float cdz = sB.camPos.z - sA.camPos.z;
                        if (cdx * cdx + cdy * cdy + cdz * cdz < 256.0f)
                        {
                            h.camPos   = lerp3(sA.camPos, sB.camPos, alpha);
                            h.camFwd   = norm3(lerp3(sA.camFwd, sB.camFwd, alpha));
                            h.camRight = norm3(lerp3(sA.camRight, sB.camRight, alpha));
                            Vec3 up{
                                h.camRight.y * h.camFwd.z - h.camRight.z * h.camFwd.y,
                                h.camRight.z * h.camFwd.x - h.camRight.x * h.camFwd.z,
                                h.camRight.x * h.camFwd.y - h.camRight.y * h.camFwd.x
                            };
                            if (up.x * sB.camUp.x + up.y * sB.camUp.y + up.z * sB.camUp.z < 0.0f)
                                up = { -up.x, -up.y, -up.z };
                            h.camUp    = norm3(up);
                            h.tanHalfY = sA.tanHalfY + (sB.tanHalfY - sA.tanHalfY) * alpha;
                        }
                        auto lerpList = [&](std::vector<EspMarker>& dst, const std::vector<EspMarker>& prev) {
                            for (auto& m : dst)
                            {
                                if (!m.ent.valid()) continue;
                                for (const auto& p : prev)
                                {
                                    if (p.ent == m.ent)
                                    {
                                        const float dx = m.pos.x - p.pos.x, dy = m.pos.y - p.pos.y, dz = m.pos.z - p.pos.z;
                                        if (dx * dx + dy * dy + dz * dz < 64.0f)
                                            m.pos = lerp3(p.pos, m.pos, alpha);
                                        break;
                                    }
                                }
                            }
                        };
                        lerpList(h.peds, sA.peds);
                        lerpList(h.vehs, sA.vehs);
                        lerpList(h.animals, sA.animals);
                    }
                    h.tanHalfX = h.tanHalfY * asp;
                }
            }

            const float hudYawDeg = (h.camValid && (std::fabs(h.camFwd.x) > 1e-4f || std::fabs(h.camFwd.y) > 1e-4f))
                ? std::fmod(std::atan2(-h.camFwd.x, h.camFwd.y) * 57.2957795f + 360.0f, 360.0f)
                : tele.heading;

            if (s.showTopCompass && tele.valid)
            {
                const float sc = std::clamp(input->dpiScale, 0.85f, 2.0f);
                const float cw = std::floor(280.0f * sc);
                const float ch = std::floor(28.0f * sc);
                const float bx = cx - cw * 0.5f;
                const float by = std::floor(14.0f * sc);
                draw->fillRect(draw->user, bx, by, cw, ch, kColDim, 3.0f);
                draw->strokeRect(draw->user, bx, by, cw, ch, kColBorder, 1.0f, 3.0f);
                float hdg = std::fmod(hudYawDeg, 360.0f);
                if (hdg < 0.0f) hdg += 360.0f;
                float az = std::fmod(360.0f - hdg, 360.0f);
                static constexpr const char* kMarks[8] = { "N", "NE", "E", "SE", "S", "SW", "W", "NW" };
                if (draw->pushClip) draw->pushClip(draw->user, bx + 4.0f * sc, by, cw - 8.0f * sc, ch);
                for (int i = 0; i < 8; ++i)
                {
                    float diff = static_cast<float>(i * 45) - az;
                    while (diff > 180.0f) diff -= 360.0f;
                    while (diff < -180.0f) diff += 360.0f;
                    if (std::fabs(diff) <= 85.0f)
                    {
                        const float mx = cx + (diff / 90.0f) * (cw * 0.45f);
                        draw->drawText(draw->user, mx - 6.0f * sc, by + 6.0f * sc, 11.5f * sc,
                            (i % 2 == 0) ? kColPed : kColSub, kMarks[i]);
                    }
                }
                if (draw->popClip) draw->popClip(draw->user);
                draw->fillRect(draw->user, cx - 1.0f, by + ch - 5.0f * sc, 2.0f, 5.0f * sc, kColLocked, 0.0f);
            }

            if (s.showTacticalRadar && tele.valid)
            {
                const float sc = std::clamp(input->dpiScale, 0.85f, 2.0f);
                const float rs = std::floor(148.0f * sc);
                const float rx = std::floor(18.0f * sc);
                const float ry = std::floor(18.0f * sc);
                const float rcx = rx + rs * 0.5f;
                const float rcy = ry + rs * 0.5f;
                const float rad = rs * 0.46f;
                const float range = (std::max)(40.0f, s.espMaxDist * 0.75f);
                const float hRad = hudYawDeg * 0.0174532925f;
                const float ch = std::cos(hRad), shd = std::sin(hRad);
                draw->fillRect(draw->user, rx, ry, rs, rs, kColDim, 4.0f);
                draw->strokeRect(draw->user, rx, ry, rs, rs, kColBorder, 1.2f, 4.0f);
                draw->fillRect(draw->user, rcx - rad, rcy - 0.5f, rad * 2.0f, 1.0f, kColBorder, 0.0f);
                draw->fillRect(draw->user, rcx - 0.5f, rcy - rad, 1.0f, rad * 2.0f, kColBorder, 0.0f);
                for (const auto& m : h.vehs)
                {
                    const float dx = m.pos.x - tele.pos.x, dy = m.pos.y - tele.pos.y;
                    const float lx = dx * ch + dy * shd;
                    const float ly = -dx * shd + dy * ch;
                    const float px2 = std::clamp(lx / range, -1.0f, 1.0f) * rad;
                    const float py2 = std::clamp(-ly / range, -1.0f, 1.0f) * rad;
                    draw->fillRect(draw->user, rcx + px2 - 2.0f, rcy + py2 - 2.0f, 4.0f, 4.0f, kColVeh, 1.0f);
                }
                for (const auto& m : h.peds)
                {
                    const float dx = m.pos.x - tele.pos.x, dy = m.pos.y - tele.pos.y;
                    const float lx = dx * ch + dy * shd;
                    const float ly = -dx * shd + dy * ch;
                    const float px2 = std::clamp(lx / range, -1.0f, 1.0f) * rad;
                    const float py2 = std::clamp(-ly / range, -1.0f, 1.0f) * rad;
                    const NodColor pcol = (m.kind == 2) ? NodColor{ 0.36f, 0.72f, 0.98f, 0.95f } : (m.kind >= 4 ? NodColor{ 0.96f, 0.36f, 0.36f, 0.95f } : kColPed);
                    draw->fillRect(draw->user, rcx + px2 - 1.75f, rcy + py2 - 1.75f, 3.5f, 3.5f, pcol, 1.0f);
                }
                draw->fillRect(draw->user, rcx - 2.5f, rcy - 2.5f, 5.0f, 5.0f, kColLocked, 1.0f);
            }

            if (h.grappleActive && h.camValid)
            {
                float gx0 = 0.0f, gy0 = 0.0f, gx1 = 0.0f, gy1 = 0.0f;
                if (WorldToScreen(h, h.grappleAnchor, sw, sh, gx1, gy1))
                {
                    if (!WorldToScreen(h, { h.grappleOrigin.x, h.grappleOrigin.y, h.grappleOrigin.z + 0.5f }, sw, sh, gx0, gy0))
                    {
                        gx0 = cx; gy0 = sh * 0.85f;
                    }
                    if (draw->drawLine) draw->drawLine(draw->user, gx0, gy0, gx1, gy1, 2.0f, kColLocked);
                    draw->strokeRect(draw->user, gx1 - 5.0f, gy1 - 5.0f, 10.0f, 10.0f, kColLocked, 1.5f, 2.0f);
                }
            }

            if (s.showKeypadHud && h.hasNearKeypad && h.nearKeypadCode)
            {
                const float sc = std::clamp(input->dpiScale, 0.85f, 2.0f);
                const float kw = std::floor(240.0f * sc);
                const float kh = std::floor(46.0f * sc);
                const float kx = cx - kw * 0.5f;
                const float ky = sh - kh - std::floor(22.0f * sc);
                draw->fillRect(draw->user, kx, ky, kw, kh, kColDim, 3.0f);
                draw->strokeRect(draw->user, kx, ky, kw, kh, kColLocked, 1.2f, 3.0f);
                char k1[96], k2[96];
                std::snprintf(k1, sizeof(k1), "CODE: %s  (%.0fm)", h.nearKeypadCode, h.nearKeypadDist);
                std::snprintf(k2, sizeof(k2), "%s", h.nearKeypadLabel ? h.nearKeypadLabel : "Nearby Keypad / Safe");
                draw->drawText(draw->user, kx + 10.0f * sc, ky + 8.0f * sc, 13.0f * sc, kColLocked, k1);
                draw->drawText(draw->user, kx + 10.0f * sc, ky + 26.0f * sc, 10.5f * sc, kColSub, k2);

                float sx = 0.0f, sy = 0.0f;
                if (h.camValid && WorldToScreen(h, h.nearKeypadPos, sw, sh, sx, sy))
                {
                    draw->strokeRect(draw->user, sx - 6.0f, sy - 6.0f, 12.0f, 12.0f, kColLocked, 1.5f, 2.0f);
                    draw->drawText(draw->user, sx + 9.0f, sy - 6.0f, 12.0f, kColLocked, h.nearKeypadCode);
                }
            }

            if (s.showCrosshair && s.espDrawMode != 1)
            {
                const float gap = 4.0f, len = 7.0f, t = 1.5f;
                draw->fillRect(draw->user, cx - gap - len, cy - t * 0.5f, len, t, kColPed, 0.0f);
                draw->fillRect(draw->user, cx + gap,       cy - t * 0.5f, len, t, kColPed, 0.0f);
                draw->fillRect(draw->user, cx - t * 0.5f,  cy - gap - len, t, len, kColPed, 0.0f);
                draw->fillRect(draw->user, cx - t * 0.5f,  cy + gap,       t, len, kColPed, 0.0f);
            }

            if (s.showFovCircle && h.camValid && h.tanHalfY > 0.01f)
            {
                static float s_fovCos[48];
                static float s_fovSin[48];
                static bool  s_fovInit = false;
                if (!s_fovInit)
                {
                    constexpr float kStep = 6.28318530718f / 48.0f;
                    for (int i = 0; i < 48; ++i)
                    {
                        s_fovCos[i] = std::cos(i * kStep);
                        s_fovSin[i] = std::sin(i * kStep);
                    }
                    s_fovInit = true;
                }
                const float r = std::clamp((std::tan(s.aimFovDeg * 0.0174532925f) / h.tanHalfY) * (sh * 0.5f), 8.0f, sh * 0.48f);
                for (int i = 0; i < 48; ++i)
                    draw->fillRect(draw->user, cx + s_fovCos[i] * r - 1.0f, cy + s_fovSin[i] * r - 1.0f, 2.0f, 2.0f, kColRing, 0.0f);
            }

            if (!h.camValid || s.espDrawMode == 1) return;

            auto drawSnap = [&](float tx, float ty, NodColor col, float thick) {
                if (draw->drawLine)
                {
                    draw->drawLine(draw->user, cx, sh, tx, ty, thick, col);
                }
                else
                {
                    constexpr int kSegs = 24;
                    for (int k = 1; k <= kSegs; ++k)
                    {
                        const float t = static_cast<float>(k) / kSegs;
                        draw->fillRect(draw->user, cx + (tx - cx) * t - 1.0f, sh + (ty - sh) * t - 1.0f, 2.0f, 2.0f, col, 0.0f);
                    }
                }
            };

            constexpr NodColor kColWild = { 0.5600f, 0.8600f, 0.7200f, 0.90f };
            constexpr NodColor kColMut  = { 0.9600f, 0.3800f, 0.7600f, 0.96f };
            constexpr NodColor kColLaw  = { 0.3600f, 0.7200f, 0.9800f, 0.95f };
            constexpr NodColor kColGang = { 0.9800f, 0.5600f, 0.3000f, 0.95f };
            constexpr NodColor kColHost = { 0.9600f, 0.3600f, 0.3600f, 0.95f };

            if (s.espRareAnimals)
            {
                for (const auto& m : h.animals)
                {
                    float sx = 0.0f, sy = 0.0f;
                    if (!WorldToScreen(h, { m.pos.x, m.pos.y, m.pos.z + 0.5f }, sw, sh, sx, sy)) continue;
                    const NodColor acol = (m.kind == 2) ? kColMut : (m.kind == 1 ? kColRare : kColWild);
                    const float hs = (m.kind >= 1) ? 8.0f : 5.5f;
                    draw->strokeRect(draw->user, sx - hs, sy - hs, hs * 2.0f, hs * 2.0f, acol, m.kind >= 1 ? 1.8f : 1.25f, 2.0f);
                    char lbl[72];
                    if (s.espShowNames && m.tag)
                    {
                        if (m.kind == 2)      std::snprintf(lbl, sizeof(lbl), "[MUT] %s %.0fm", m.tag, m.dist);
                        else if (m.kind == 1) std::snprintf(lbl, sizeof(lbl), "[LEG] %s %.0fm", m.tag, m.dist);
                        else                  std::snprintf(lbl, sizeof(lbl), "%s %.0fm", m.tag, m.dist);
                    }
                    else
                    {
                        std::snprintf(lbl, sizeof(lbl), "ANIMAL %.0fm", m.dist);
                    }
                    draw->drawText(draw->user, sx + hs + 3.0f, sy - 6.0f, 11.0f, acol, lbl);
                    if (s.espSnaplines && m.kind >= 1)
                        drawSnap(sx, sy + hs, { acol.r, acol.g, acol.b, 0.80f }, 1.4f);
                }
            }

            if (s.espPeds)
            {
                for (const auto& m : h.peds)
                {
                    float hx = 0.0f, hy = 0.0f, fx = 0.0f, fy = 0.0f;
                    if (!WorldToScreen(h, { m.pos.x, m.pos.y, m.pos.z + 0.92f }, sw, sh, hx, hy)) continue;
                    if (!WorldToScreen(h, { m.pos.x, m.pos.y, m.pos.z - 0.95f }, sw, sh, fx, fy)) continue;
                    const float bh = std::clamp(fy - hy, 12.0f, sh * 0.75f);
                    const float bw = bh * 0.48f;
                    const float bx = (hx + fx) * 0.5f - bw * 0.5f;
                    const float by = hy;
                    NodColor col = kColPed;
                    if (m.locked)          col = kColLocked;
                    else if (m.kind == 2)  col = kColLaw;
                    else if (m.kind == 4)  col = kColGang;
                    else if (m.kind == 5)  col = kColHost;

                    draw->strokeRect(draw->user, bx - 1.0f, by - 1.0f, bw + 2.0f, bh + 2.0f, kColDim, 1.0f, 0.0f);
                    draw->strokeRect(draw->user, bx, by, bw, bh, col, 1.25f, 0.0f);

                    if (s.espShowNames && m.tag)
                        draw->drawText(draw->user, bx, by - 13.0f, 10.5f, col, m.tag);

                    char lbl[40];
                    if (m.armour > 0.5f) std::snprintf(lbl, sizeof(lbl), "%.0fm [A%.0f]", m.dist, m.armour);
                    else std::snprintf(lbl, sizeof(lbl), "%.0fm", m.dist);
                    draw->drawText(draw->user, bx, by + bh + 2.0f, 10.5f, kColText, lbl);

                    if (s.espSnaplines)
                        drawSnap(bx + bw * 0.5f, by + bh, { col.r, col.g, col.b, 0.78f }, 1.35f);
                }
            }

            if (s.espVehicles)
            {
                for (const auto& m : h.vehs)
                {
                    float sx = 0.0f, sy = 0.0f;
                    if (!WorldToScreen(h, { m.pos.x, m.pos.y, m.pos.z + 0.4f }, sw, sh, sx, sy)) continue;
                    const float sz = std::clamp(260.0f / (std::max)(8.0f, m.dist), 8.0f, 34.0f);
                    draw->strokeRect(draw->user, sx - sz * 0.5f, sy - sz * 0.5f, sz, sz, kColVeh, 1.25f, 0.0f);
                    char lbl[64];
                    const char* vn = (s.espShowNames && m.tag) ? m.tag : "VEH";
                    if (m.speed > 1.0f) std::snprintf(lbl, sizeof(lbl), "%s %.0fm (%.0f)", vn, m.dist, m.speed * 3.6f);
                    else std::snprintf(lbl, sizeof(lbl), "%s %.0fm", vn, m.dist);
                    draw->drawText(draw->user, sx - sz * 0.5f, sy + sz * 0.5f + 2.0f, 10.5f, kColVeh, lbl);
                    if (s.espSnaplines)
                        drawSnap(sx, sy + sz * 0.5f, { kColVeh.r, kColVeh.g, kColVeh.b, 0.55f }, 1.15f);
                }
            }

            if (s.espItems)
            {
                for (const auto& m : h.items)
                {
                    float sx = 0.0f, sy = 0.0f;
                    if (!WorldToScreen(h, m.pos, sw, sh, sx, sy)) continue;
                    draw->fillRect(draw->user, sx - 2.5f, sy - 2.5f, 5.0f, 5.0f, kColItem, 1.0f);
                    char lbl[64];
                    if (s.espShowNames && m.tag) std::snprintf(lbl, sizeof(lbl), "%s %.0fm", m.tag, m.dist);
                    else std::snprintf(lbl, sizeof(lbl), "%.0fm", m.dist);
                    draw->drawText(draw->user, sx + 5.0f, sy - 5.0f, 10.0f, kColItem, lbl);
                }
            }
        }

        bool QueryWaterSurface(Vec3 p, float& outZ)
        {
            float z = -9999.0f;
            if (WEATHER::GET_WATER_HEIGHT(p, &z) && std::isfinite(z) && z > -500.0f && z < 4000.0f)
            {
                outZ = z;
                return true;
            }
            if (WEATHER::GET_WATER_HEIGHT_NO_WAVES(p, &z) && std::isfinite(z) && z > -500.0f && z < 4000.0f)
            {
                outZ = z;
                return true;
            }
            return false;
        }

        struct ShotHit
        {
            bool   hasPoint = false;
            Vec3   pos{};
            Vec3   normal{ 0.0f, 0.0f, 1.0f };
            Vec3   camFwd{ 0.0f, 1.0f, 0.0f };
            Entity ent{};
        };

        bool IsProtagonistPed(Ped p);

        bool IsSafeChaosVehicle(Vehicle v, Vehicle myVeh);

        void WakePedRagdollForVelocity(Ped p, float upImpulse = 2.0f)
        {
            if (!p.valid() || !ENTITY::DOES_ENTITY_EXIST(p) || ENTITY::IS_ENTITY_DEAD(p)) return;
            if (!PED::IS_PED_RAGDOLL(p))
            {
                PED::SET_PED_CAN_RAGDOLL(p, true);
                PED::SET_PED_TO_RAGDOLL(p, 2500, 2500);
                ENTITY::APPLY_FORCE_TO_ENTITY(p, 3, { 0.0f, 0.0f, upImpulse }, { 0.0f, 0.0f, 0.0f }, 0, false, false, true, true, true);
            }
        }

        bool IsVehicleTrainOrRail(Vehicle v)
        {
            if (!v.valid()) return false;
            const uint64_t mdl = ENTITY::GET_ENTITY_MODEL(v);
            return mdl != 0ull && VEHICLE::IS_THIS_MODEL_A_TRAIN(mdl);
        }

        bool IsVehicleLandMotorized(Vehicle v)
        {
            if (!v.valid()) return false;
            const uint64_t mdl = ENTITY::GET_ENTITY_MODEL(v);
            if (mdl == 0ull) return false;
            if (VEHICLE::IS_THIS_MODEL_A_BOAT(mdl) || VEHICLE::IS_THIS_MODEL_A_HELI(mdl) ||
                VEHICLE::IS_THIS_MODEL_A_PLANE(mdl) || VEHICLE::IS_THIS_MODEL_A_TRAIN(mdl))
                return false;
            const int vc = VEHICLE::GET_VEHICLE_CLASS(v);
            return vc != 13 && vc != 14 && vc != 15 && vc != 16 && vc != 21;
        }

        bool ResolveShotPureNative(Ped ped, Vehicle veh, ShotHit& out, bool allowSkyFallback = false)
        {
            out = ShotHit{};
            const Vec3 camPos = CAMERA::GET_GAMEPLAY_CAM_COORD();
            const Vec3 camRot = CAMERA::GET_GAMEPLAY_CAM_ROT(2);
            if (!std::isfinite(camPos.x) || !std::isfinite(camRot.x))
                return false;

            const float cp = std::cos(camRot.x);
            out.camFwd = { -std::sin(camRot.z) * cp, std::cos(camRot.z) * cp, std::sin(camRot.x) };

            const Entity ign = veh.valid() ? Entity{ veh.lo, veh.hi } : Entity{ ped.lo, ped.hi };
            const Vec3 start{ camPos.x + out.camFwd.x * 1.2f, camPos.y + out.camFwd.y * 1.2f, camPos.z + out.camFwd.z * 1.2f };
            const Vec3 end{ camPos.x + out.camFwd.x * 260.0f, camPos.y + out.camFwd.y * 260.0f, camPos.z + out.camFwd.z * 260.0f };

            const int probe = SHAPETEST::START_EXPENSIVE_SYNCHRONOUS_SHAPE_TEST_LOS_PROBE(start, end, 31, ign, 7);
            if (probe != 0 && probe != -1)
            {
                int32_t hit = 0;
                alignas(16) float pos4[4]  = { 1e30f, 0.0f, 0.0f, 0.0f };
                alignas(16) float norm4[4] = { 0.0f, 0.0f, 1.0f, 0.0f };
                Entity hitEnt{};
                const int st = SHAPETEST::GET_SHAPE_TEST_RESULT(probe, &hit, pos4, norm4, &hitEnt, true);
                if (st == 2 && hit != 0 && pos4[0] < 1e29f && std::isfinite(pos4[0]) && std::isfinite(pos4[1]) && std::isfinite(pos4[2]))
                {
                    out.hasPoint = true;
                    out.pos      = { pos4[0], pos4[1], pos4[2] };
                    if (std::isfinite(norm4[0]) && std::isfinite(norm4[1]) && std::isfinite(norm4[2]))
                        out.normal = { norm4[0], norm4[1], norm4[2] };
                    if (hitEnt.valid() && hitEnt != ped && hitEnt != veh)
                        out.ent = hitEnt;
                }
            }

            if (!out.ent.valid())
            {
                Entity aimEnt{};
                if (PLAYER::GET_ENTITY_PLAYER_IS_FREE_AIMING_AT(0, &aimEnt) && aimEnt.valid() && aimEnt != ped && aimEnt != veh)
                {
                    out.ent = aimEnt;
                    if (!out.hasPoint)
                    {
                        const Vec3 ap = ENTITY::GET_ENTITY_COORDS(aimEnt);
                        if (std::isfinite(ap.x) && std::isfinite(ap.y) && std::isfinite(ap.z))
                        {
                            out.pos      = ap;
                            out.hasPoint = true;
                        }
                    }
                }
            }

            if (!out.ent.valid() && shviIsWorldPoolReady())
            {
                float bestCos = 0.9985f;
                Entity bestE{};
                Vec3 bestPos{};
                auto scanCone = [&](const ShviGuid* raw, int32_t cnt, float maxDist) {
                    for (int32_t i = 0; i < cnt; ++i)
                    {
                        const Entity e{ raw[i].lo, raw[i].hi };
                        if (!e.valid() || e == ped || e == veh) continue;
                        const Vec3 ep = ENTITY::GET_ENTITY_COORDS(e);
                        if (!std::isfinite(ep.x)) continue;
                        const float dx = ep.x - camPos.x, dy = ep.y - camPos.y, dz = (ep.z + 0.35f) - camPos.z;
                        const float d = std::sqrt(dx * dx + dy * dy + dz * dz);
                        if (d < 1.5f || d > maxDist) continue;
                        const float c = (dx * out.camFwd.x + dy * out.camFwd.y + dz * out.camFwd.z) / d;
                        if (c > bestCos) { bestCos = c; bestE = e; bestPos = ep; }
                    }
                };
                const ShviGuid* rawP = nullptr;
                scanCone(rawP, (std::min)(g_framePools.GetPeds(rawP), 160), 120.0f);
                const ShviGuid* rawV = nullptr;
                scanCone(rawV, (std::min)(g_framePools.GetVehs(rawV), 128), 160.0f);
                if (bestE.valid())
                {
                    out.ent = bestE;
                    if (!out.hasPoint) { out.pos = bestPos; out.hasPoint = true; }
                }
            }

            if (!out.hasPoint && allowSkyFallback)
            {
                out.pos      = { camPos.x + out.camFwd.x * 200.0f, camPos.y + out.camFwd.y * 200.0f, camPos.z + out.camFwd.z * 200.0f };
                out.hasPoint = true;
            }
            return out.hasPoint || out.ent.valid();
        }

        void HandleSpecialGun(const State& s, bool menuOpen, Ped ped, Vehicle veh)
        {
            const int mode = kSpecialGuns[std::clamp(s.specialGunMode, 0, kSpecialGunCount - 1)].modeId;
            if (mode <= 0 || menuOpen || !ped.valid()) return;
            if (g_gunCooldown > 0) { --g_gunCooldown; return; }
            if (!PED::IS_PED_SHOOTING(ped)) return;

            const bool skyOk = (mode == 8 || mode == 9 || mode == 14);
            ShotHit hit{};
            if (!ResolveShotPureNative(ped, veh, hit, skyOk))
                return;
            g_gunCooldown = (mode == 10) ? 20 : 8;

            const Entity mover = veh.valid() ? veh : ped;
            const Vec3 myPos = ENTITY::GET_ENTITY_COORDS(mover);
            const Vec3 camPos = CAMERA::GET_GAMEPLAY_CAM_COORD();
            const Vec3 muzzle{ myPos.x + hit.camFwd.x * 2.4f, myPos.y + hit.camFwd.y * 2.4f, myPos.z + (veh.valid() ? 1.1f : 0.65f) + hit.camFwd.z * 1.4f };
            switch (mode)
            {
            case 1:
                if (hit.hasPoint)
                {
                    const Vec3 dst{
                        hit.pos.x + hit.normal.x * 0.6f,
                        hit.pos.y + hit.normal.y * 0.6f,
                        hit.pos.z + (std::max)(0.6f, hit.normal.z * 1.0f)
                    };
                    ENTITY::SET_ENTITY_COORDS(mover, dst);
                    if (s.noclip) g_noclipPos = dst;
                }
                break;

            case 2:
                if (hit.hasPoint)
                {
                    const float dx = hit.pos.x - myPos.x, dy = hit.pos.y - myPos.y, dz = hit.pos.z - myPos.z;
                    if (dx * dx + dy * dy + dz * dz > 12.25f)
                        WORLD::ADD_OWNED_EXPLOSION(ped, hit.pos, 0, 1.0f);
                }
                break;

            case 3:
                if (hit.hasPoint)
                {
                    WEATHER::FORCE_LIGHTNING_FLASH_AT_COORDS(hit.pos);
                    const float dx = hit.pos.x - myPos.x, dy = hit.pos.y - myPos.y, dz = hit.pos.z - myPos.z;
                    if (dx * dx + dy * dy + dz * dz > 9.0f)
                        WORLD::ADD_OWNED_EXPLOSION(ped, hit.pos, 33, 1.0f, true, false, 0.25f);
                    if (hit.ent.valid() && ENTITY::IS_ENTITY_A_PED(hit.ent) && !ENTITY::IS_ENTITY_DEAD(hit.ent))
                        PED::APPLY_DAMAGE_TO_PED(hit.ent, 150, -1, ped);
                }
                break;

            case 4:
                if (hit.ent.valid())
                {
                    if (ENTITY::IS_ENTITY_A_PED(hit.ent))
                        WakePedRagdollForVelocity(hit.ent, 4.0f);
                    else
                        WORLD::ACTIVATE_PHYSICS(hit.ent);
                    const Vec3 impulse{ hit.camFwd.x * 48.0f, hit.camFwd.y * 48.0f, (std::max)(6.0f, hit.camFwd.z * 32.0f + 8.0f) };
                    ENTITY::APPLY_FORCE_TO_ENTITY(hit.ent, 1, impulse, { 0.0f, 0.0f, 0.0f }, 0, false, false, true, false, false);
                }
                break;

            case 5:
                if (hit.ent.valid())
                {
                    if (ENTITY::IS_ENTITY_A_PED(hit.ent))
                        WakePedRagdollForVelocity(hit.ent, 8.0f);
                    else
                        WORLD::ACTIVATE_PHYSICS(hit.ent);
                    ENTITY::SET_ENTITY_VELOCITY(hit.ent, { hit.camFwd.x * 8.0f, hit.camFwd.y * 8.0f, 45.0f });
                }
                break;

            case 6:
                if (hit.ent.valid())
                {
                    ENTITY::FREEZE_ENTITY_POSITION(hit.ent, true);
                    ENTITY::SET_ENTITY_VELOCITY(hit.ent, { 0.0f, 0.0f, 0.0f });
                }
                break;

            case 7:
                if (hit.hasPoint)
                {
                    const float dx = hit.pos.x - myPos.x, dy = hit.pos.y - myPos.y, dz = hit.pos.z - myPos.z;
                    if (dx * dx + dy * dy + dz * dz > 9.0f)
                        WORLD::ADD_OWNED_EXPLOSION(ped, hit.pos, 2, 1.0f, true, false, 0.0f);
                }
                break;

            case 8:
                if (hit.hasPoint)
                {
                    WEAPON::SHOOT_SINGLE_BULLET_BETWEEN_COORDS_IGNORE_ENTITY(
                        muzzle, hit.pos, 250, true, 0x81F9D8A3u, ped, true, 160.0f, false, ped, veh);
                }
                break;

            case 9:
                if (hit.hasPoint)
                {
                    WEAPON::SHOOT_SINGLE_BULLET_BETWEEN_COORDS_IGNORE_ENTITY(
                        muzzle, hit.pos, 200, true, 0xCCE1EA26u, ped, true, 90.0f, false, ped, veh);
                }
                break;

            case 10:
                if (hit.hasPoint)
                {
                    const float dx = hit.pos.x - myPos.x, dy = hit.pos.y - myPos.y, dz = hit.pos.z - myPos.z;
                    if (dx * dx + dy * dy + dz * dz > 36.0f)
                    {
                        constexpr float kOff[3][2] = { { 0.0f, 0.0f }, { 3.5f, -2.5f }, { -3.5f, 2.5f } };
                        for (int i = 0; i < 3; ++i)
                        {
                            const Vec3 sky{ hit.pos.x + kOff[i][0], hit.pos.y + kOff[i][1], hit.pos.z + 48.0f + i * 6.0f };
                            const Vec3 dst{ hit.pos.x + kOff[i][0], hit.pos.y + kOff[i][1], hit.pos.z };
                            WEAPON::SHOOT_SINGLE_BULLET_BETWEEN_COORDS_IGNORE_ENTITY(
                                sky, dst, 250, true, 0x81F9D8A3u, ped, true, 180.0f, false, ped, veh);
                        }
                    }
                }
                break;

            case 11:
                if (hit.ent.valid() && ENTITY::DOES_ENTITY_EXIST(hit.ent) && !ENTITY::IS_ENTITY_A_MISSION_ENTITY(hit.ent))
                {
                    ENTITY::SET_ENTITY_VISIBLE(hit.ent, false);
                    ENTITY::SET_ENTITY_COMPLETELY_DISABLE_COLLISION(hit.ent, false, false);
                }
                break;

            case 12:
                if (hit.ent.valid() && ENTITY::DOES_ENTITY_EXIST(hit.ent) && ENTITY::IS_ENTITY_A_PED(hit.ent))
                {
                    PED::RESURRECT_PED(hit.ent);
                    PED::REVIVE_INJURED_PED(hit.ent);
                    const int maxHp = ENTITY::GET_ENTITY_MAX_HEALTH(hit.ent);
                    ENTITY::SET_ENTITY_HEALTH(hit.ent, maxHp > 0 ? maxHp : 200);
                    PED::CLEAR_PED_TASKS_IMMEDIATELY(hit.ent);
                }
                break;

            case 13:
                if (hit.hasPoint)
                {
                    const float dx = hit.pos.x - myPos.x, dy = hit.pos.y - myPos.y, dz = hit.pos.z - myPos.z;
                    if (dx * dx + dy * dy + dz * dz > 16.0f)
                    {
                        const int tag = kExplosionTypes[std::clamp(s.explTypeIdx, 0, kExplosionTypeCount - 1)].tag;
                        WORLD::ADD_OWNED_EXPLOSION(ped, hit.pos, tag, 1.0f, true, false, 0.35f);
                    }
                }
                break;

            case 14:
                if (hit.hasPoint && shviIsWorldPoolReady())
                {
                    if (std::isfinite(myPos.x))
                    {
                        const ShviGuid* raw = nullptr;
                        const int32_t n = (std::min)(g_framePools.GetVehs(raw), 128);
                        Vehicle pick{};
                        float bestD2 = 120.0f * 120.0f;
                        for (int32_t i = 0; i < n; ++i)
                        {
                            const Vehicle cv{ raw[i].lo, raw[i].hi };
                            if (!IsSafeChaosVehicle(cv, veh)) continue;
                            const Vec3 vp = ENTITY::GET_ENTITY_COORDS(cv);
                            if (!std::isfinite(vp.x)) continue;
                            const float dx = vp.x - myPos.x, dy = vp.y - myPos.y, dz = vp.z - myPos.z;
                            const float d2 = dx * dx + dy * dy + dz * dz;
                            if (d2 > 25.0f && d2 < bestD2) { bestD2 = d2; pick = cv; }
                        }
                        if (pick.valid())
                        {
                            const Vec3 spawn{ camPos.x + hit.camFwd.x * 8.0f, camPos.y + hit.camFwd.y * 8.0f, camPos.z + hit.camFwd.z * 8.0f + 1.5f };
                            ENTITY::SET_ENTITY_COORDS_NO_OFFSET(pick, spawn, true, false, false);
                            WORLD::ACTIVATE_PHYSICS(pick);
                            ENTITY::SET_ENTITY_VELOCITY(pick, { hit.camFwd.x * 78.0f, hit.camFwd.y * 78.0f, hit.camFwd.z * 78.0f + 4.0f });
                        }
                    }
                }
                break;

            case 15:
                if (hit.ent.valid() && ENTITY::DOES_ENTITY_EXIST(hit.ent) && ENTITY::IS_ENTITY_A_PED(hit.ent))
                {
                    PED::EXPLODE_PED_HEAD(hit.ent, 0);
                }
                break;

            case 16:
                if (hit.ent.valid() && ENTITY::DOES_ENTITY_EXIST(hit.ent) && ENTITY::IS_ENTITY_A_PED(hit.ent))
                {
                    PED::TASK_KNOCKED_OUT(hit.ent, 15000, false);
                }
                break;

            case 17:
                if (hit.ent.valid() && ENTITY::DOES_ENTITY_EXIST(hit.ent) && ENTITY::IS_ENTITY_A_PED(hit.ent))
                {
                    WEAPON::SET_ALLOW_ANY_WEAPON_DROP(hit.ent, true);
                    Hash curW = 0;
                    if (WEAPON::GET_CURRENT_PED_WEAPON(hit.ent, &curW) && curW != 0)
                        WEAPON::SET_PED_DROPS_INVENTORY_WEAPON(hit.ent, curW);
                    WEAPON::MAKE_PED_DROP_WEAPON(hit.ent);
                    PED::TASK_HANDS_UP(hit.ent, 12000, ped, -1, false);
                }
                break;

            case 18:
                if (hit.ent.valid() && ENTITY::DOES_ENTITY_EXIST(hit.ent))
                {
                    ENTITY::SET_DISABLE_FRAG_DAMAGE(hit.ent, false);
                    if (ENTITY::IS_ENTITY_AN_OBJECT(hit.ent))
                    {
                        ENTITY::_SET_OBJECT_BREAK_SCALE(hit.ent, 3.0f);
                        ENTITY::_SET_OBJECT_BURN_LEVEL(hit.ent, 1.0f, false);
                    }
                    if (hit.hasPoint)
                        ENTITY::BREAK_ENTITY_GLASS(hit.ent, hit.pos, 4.0f, { hit.camFwd.x * 15.0f, hit.camFwd.y * 15.0f, hit.camFwd.z * 15.0f }, 0, true);
                }
                break;

            case 19:
                if (hit.ent.valid() && ENTITY::DOES_ENTITY_EXIST(hit.ent) && ENTITY::IS_ENTITY_A_PED(hit.ent))
                {
                    Hash curW = 0;
                    if (!WEAPON::GET_CURRENT_PED_WEAPON(ped, &curW) || curW == 0u) curW = 0x62FDA717u;
                    PED::_FORCE_PED_DEATH(hit.ent, ped, curW);
                    GRAPHICS::_ADD_BLOOD_POOLS_FOR_PED_WITH_PARAMS(hit.ent, 2.2f, 1.8f, 1.0f, 0);
                }
                break;

            case 20:
                if (hit.hasPoint)
                {
                    const float dx = hit.pos.x - myPos.x, dy = hit.pos.y - myPos.y, dz = hit.pos.z - myPos.z;
                    if (dx * dx + dy * dy + dz * dz > 12.25f)
                    {
                        const auto& vb = kVfxBlasts[std::clamp(s.vfxBlastIdx, 0, kVfxBlastCount - 1)];
                        WORLD::ADD_EXPLOSION_WITH_USER_VFX(hit.pos, vb.explType, vb.vfxHash, 1.0f, true, false, 0.3f);
                    }
                }
                break;

            case 21:
                if (hit.hasPoint)
                {
                    g_grappleActive = true;
                    g_grappleAnchor = hit.pos;
                    g_grappleEnt = (hit.ent.valid() && ENTITY::DOES_ENTITY_EXIST(hit.ent)) ? hit.ent : Entity{};
                    if (g_grappleEnt.valid())
                        g_grappleLocalOff = ENTITY::GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS(g_grappleEnt, hit.pos);
                    g_grappleTicks = 180;
                }
                break;

            default:
                break;
            }
        }

        void ApplyVehicleGod(Vehicle veh, bool on)
        {
            if (!veh.valid() || !ENTITY::DOES_ENTITY_EXIST(veh)) return;
            ENTITY::SET_ENTITY_INVINCIBLE(veh, on);
            VEHICLE::SET_VEHICLE_WHEELS_CAN_BREAK(veh, !on);
            VEHICLE::SET_VEHICLE_WHEELS_CAN_BREAK_OFF_WHEN_BLOW_UP(veh, !on);
            VEHICLE::SET_VEHICLE_TYRES_CAN_BURST(veh, !on);
        }

        bool IsBodyguard(Ped p)
        {
            return std::find(g_bodyguards.begin(), g_bodyguards.end(), p) != g_bodyguards.end();
        }

        bool IsSafeChaosVehicle(Vehicle v, Vehicle myVeh)
        {
            if (!v.valid() || v == myVeh || !ENTITY::DOES_ENTITY_EXIST(v)) return false;
            if (ENTITY::IS_ENTITY_A_MISSION_ENTITY(v)) return false;
            const uint64_t mdl = ENTITY::GET_ENTITY_MODEL(v);
            if (mdl != 0ull && VEHICLE::IS_THIS_MODEL_A_TRAIN(mdl)) return false;
            return true;
        }

        bool IsSafeChaosPed(Ped p, Ped myPed)
        {
            if (!p.valid() || p == myPed || !ENTITY::DOES_ENTITY_EXIST(p)) return false;
            if (ENTITY::IS_ENTITY_DEAD(p) || ENTITY::IS_ENTITY_A_MISSION_ENTITY(p)) return false;
            if (IsBodyguard(p) || IsProtagonistPed(p)) return false;
            if (!PED::IS_PED_HUMAN(p)) return false;
            return true;
        }

        void ReleaseGravityGunTarget()
        {
            if (g_tkTarget.valid() && ENTITY::DOES_ENTITY_EXIST(g_tkTarget))
                ENTITY::SET_ENTITY_HAS_GRAVITY(g_tkTarget, true);
            g_tkTarget = Entity{};
        }

        void TickGravityGun(bool enabled, bool menuOpen, Ped ped, Vehicle veh)
        {
            if (g_tkThrowCd > 0) --g_tkThrowCd;

            if (!enabled || menuOpen || !ped.valid() || veh.valid())
            {
                if (g_tkTarget.valid()) ReleaseGravityGunTarget();
                g_applied.gravityGun = enabled;
                return;
            }
            g_applied.gravityGun = true;

            if (!PLAYER::IS_PLAYER_FREE_AIMING(0))
            {
                if (g_tkTarget.valid()) ReleaseGravityGunTarget();
                return;
            }

            const Vec3 camPos = CAMERA::GET_GAMEPLAY_CAM_COORD();
            const Vec3 camRot = CAMERA::GET_GAMEPLAY_CAM_ROT(2);
            if (!std::isfinite(camPos.x) || !std::isfinite(camRot.x)) return;

            const float cp = std::cos(camRot.x);
            const Vec3 fwd{ -std::sin(camRot.z) * cp, std::cos(camRot.z) * cp, std::sin(camRot.x) };

            if (g_tkTarget.valid())
            {
                if (!ENTITY::DOES_ENTITY_EXIST(g_tkTarget) || ENTITY::IS_ENTITY_DEAD(g_tkTarget))
                    ReleaseGravityGunTarget();
            }

            if (!g_tkTarget.valid() && g_tkThrowCd == 0)
            {
                Entity cand{};
                if (PLAYER::GET_ENTITY_PLAYER_IS_FREE_AIMING_AT(0, &cand) && cand.valid() && cand != ped && cand != veh)
                {
                    g_tkTarget = cand;
                }
                else
                {
                    const Vec3 st{ camPos.x + fwd.x * 1.4f, camPos.y + fwd.y * 1.4f, camPos.z + fwd.z * 1.4f };
                    const Vec3 en{ camPos.x + fwd.x * 45.0f, camPos.y + fwd.y * 45.0f, camPos.z + fwd.z * 45.0f };
                    const int pr = SHAPETEST::START_EXPENSIVE_SYNCHRONOUS_SHAPE_TEST_LOS_PROBE(st, en, 30, ped, 7);
                    if (pr != 0 && pr != -1)
                    {
                        int32_t hit = 0;
                        alignas(16) float p4[4] = {};
                        alignas(16) float n4[4] = {};
                        Entity he{};
                        if (SHAPETEST::GET_SHAPE_TEST_RESULT(pr, &hit, p4, n4, &he, true) == 2 &&
                            hit != 0 && he.valid() && he != ped && he != veh)
                        {
                            g_tkTarget = he;
                        }
                    }
                }

                if (g_tkTarget.valid())
                {
                    const bool isVeh = ENTITY::IS_ENTITY_A_VEHICLE(g_tkTarget);
                    if (isVeh && !IsSafeChaosVehicle(g_tkTarget, veh))
                    {
                        g_tkTarget = Entity{};
                    }
                    else
                    {
                        g_tkHoldDist = isVeh ? 10.0f : 8.0f;
                        ENTITY::FREEZE_ENTITY_POSITION(g_tkTarget, false);
                        ENTITY::SET_ENTITY_HAS_GRAVITY(g_tkTarget, false);
                        if (ENTITY::IS_ENTITY_A_PED(g_tkTarget))
                            WakePedRagdollForVelocity(g_tkTarget, 3.0f);
                        else
                            WORLD::ACTIVATE_PHYSICS(g_tkTarget);
                    }
                }
            }

            if (!g_tkTarget.valid()) return;
            PLAYER::DISABLE_PLAYER_FIRING();

            if (PAD::GET_CONTROL_VALUE(0, 0x07CE1E61u) > 190)
            {
                const Entity launched = g_tkTarget;
                ReleaseGravityGunTarget();
                if (ENTITY::IS_ENTITY_A_PED(launched))
                    WakePedRagdollForVelocity(launched, 4.0f);
                else
                    WORLD::ACTIVATE_PHYSICS(launched);
                const Vec3 launchVel{ fwd.x * 45.0f, fwd.y * 45.0f, fwd.z * 45.0f + 5.0f };
                ENTITY::SET_ENTITY_VELOCITY(launched, launchVel);
                ENTITY::APPLY_FORCE_TO_ENTITY(launched, 1, { fwd.x * 32.0f, fwd.y * 32.0f, 6.0f }, { 0.0f, 0.0f, 0.0f }, 0, false, false, true, false, false);
                g_tkThrowCd = 20;
                return;
            }

            const Vec3 dst{ camPos.x + fwd.x * g_tkHoldDist, camPos.y + fwd.y * g_tkHoldDist, camPos.z + fwd.z * g_tkHoldDist };
            const Vec3 cur = ENTITY::GET_ENTITY_COORDS(g_tkTarget);
            if (!std::isfinite(cur.x)) { ReleaseGravityGunTarget(); return; }
            Vec3 vel{ (dst.x - cur.x) * 7.5f, (dst.y - cur.y) * 7.5f, (dst.z - cur.z) * 7.5f };
            const float mag = std::sqrt(vel.x * vel.x + vel.y * vel.y + vel.z * vel.z);
            if (mag > 35.0f)
            {
                const float k = 35.0f / mag;
                vel.x *= k; vel.y *= k; vel.z *= k;
            }
            ENTITY::SET_ENTITY_VELOCITY(g_tkTarget, vel);
        }

        void DetachAllTrackedEntities()
        {
            for (const Entity& e : g_attachedEnts)
            {
                if (e.valid() && ENTITY::DOES_ENTITY_EXIST(e) && ENTITY::IS_ENTITY_ATTACHED(e))
                    ENTITY::DETACH_ENTITY(e, true, true);
            }
            g_attachedEnts.clear();
        }

        void StopNpcRiot()
        {
            for (const Ped& p : g_riotPeds)
            {
                if (p.valid() && ENTITY::DOES_ENTITY_EXIST(p) && !ENTITY::IS_ENTITY_DEAD(p))
                {
                    PED::SET_PED_COMBAT_ATTRIBUTES(p, 7, false);
                    PED::SET_PED_COMBAT_ATTRIBUTES(p, 43, false);
                    PED::SET_PED_COMBAT_ATTRIBUTES(p, 8, true);
                    PED::CLEAR_PED_TASKS(p, false);
                }
            }
            g_riotPeds.clear();
            g_riotTicks = 0;
            g_applied.npcRiot = false;
        }

        void TickNpcRiot(bool enabled, Ped ped)
        {
            if (!enabled)
            {
                if (g_applied.npcRiot) StopNpcRiot();
                return;
            }
            g_applied.npcRiot = true;
            if (!ped.valid() || !shviIsWorldPoolReady()) return;
            if (g_riotTicks > 0) { --g_riotTicks; return; }
            g_riotTicks = 60;

            const Vec3 myPos = ENTITY::GET_ENTITY_COORDS(ped);
            const ShviGuid* raw = nullptr;
            const int32_t n = (std::min)(g_framePools.GetPeds(raw), 192);
            std::vector<Ped> fighters;
            fighters.reserve(14);
            for (int32_t i = 0; i < n && fighters.size() < 14; ++i)
            {
                const Ped p{ raw[i].lo, raw[i].hi };
                if (!IsSafeChaosPed(p, ped) || PED::IS_PED_IN_ANY_VEHICLE(p)) continue;
                const Vec3 pos = ENTITY::GET_ENTITY_COORDS(p);
                const float dx = pos.x - myPos.x, dy = pos.y - myPos.y, dz = pos.z - myPos.z;
                if (dx * dx + dy * dy + dz * dz <= 45.0f * 45.0f)
                    fighters.push_back(p);
            }
            if (fighters.size() < 2) return;
            for (size_t i = 0; i < fighters.size(); ++i)
            {
                const Ped a = fighters[i];
                const Ped b = fighters[(i + 1) % fighters.size()];
                PED::SET_PED_COMBAT_ATTRIBUTES(a, 7, true);
                PED::SET_PED_COMBAT_ATTRIBUTES(a, 43, true);
                PED::SET_PED_COMBAT_ATTRIBUTES(a, 23, true);
                PED::SET_PED_COMBAT_ATTRIBUTES(a, 8, false);
                PED::TASK_COMBAT_PED(a, b, 0, 16, 0, 0);
                if (std::find(g_riotPeds.begin(), g_riotPeds.end(), a) == g_riotPeds.end() && g_riotPeds.size() < 64)
                    g_riotPeds.push_back(a);
            }
        }

        void StopWorldZeroG()
        {
            for (const Entity& e : g_zeroGEnts)
            {
                if (e.valid() && ENTITY::DOES_ENTITY_EXIST(e))
                    ENTITY::SET_ENTITY_HAS_GRAVITY(e, true);
            }
            g_zeroGEnts.clear();
            g_zeroGTicks = 0;
            g_applied.worldZeroG = false;
        }

        void TickWorldZeroG(bool enabled, Ped ped, Vehicle veh)
        {
            if (!enabled)
            {
                if (g_applied.worldZeroG) StopWorldZeroG();
                return;
            }
            g_applied.worldZeroG = true;
            if (!ped.valid() || !shviIsWorldPoolReady()) return;
            if (g_zeroGTicks > 0) { --g_zeroGTicks; return; }
            g_zeroGTicks = 10;

            const Vec3 myPos = ENTITY::GET_ENTITY_COORDS(ped);
            int added = 0;

            const ShviGuid* rawVehs = nullptr;
            const int32_t nv = (std::min)(g_framePools.GetVehs(rawVehs), 128);
            for (int32_t i = 0; i < nv && added < 16 && g_zeroGEnts.size() < 96; ++i)
            {
                const Vehicle v{ rawVehs[i].lo, rawVehs[i].hi };
                if (!IsSafeChaosVehicle(v, veh)) continue;
                const Vec3 p = ENTITY::GET_ENTITY_COORDS(v);
                if (!std::isfinite(p.x)) continue;
                const float dx = p.x - myPos.x, dy = p.y - myPos.y, dz = p.z - myPos.z;
                if (dx * dx + dy * dy + dz * dz > 65.0f * 65.0f) continue;
                ENTITY::SET_ENTITY_HAS_GRAVITY(v, false);
                WORLD::ACTIVATE_PHYSICS(v);
                if (std::find(g_zeroGEnts.begin(), g_zeroGEnts.end(), v) == g_zeroGEnts.end())
                {
                    Vec3 vel = ENTITY::GET_ENTITY_SPEED_VECTOR(v, false);
                    vel.z = (std::max)(vel.z, 2.2f);
                    ENTITY::SET_ENTITY_VELOCITY(v, vel);
                    g_zeroGEnts.push_back(v);
                    ++added;
                }
            }

            const ShviGuid* rawPeds = nullptr;
            const int32_t np = (std::min)(g_framePools.GetPeds(rawPeds), 192);
            for (int32_t i = 0; i < np && added < 20 && g_zeroGEnts.size() < 96; ++i)
            {
                const Ped c{ rawPeds[i].lo, rawPeds[i].hi };
                if (!IsSafeChaosPed(c, ped) || PED::IS_PED_IN_ANY_VEHICLE(c)) continue;
                const Vec3 p = ENTITY::GET_ENTITY_COORDS(c);
                if (!std::isfinite(p.x)) continue;
                const float dx = p.x - myPos.x, dy = p.y - myPos.y, dz = p.z - myPos.z;
                if (dx * dx + dy * dy + dz * dz > 55.0f * 55.0f) continue;
                ENTITY::SET_ENTITY_HAS_GRAVITY(c, false);
                if (std::find(g_zeroGEnts.begin(), g_zeroGEnts.end(), c) == g_zeroGEnts.end())
                {
                    WakePedRagdollForVelocity(c, 3.0f);
                    ENTITY::SET_ENTITY_VELOCITY(c, { 0.0f, 0.0f, 2.4f });
                    g_zeroGEnts.push_back(c);
                    ++added;
                }
            }
        }

        void StopWorldFreeze()
        {
            for (const Entity& e : g_frozenEnts)
            {
                if (e.valid() && ENTITY::DOES_ENTITY_EXIST(e))
                    ENTITY::FREEZE_ENTITY_POSITION(e, false);
            }
            g_frozenEnts.clear();
            g_freezeTicks = 0;
            g_applied.worldFreeze = false;
        }

        void TickWorldFreeze(bool enabled, Ped ped, Vehicle veh)
        {
            if (!enabled)
            {
                if (g_applied.worldFreeze) StopWorldFreeze();
                return;
            }
            g_applied.worldFreeze = true;
            if (!ped.valid() || !shviIsWorldPoolReady()) return;
            if (g_freezeTicks > 0) { --g_freezeTicks; return; }
            g_freezeTicks = 10;

            const Vec3 myPos = ENTITY::GET_ENTITY_COORDS(ped);
            int added = 0;

            const ShviGuid* rawVehs = nullptr;
            const int32_t nv = (std::min)(g_framePools.GetVehs(rawVehs), 128);
            for (int32_t i = 0; i < nv && added < 16 && g_frozenEnts.size() < 128; ++i)
            {
                const Vehicle v{ rawVehs[i].lo, rawVehs[i].hi };
                if (!IsSafeChaosVehicle(v, veh)) continue;
                const int vc = VEHICLE::GET_VEHICLE_CLASS(v);
                if (vc == 11 || vc == 14 || vc == 21) continue;
                if (std::find(g_frozenEnts.begin(), g_frozenEnts.end(), v) != g_frozenEnts.end()) continue;
                const Vec3 p = ENTITY::GET_ENTITY_COORDS(v);
                const float dx = p.x - myPos.x, dy = p.y - myPos.y, dz = p.z - myPos.z;
                if (dx * dx + dy * dy + dz * dz > 75.0f * 75.0f) continue;
                ENTITY::FREEZE_ENTITY_POSITION(v, true);
                ENTITY::SET_ENTITY_VELOCITY(v, { 0.0f, 0.0f, 0.0f });
                g_frozenEnts.push_back(v);
                ++added;
            }

            const ShviGuid* rawPeds = nullptr;
            const int32_t np = (std::min)(g_framePools.GetPeds(rawPeds), 192);
            for (int32_t i = 0; i < np && added < 16 && g_frozenEnts.size() < 128; ++i)
            {
                const Ped c{ rawPeds[i].lo, rawPeds[i].hi };
                if (!IsSafeChaosPed(c, ped)) continue;
                if (ENTITY::IS_ENTITY_IN_AIR(c)) continue;
                if (std::find(g_frozenEnts.begin(), g_frozenEnts.end(), c) != g_frozenEnts.end()) continue;
                const Vec3 p = ENTITY::GET_ENTITY_COORDS(c);
                const float dx = p.x - myPos.x, dy = p.y - myPos.y, dz = p.z - myPos.z;
                if (dx * dx + dy * dy + dz * dz > 65.0f * 65.0f) continue;
                ENTITY::FREEZE_ENTITY_POSITION(c, true);
                ENTITY::SET_ENTITY_VELOCITY(c, { 0.0f, 0.0f, 0.0f });
                g_frozenEnts.push_back(c);
                ++added;
            }
        }

        void StopNpcDance()
        {
            constexpr uint32_t kDanceM = 0xFEDE5FB8u;
            constexpr uint32_t kDanceF = 0x8675E147u;
            for (const Ped& p : g_dancePeds)
            {
                if (p.valid() && ENTITY::DOES_ENTITY_EXIST(p) && !ENTITY::IS_ENTITY_DEAD(p))
                {
                    PED::STOP_ANIM_TASK(p, PED::IS_PED_MALE(p) ? kDanceM : kDanceF, kClipBase, 0.25f);
                    PED::CLEAR_PED_TASKS(p, false);
                }
            }
            g_dancePeds.clear();
            if (g_danceDictReqM) { STREAMING::REMOVE_ANIM_DICT(kDanceM); g_danceDictReqM = false; }
            if (g_danceDictReqF) { STREAMING::REMOVE_ANIM_DICT(kDanceF); g_danceDictReqF = false; }
            g_danceTicks = 0;
            g_applied.npcDance = false;
        }

        void TickNpcDance(bool enabled, Ped ped)
        {
            constexpr uint32_t kDanceM = 0xFEDE5FB8u;
            constexpr uint32_t kDanceF = 0x8675E147u;
            if (!enabled)
            {
                if (g_applied.npcDance) StopNpcDance();
                return;
            }
            g_applied.npcDance = true;
            if (!ped.valid() || !shviIsWorldPoolReady()) return;

            if (g_danceTicks > 0) { --g_danceTicks; return; }
            g_danceTicks = 20;

            const bool mExists = STREAMING::DOES_ANIM_DICT_EXIST(kDanceM);
            const bool fExists = STREAMING::DOES_ANIM_DICT_EXIST(kDanceF);
            if (!mExists && !fExists) return;
            if (mExists && !g_danceDictReqM) { STREAMING::REQUEST_ANIM_DICT(kDanceM); g_danceDictReqM = true; }
            if (fExists && !g_danceDictReqF) { STREAMING::REQUEST_ANIM_DICT(kDanceF); g_danceDictReqF = true; }

            const Vec3 myPos = ENTITY::GET_ENTITY_COORDS(ped);
            const ShviGuid* raw = nullptr;
            const int32_t n = (std::min)(g_framePools.GetPeds(raw), 192);
            int started = 0;
            for (int32_t i = 0; i < n && started < 8 && g_dancePeds.size() < 32; ++i)
            {
                const Ped c{ raw[i].lo, raw[i].hi };
                if (!IsSafeChaosPed(c, ped) || PED::IS_PED_IN_ANY_VEHICLE(c)) continue;
                const Vec3 p = ENTITY::GET_ENTITY_COORDS(c);
                const float dx = p.x - myPos.x, dy = p.y - myPos.y, dz = p.z - myPos.z;
                if (dx * dx + dy * dy + dz * dz > 45.0f * 45.0f) continue;

                const bool isMale = PED::IS_PED_MALE(c);
                const uint32_t dict = (isMale && mExists) ? kDanceM : (fExists ? kDanceF : kDanceM);
                if (!STREAMING::HAS_ANIM_DICT_LOADED(dict))
                    continue;
                if (std::find(g_dancePeds.begin(), g_dancePeds.end(), c) != g_dancePeds.end()) continue;
                PED::TASK_PLAY_ANIM(c, dict, kClipBase, 0.25f, 0.25f, -1, 1ull);
                g_dancePeds.push_back(c);
                ++started;
            }
        }

        void TickRagdollWaveQueue()
        {
            int popped = 0;
            while (!g_ragdollQueue.empty() && popped < 5)
            {
                const Ped p = g_ragdollQueue.back();
                g_ragdollQueue.pop_back();
                if (p.valid() && ENTITY::DOES_ENTITY_EXIST(p) && !ENTITY::IS_ENTITY_DEAD(p) && !PED::IS_PED_RAGDOLL(p))
                {
                    PED::SET_PED_TO_RAGDOLL(p, 2500, 2500);
                    ++popped;
                }
            }
        }

        void TickExplosiveMelee(bool enabled, Ped ped, Vehicle veh)
        {
            if (g_explMeleeCd > 0) --g_explMeleeCd;
            if (!enabled || !ped.valid() || veh.valid() || !shviIsWorldPoolReady()) return;
            if (g_explMeleeCd > 0) return;
            if (!PED::IS_PED_PERFORMING_MELEE_ACTION(ped) && !PED::IS_PED_IN_MELEE_COMBAT(ped)) return;

            const Vec3 myPos = ENTITY::GET_ENTITY_COORDS(ped);
            const ShviGuid* raw = nullptr;
            const int32_t np = (std::min)(g_framePools.GetPeds(raw), 128);
            for (int32_t i = 0; i < np; ++i)
            {
                const Ped c{ raw[i].lo, raw[i].hi };
                if (!c.valid() || c == ped || !ENTITY::DOES_ENTITY_EXIST(c)) continue;
                const Vec3 p = ENTITY::GET_ENTITY_COORDS(c);
                const float dx = p.x - myPos.x, dy = p.y - myPos.y, dz = p.z - myPos.z;
                if (dx * dx + dy * dy + dz * dz > 20.25f) continue;
                if (ENTITY::HAS_ENTITY_BEEN_DAMAGED_BY_ENTITY(c, ped, true, true))
                {
                    ENTITY::CLEAR_ENTITY_LAST_DAMAGE_ENTITY(c);
                    const float len = (std::max)(0.1f, std::sqrt(dx * dx + dy * dy));
                    const Vec3 blast{ p.x + (dx / len) * 0.45f, p.y + (dy / len) * 0.45f, p.z + 0.35f };
                    WORLD::ADD_OWNED_EXPLOSION(ped, blast, 0, 1.0f, true, false, 0.35f);
                    g_explMeleeCd = 15;
                    return;
                }
            }
        }

        void TickRapidFire(bool enabled, Ped ped, Vehicle veh)
        {
            if (g_rapidCd > 0) --g_rapidCd;
            if (!enabled || !ped.valid() || g_rapidCd > 0) return;
            if (!PED::IS_PED_SHOOTING(ped)) return;

            Hash wpn = 0;
            if (!WEAPON::GET_CURRENT_PED_WEAPON(ped, &wpn) || wpn == 0u || WEAPON::IS_WEAPON_MELEE_WEAPON(wpn))
                return;

            ShotHit hit{};
            if (!ResolveShotPureNative(ped, veh, hit) || !hit.hasPoint) return;

            const Vec3 camPos = CAMERA::GET_GAMEPLAY_CAM_COORD();
            const Vec3 start{ camPos.x + hit.camFwd.x * 1.6f, camPos.y + hit.camFwd.y * 1.6f, camPos.z + hit.camFwd.z * 1.6f };
            WEAPON::SHOOT_SINGLE_BULLET_BETWEEN_COORDS_IGNORE_ENTITY(
                start, hit.pos, 45, true, wpn, ped, true, 240.0f, false, ped, veh);
            g_rapidCd = 2;
        }

        void TickTornadoVortex(bool enabled, Ped ped, Vehicle veh)
        {
            if (!enabled || !ped.valid() || !shviIsWorldPoolReady()) return;
            if (++g_vortexTicks < 2) return;
            g_vortexTicks = 0;

            const Entity mover = veh.valid() ? veh : ped;
            const Vec3 mp  = ENTITY::GET_ENTITY_COORDS(mover);
            if (!std::isfinite(mp.x)) return;
            Vec3 fwd = ENTITY::GET_ENTITY_FORWARD_VECTOR(mover);
            const Vec3 camRot = CAMERA::GET_GAMEPLAY_CAM_ROT(2);
            if (std::isfinite(camRot.z))
                fwd = { -std::sin(camRot.z), std::cos(camRot.z), 0.0f };
            const Vec3 eye{ mp.x + fwd.x * 18.0f, mp.y + fwd.y * 18.0f, mp.z + 3.5f };

            struct VortexCand { Entity e; Vec3 pos; float d2; };
            std::vector<VortexCand> vCands;
            vCands.reserve(32);
            const ShviGuid* rawVehs = nullptr;
            const int32_t nv = (std::min)(g_framePools.GetVehs(rawVehs), 160);
            for (int32_t i = 0; i < nv; ++i)
            {
                const Vehicle v{ rawVehs[i].lo, rawVehs[i].hi };
                if (!IsSafeChaosVehicle(v, veh)) continue;
                const Vec3 p = ENTITY::GET_ENTITY_COORDS(v);
                if (!std::isfinite(p.x)) continue;
                const float dx = eye.x - p.x, dy = eye.y - p.y, dz = eye.z - p.z;
                const float d2 = dx * dx + dy * dy + dz * dz;
                if (d2 <= 65.0f * 65.0f && d2 >= 0.16f)
                    vCands.push_back({ v, p, d2 });
            }
            if (vCands.size() > 16)
            {
                std::partial_sort(vCands.begin(), vCands.begin() + 16, vCands.end(),
                    [](const VortexCand& a, const VortexCand& b) { return a.d2 < b.d2; });
                vCands.resize(16);
            }
            for (const auto& vc : vCands)
            {
                const float dx = eye.x - vc.pos.x, dy = eye.y - vc.pos.y, dz = eye.z - vc.pos.z;
                const float hd = std::sqrt(dx * dx + dy * dy);
                const float invH = hd > 0.25f ? (1.0f / hd) : 0.0f;
                const float rx = dx * invH, ry = dy * invH;
                const float tx = -ry, ty = rx;
                const float pullSpd  = std::clamp(hd * 0.95f + 6.0f, 6.0f, 26.0f);
                const float swirlSpd = std::clamp(11.0f - hd * 0.12f, 4.0f, 12.0f);
                const float liftSpd  = std::clamp(dz * 1.4f + 1.8f, -6.0f, 12.0f);
                WORLD::ACTIVATE_PHYSICS(vc.e);
                ENTITY::SET_ENTITY_VELOCITY(vc.e, { rx * pullSpd + tx * swirlSpd, ry * pullSpd + ty * swirlSpd, liftSpd });
            }

            std::vector<VortexCand> pCands;
            pCands.reserve(32);
            const ShviGuid* rawPeds = nullptr;
            const int32_t np = (std::min)(g_framePools.GetPeds(rawPeds), 192);
            for (int32_t i = 0; i < np; ++i)
            {
                const Ped c{ rawPeds[i].lo, rawPeds[i].hi };
                if (!IsSafeChaosPed(c, ped) || PED::IS_PED_IN_ANY_VEHICLE(c)) continue;
                const Vec3 p = ENTITY::GET_ENTITY_COORDS(c);
                if (!std::isfinite(p.x)) continue;
                const float dx = eye.x - p.x, dy = eye.y - p.y, dz = eye.z - p.z;
                const float d2 = dx * dx + dy * dy + dz * dz;
                if (d2 <= 50.0f * 50.0f && d2 >= 0.16f)
                    pCands.push_back({ c, p, d2 });
            }
            if (pCands.size() > 16)
            {
                std::partial_sort(pCands.begin(), pCands.begin() + 16, pCands.end(),
                    [](const VortexCand& a, const VortexCand& b) { return a.d2 < b.d2; });
                pCands.resize(16);
            }
            for (const auto& pc : pCands)
            {
                const float dx = eye.x - pc.pos.x, dy = eye.y - pc.pos.y, dz = eye.z - pc.pos.z;
                const float hd = std::sqrt(dx * dx + dy * dy);
                const float invH = hd > 0.25f ? (1.0f / hd) : 0.0f;
                const float rx = dx * invH, ry = dy * invH;
                const float tx = -ry, ty = rx;
                const float pullSpd  = std::clamp(hd * 0.90f + 5.5f, 5.5f, 22.0f);
                const float swirlSpd = std::clamp(10.0f - hd * 0.10f, 3.5f, 11.0f);
                const float liftSpd  = std::clamp(dz * 1.3f + 2.2f, -5.0f, 12.0f);
                WakePedRagdollForVelocity(pc.e, 3.5f);
                ENTITY::SET_ENTITY_VELOCITY(pc.e, { rx * pullSpd + tx * swirlSpd, ry * pullSpd + ty * swirlSpd, liftSpd });
            }
        }

        void TickIceCorpses(bool enabled, Ped ped)
        {
            if (!enabled || !ped.valid() || !shviIsWorldPoolReady()) return;
            if (++g_iceTicks < 30) return;
            g_iceTicks = 0;
            const ShviGuid* raw = nullptr;
            const int32_t n = (std::min)(g_framePools.GetPeds(raw), 128);
            for (int32_t i = 0; i < n; ++i)
            {
                const Ped c{ raw[i].lo, raw[i].hi };
                if (!c.valid() || c == ped || !ENTITY::DOES_ENTITY_EXIST(c)) continue;
                if (ENTITY::IS_ENTITY_DEAD(c) || PED::IS_PED_RAGDOLL(c))
                    PED::SET_CORPSE_RAGDOLL_FRICTION(c, 0.02f);
            }
        }

        bool IsValidDirectPlayerGroup(Guid grp)
        {
            return grp.valid() &&
                   (static_cast<uint32_t>(grp.lo) < 0x20u) &&
                   ((static_cast<uint32_t>(grp.hi >> 32) & 0xFFFF0000u) == 0x50000u);
        }

        bool IsProtagonistPed(Ped p)
        {
            if (!p.valid()) return false;
            if (PED::IS_PED_A_PLAYER(p)) return true;
            const uint64_t m = ENTITY::GET_ENTITY_MODEL(p);
            return m == 0x6B13B6B43F959856ull || m == 0xFBF1DAE41545B75Dull;
        }

        bool IsGangHash(uint32_t h)
        {
            for (uint32_t g : kGangHashes)
                if (g == h) return true;
            return false;
        }

        void SafeWarpTo(Entity mover, Vehicle veh, Vec3 dst, bool exactZ)
        {
            if (!mover.valid()) return;
            WORLD::REQUEST_COLLISION_AT_COORD(dst);
            WORLD::SET_HD_AREA(dst, 70.0f);
            g_hdAreaTicks = 180;
            bool needGroundStream = false;
            if (!exactZ && std::fabs(dst.z) < 0.05f)
            {
                float gz = 25.0f;
                alignas(16) float norm4[4] = {};
                if (WORLD::GET_GROUND_Z_FOR_3D_COORD({ dst.x, dst.y, 700.0f }, 1, &gz) == 2 && std::isfinite(gz))
                    dst.z = gz + 1.0f;
                else if (WORLD::GET_GROUND_Z_AND_NORMAL_FOR_3D_COORD({ dst.x, dst.y, 700.0f }, &gz, norm4) && std::isfinite(gz))
                    dst.z = gz + 1.0f;
                else
                {
                    dst.z = 80.0f;
                    needGroundStream = true;
                }
            }
            const Vec3 finalPos{ dst.x, dst.y, dst.z + (exactZ ? 0.35f : 0.5f) };
            ENTITY::SET_ENTITY_COORDS_NO_OFFSET(mover, finalPos, true, false, false);
            ENTITY::SET_ENTITY_VELOCITY(mover, { 0.0f, 0.0f, 0.0f });
            if (g_applied.noclip) g_noclipPos = finalPos;
            if (needGroundStream)
            {
                g_pendingGroundWarp = true;
                g_pendingWarpXy     = dst;
                g_pendingWarpTicks  = 45;
            }
            else if (veh.valid() && !exactZ)
            {
                VEHICLE::SET_VEHICLE_ON_GROUND_PROPERLY(veh);
            }
        }

        void ConfigureBodyguard(Ped best, Ped leader, Guid grp, const State& s)
        {
            const Hash myRel = PED::GET_PED_RELATIONSHIP_GROUP_HASH(leader);
            PED::SET_PED_RELATIONSHIP_GROUP_HASH(best, myRel ? myRel : 0xA448EF1Cu);
            PED::SET_PED_CONFIG_FLAG(best, 222, true);
            PED::SET_PED_CONFIG_FLAG(best, 724, true);
            PED::SET_PED_CONFIG_FLAG(best, 183, false);
            PED::SET_PED_CONFIG_FLAG(best, 33, false);
            PED::SET_PED_CONFIG_FLAG(best, 223, false);
            PED::SET_PED_CONFIG_FLAG(best, 41, false);
            PED::SET_PED_AS_GROUP_MEMBER(best, grp);
            PED::SET_GROUP_FORMATION(grp, std::clamp(s.bgFormation, 0, 3));
            PED::SET_GROUP_SEPARATION_RANGE(grp, 75.0f);
            PED::SET_PED_CAN_TELEPORT_TO_GROUP_LEADER(best, grp, true);
            PED::SET_PED_COMBAT_ABILITY(best, 2);
            PED::SET_PED_COMBAT_MOVEMENT(best, 2);
            PED::SET_PED_COMBAT_RANGE(best, 3);
            PED::SET_PED_ACCURACY(best, 100);
            PED::SET_PED_COMBAT_ATTRIBUTES(best, 6, true);
            PED::SET_PED_COMBAT_ATTRIBUTES(best, 7, true);
            PED::SET_PED_COMBAT_ATTRIBUTES(best, 8, false);
            PED::SET_PED_COMBAT_ATTRIBUTES(best, 23, true);
            PED::SET_PED_COMBAT_ATTRIBUTES(best, 36, true);
            PED::SET_PED_COMBAT_ATTRIBUTES(best, 43, true);
            PED::SET_PED_COMBAT_ATTRIBUTES(best, 61, true);
            PED::SET_PED_COMBAT_ATTRIBUTES(best, 79, true);
            PED::SET_PED_COMBAT_ATTRIBUTES(best, 102, true);
            ENTITY::SET_ENTITY_INVINCIBLE(best, s.bgGodMode);
            ENTITY::SET_ENTITY_CAN_BE_DAMAGED_BY_RELATIONSHIP_GROUP(best, !s.bgGodMode, myRel ? myRel : 0x6F0783F5u);
            const auto& kit = kLoadouts[std::clamp(s.bgLoadoutIdx, 0, kLoadoutCount - 1)];
            WEAPON::GIVE_WEAPON_COLLECTION_TO_PED(best, kit.hash);
        }

        void StopFriendlyGangs()
        {
            for (const Ped& p : g_friendlyGangPeds)
            {
                if (p.valid() && ENTITY::DOES_ENTITY_EXIST(p))
                {
                    const Hash defRel = PED::GET_PED_RELATIONSHIP_GROUP_DEFAULT_HASH(p);
                    if (defRel != 0u && defRel != 0x252FF97Du)
                        PED::SET_PED_RELATIONSHIP_GROUP_HASH(p, defRel);
                }
            }
            g_friendlyGangPeds.clear();
            g_gangTicks = 0;
            g_applied.friendlyGangs = false;
        }

        void TickFriendlyGangs(bool enabled, Ped ped)
        {
            if (!enabled) { if (g_applied.friendlyGangs) StopFriendlyGangs(); return; }
            g_applied.friendlyGangs = true;
            if (!ped.valid() || !shviIsWorldPoolReady()) return;
            if (g_gangTicks > 0) { --g_gangTicks; return; }
            g_gangTicks = 25;

            const Vec3 myPos = ENTITY::GET_ENTITY_COORDS(ped);
            const ShviGuid* raw = nullptr;
            const int32_t n = (std::min)(g_framePools.GetPeds(raw), 192);
            for (int32_t i = 0; i < n && g_friendlyGangPeds.size() < 96; ++i)
            {
                const Ped c{ raw[i].lo, raw[i].hi };
                if (!IsSafeChaosPed(c, ped) || IsProtagonistPed(c)) continue;
                const Vec3 p = ENTITY::GET_ENTITY_COORDS(c);
                const float dx = p.x - myPos.x, dy = p.y - myPos.y, dz = p.z - myPos.z;
                if (dx * dx + dy * dy + dz * dz > 85.0f * 85.0f) continue;
                const Hash rel = PED::GET_PED_RELATIONSHIP_GROUP_HASH(c);
                if (IsGangHash(rel) || PED::GET_RELATIONSHIP_BETWEEN_PEDS(c, ped) >= 4)
                {
                    PED::SET_PED_CONFIG_FLAG(c, 183, false);
                    PED::SET_PED_RELATIONSHIP_GROUP_HASH(c, 0xA448EF1Cu);
                    if (std::find(g_friendlyGangPeds.begin(), g_friendlyGangPeds.end(), c) == g_friendlyGangPeds.end())
                        g_friendlyGangPeds.push_back(c);
                }
            }
        }

        void StopGangWars()
        {
            for (const Ped& p : g_gangWarPeds)
            {
                if (p.valid() && ENTITY::DOES_ENTITY_EXIST(p) && !ENTITY::IS_ENTITY_DEAD(p))
                {
                    const Hash defRel = PED::GET_PED_RELATIONSHIP_GROUP_DEFAULT_HASH(p);
                    if (defRel != 0u && defRel != 0x252FF97Du)
                        PED::SET_PED_RELATIONSHIP_GROUP_HASH(p, defRel);
                    PED::CLEAR_PED_TASKS(p, false);
                }
            }
            g_gangWarPeds.clear();
            g_gangWarTicks = 0;
            g_applied.gangWars = false;
        }

        void TickGangWars(bool enabled, Ped ped)
        {
            if (!enabled) { if (g_applied.gangWars) StopGangWars(); return; }
            g_applied.gangWars = true;
            if (!ped.valid() || !shviIsWorldPoolReady()) return;
            if (g_gangWarTicks > 0) { --g_gangWarTicks; return; }
            g_gangWarTicks = 75;

            const Vec3 myPos = ENTITY::GET_ENTITY_COORDS(ped);
            const ShviGuid* raw = nullptr;
            const int32_t n = (std::min)(g_framePools.GetPeds(raw), 192);
            std::vector<Ped> teamA, teamB;
            for (int32_t i = 0; i < n && (teamA.size() + teamB.size()) < 16; ++i)
            {
                const Ped c{ raw[i].lo, raw[i].hi };
                if (!IsSafeChaosPed(c, ped) || IsProtagonistPed(c) || PED::IS_PED_IN_ANY_VEHICLE(c)) continue;
                const Vec3 p = ENTITY::GET_ENTITY_COORDS(c);
                const float dx = p.x - myPos.x, dy = p.y - myPos.y, dz = p.z - myPos.z;
                if (dx * dx + dy * dy + dz * dz > 55.0f * 55.0f) continue;
                const Hash curRel = PED::GET_PED_RELATIONSHIP_GROUP_HASH(c);
                bool toA = (teamA.size() <= teamB.size());
                if (curRel == 0xA448EF1Cu) toA = true;
                else if (curRel == 0x04D873A7u) toA = false;
                PED::SET_PED_RELATIONSHIP_GROUP_HASH(c, toA ? 0xA448EF1Cu : 0x04D873A7u);
                PED::SET_PED_COMBAT_ATTRIBUTES(c, 7, true);
                PED::SET_PED_COMBAT_ATTRIBUTES(c, 8, false);
                PED::SET_PED_COMBAT_ATTRIBUTES(c, 23, true);
                PED::SET_PED_COMBAT_ATTRIBUTES(c, 43, true);
                PED::SET_PED_COMBAT_ATTRIBUTES(c, 102, true);
                if (std::find(g_gangWarPeds.begin(), g_gangWarPeds.end(), c) == g_gangWarPeds.end())
                {
                    WEAPON::GIVE_WEAPON_COLLECTION_TO_PED(c, toA ? 0x57E18848u : 0x56DB2FB0u);
                    if (g_gangWarPeds.size() < 64) g_gangWarPeds.push_back(c);
                }
                if (toA) teamA.push_back(c); else teamB.push_back(c);
            }
            for (size_t i = 0; i < teamA.size() && !teamB.empty(); ++i)
            {
                PED::REGISTER_TARGET(teamA[i], teamB[i % teamB.size()], true);
                PED::TASK_COMBAT_PED(teamA[i], teamB[i % teamB.size()], 0, 16, 0, 0);
            }
            for (size_t i = 0; i < teamB.size() && !teamA.empty(); ++i)
            {
                PED::REGISTER_TARGET(teamB[i], teamA[i % teamA.size()], true);
                PED::TASK_COMBAT_PED(teamB[i], teamA[i % teamA.size()], 0, 16, 0, 0);
            }
        }

        void StopStormtrooperAi()
        {
            for (const Ped& p : g_stormPeds)
            {
                if (p.valid() && ENTITY::DOES_ENTITY_EXIST(p))
                {
                    PED::SET_ACCURACY_AGAINST_LOCAL_PLAYER_MODIFIER(p, 1.0f);
                    PED::SET_PED_TO_PLAYER_WEAPON_DAMAGE_MODIFIER(p, 1.0f);
                }
            }
            g_stormPeds.clear();
            g_stormTicks = 0;
            g_applied.stormtrooperAi = false;
        }

        void TickStormtrooperAi(bool enabled, Ped ped)
        {
            if (!enabled) { if (g_applied.stormtrooperAi) StopStormtrooperAi(); return; }
            g_applied.stormtrooperAi = true;
            if (!ped.valid() || !shviIsWorldPoolReady()) return;
            if (g_stormTicks > 0) { --g_stormTicks; return; }
            g_stormTicks = 30;
            const ShviGuid* raw = nullptr;
            const int32_t n = (std::min)(g_framePools.GetPeds(raw), 192);
            for (int32_t i = 0; i < n && g_stormPeds.size() < 96; ++i)
            {
                const Ped c{ raw[i].lo, raw[i].hi };
                if (!IsSafeChaosPed(c, ped)) continue;
                PED::SET_ACCURACY_AGAINST_LOCAL_PLAYER_MODIFIER(c, 0.05f);
                PED::SET_PED_TO_PLAYER_WEAPON_DAMAGE_MODIFIER(c, 0.15f);
                if (std::find(g_stormPeds.begin(), g_stormPeds.end(), c) == g_stormPeds.end())
                    g_stormPeds.push_back(c);
            }
        }

        void TickRepelField(bool enabled, Ped ped, Vehicle veh)
        {
            if (!enabled || !ped.valid() || !shviIsWorldPoolReady()) return;
            if (++g_repelTicks < 3) return;
            g_repelTicks = 0;
            const Vec3 mp = ENTITY::GET_ENTITY_COORDS(veh.valid() ? veh : ped);

            const ShviGuid* rawVehs = nullptr;
            const int32_t nv = (std::min)(g_framePools.GetVehs(rawVehs), 128);
            int pushed = 0;
            for (int32_t i = 0; i < nv && pushed < 14; ++i)
            {
                const Vehicle v{ rawVehs[i].lo, rawVehs[i].hi };
                if (!IsSafeChaosVehicle(v, veh)) continue;
                const Vec3 p = ENTITY::GET_ENTITY_COORDS(v);
                float dx = p.x - mp.x, dy = p.y - mp.y, dz = p.z - mp.z;
                const float d = std::sqrt(dx * dx + dy * dy + dz * dz);
                if (d < 0.8f || d > 25.0f) continue;
                dx /= d; dy /= d;
                const float spd = 18.0f * (1.0f - d / 28.0f) + 6.0f;
                WORLD::ACTIVATE_PHYSICS(v);
                ENTITY::SET_ENTITY_VELOCITY(v, { dx * spd, dy * spd, 4.5f });
                ++pushed;
            }
            const ShviGuid* rawPeds = nullptr;
            const int32_t np = (std::min)(g_framePools.GetPeds(rawPeds), 192);
            int pushedPeds = 0;
            for (int32_t i = 0; i < np && pushedPeds < 14; ++i)
            {
                const Ped c{ rawPeds[i].lo, rawPeds[i].hi };
                if (!IsSafeChaosPed(c, ped) || PED::IS_PED_IN_ANY_VEHICLE(c)) continue;
                const Vec3 p = ENTITY::GET_ENTITY_COORDS(c);
                float dx = p.x - mp.x, dy = p.y - mp.y, dz = p.z - mp.z;
                const float d = std::sqrt(dx * dx + dy * dy + dz * dz);
                if (d < 0.6f || d > 20.0f) continue;
                dx /= d; dy /= d;
                const float spd = 14.0f * (1.0f - d / 24.0f) + 5.0f;
                WakePedRagdollForVelocity(c, 3.0f);
                ENTITY::SET_ENTITY_VELOCITY(c, { dx * spd, dy * spd, 5.0f });
                ++pushedPeds;
            }
        }

        void TickMeteorShower(bool enabled, Ped ped, int explTag)
        {
            if (!enabled || !ped.valid()) return;
            if (++g_meteorTicks < 28) return;
            g_meteorTicks = 0;
            static uint32_t rng = 0x51A7F321u;
            auto nextF = [&]() -> float {
                rng = rng * 1664525u + 1013904223u;
                return static_cast<float>((rng >> 8) & 0xFFFFu) / 65535.0f;
            };
            const Vec3 mp = ENTITY::GET_ENTITY_COORDS(ped);
            const float ang = nextF() * 6.2831853f;
            const float rad = 14.0f + nextF() * 34.0f;
            Vec3 dst{ mp.x + std::cos(ang) * rad, mp.y + std::sin(ang) * rad, mp.z + 1.0f };
            float gz = dst.z;
            alignas(16) float norm4[4] = {};
            if (WORLD::GET_GROUND_Z_AND_NORMAL_FOR_3D_COORD({ dst.x, dst.y, mp.z + 80.0f }, &gz, norm4) && std::isfinite(gz))
                dst.z = gz + 0.5f;
            WORLD::ADD_OWNED_EXPLOSION(ped, dst, explTag, 1.0f, true, false, 0.45f);
        }

        void TickSuperRun(const State& s, bool menuOpen, Ped ped, Vehicle veh)
        {
            if (g_superRunJumpPause > 0) --g_superRunJumpPause;
            if (!s.superRun || menuOpen || !ped.valid() || veh.valid() || s.noclip) return;
            if (PED::IS_PED_RAGDOLL(ped) || PED::IS_PED_FALLING(ped) || PED::IS_PED_SWIMMING(ped)) return;
            if (PAD::GET_CONTROL_UNBOUND_NORMAL(0, 0xD9D0E1C0u) > 0.35f) { g_superRunJumpPause = 45; return; }
            if (g_superRunJumpPause > 0) return;

            float moveX = PAD::GET_CONTROL_UNBOUND_NORMAL(0, 0x4D8FB4C1u);
            float moveY = -PAD::GET_CONTROL_UNBOUND_NORMAL(0, 0xFDA83190u);
            if (std::fabs(moveX) < 0.15f) moveX = 0.0f;
            if (std::fabs(moveY) < 0.15f) moveY = 0.0f;
            if (moveX == 0.0f && moveY == 0.0f) return;

            const Vec3 rot = CAMERA::GET_GAMEPLAY_CAM_ROT(2);
            if (!std::isfinite(rot.z)) return;
            const float sy = std::sin(rot.z), cy = std::cos(rot.z);
            float dx = -sy * moveY + cy * moveX;
            float dy =  cy * moveY + sy * moveX;
            const float len = std::sqrt(dx * dx + dy * dy);
            if (len < 0.01f) return;
            dx /= len; dy /= len;
            const bool sprint = PAD::GET_CONTROL_UNBOUND_NORMAL(0, 0x8FFC75D6u) > 0.35f;
            const float spd = s.superRunSpeed * (sprint ? 1.35f : 0.72f);
            const Vec3 curV = ENTITY::GET_ENTITY_SPEED_VECTOR(ped, false);
            const float vz = std::isfinite(curV.z) ? std::clamp(curV.z, -4.0f, 3.5f) : -0.25f;
            ENTITY::SET_ENTITY_VELOCITY(ped, { dx * spd, dy * spd, vz });
        }

        void TickMeleeAutoBlock(bool enabled, bool menuOpen, Ped ped, Vehicle veh)
        {
            if (!enabled || menuOpen || !ped.valid() || veh.valid() || !shviIsWorldPoolReady())
            {
                g_autoBlockTicks = 0;
                g_autoBlockIncoming = false;
                return;
            }
            if (PAD::GET_CONTROL_VALUE(0, 0x07CE1E61u) > 190 ||
                PAD::GET_CONTROL_VALUE(0, 0x2E1C5E0Du) > 190)
            {
                g_autoBlockTicks = 0;
                g_autoBlockIncoming = false;
                return;
            }

            if ((g_meleeBlockTick++ & 1u) == 0u)
            {
                bool incoming = false;
                const Vec3 myPos = ENTITY::GET_ENTITY_COORDS(ped);
                if (std::isfinite(myPos.x))
                {
                    const ShviGuid* raw = nullptr;
                    const int32_t np = (std::min)(g_framePools.GetPeds(raw), 128);
                    int checked = 0;
                    for (int32_t i = 0; i < np && checked < 8; ++i)
                    {
                        const Ped c{ raw[i].lo, raw[i].hi };
                        if (!c.valid() || c == ped || ENTITY::IS_ENTITY_DEAD(c)) continue;
                        const Vec3 p = ENTITY::GET_ENTITY_COORDS(c);
                        if (!std::isfinite(p.x)) continue;
                        const float dx = p.x - myPos.x, dy = p.y - myPos.y, dz = p.z - myPos.z;
                        if (dx * dx + dy * dy + dz * dz > 9.0f) continue;
                        ++checked;
                        if (PED::IS_PED_PERFORMING_MELEE_ACTION(c) && PED::GET_MELEE_TARGET_FOR_PED(c) == ped)
                        {
                            incoming = true;
                            break;
                        }
                    }
                }
                g_autoBlockIncoming = incoming;
            }
            if (g_autoBlockIncoming)
            {
                if (g_autoBlockTicks < 54)
                {
                    PAD::SET_CONTROL_VALUE_NEXT_FRAME(0, 0xB5EEEFB7u, 1.0f);
                    PAD::SET_CONTROL_VALUE_NEXT_FRAME(0, 0xEF3A81B7u, 1.0f);
                    PAD::SET_CONTROL_VALUE_NEXT_FRAME(0, 0xD9D0E1C0u, 1.0f);
                    ++g_autoBlockTicks;
                }
            }
            else
            {
                g_autoBlockTicks = 0;
            }
        }

        void TickPhotoSnapshot()
        {
            if (g_photoPhase == 0) return;
            ++g_photoTicks;
            if (g_photoPhase == 1)
            {
                const int st = CAMERA::GET_STATUS_OF_TAKE_HIGH_QUALITY_PHOTO();
                if (st == 0)
                {
                    if (!CAMERA::SAVE_HIGH_QUALITY_PHOTO(0))
                    {
                        CAMERA::FREE_MEMORY_FOR_HIGH_QUALITY_PHOTO();
                        g_photoPhase = 0;
                        PostToast("Photo save rejected by gallery");
                        return;
                    }
                    g_photoPhase = 2;
                    g_photoTicks = 0;
                }
                else if (st == 2 || g_photoTicks > 180)
                {
                    CAMERA::FREE_MEMORY_FOR_HIGH_QUALITY_PHOTO();
                    g_photoPhase = 0;
                    PostToast("Photo capture failed or timed out");
                }
            }
            else if (g_photoPhase == 2)
            {
                const int st = CAMERA::GET_STATUS_OF_SAVE_HIGH_QUALITY_PHOTO();
                if (st == 0)
                {
                    CAMERA::FREE_MEMORY_FOR_HIGH_QUALITY_PHOTO();
                    g_photoPhase = 0;
                    PostToast("High-quality photo saved to gallery");
                }
                else if (st == 2 || g_photoTicks > 180)
                {
                    CAMERA::FREE_MEMORY_FOR_HIGH_QUALITY_PHOTO();
                    g_photoPhase = 0;
                    PostToast("Photo save finished");
                }
            }
        }

        void ColorPresetRgb(int preset, uint32_t tick, int& r, int& g, int& b) noexcept
        {
            switch (preset)
            {
            case 1:
            {
                const float h = static_cast<float>((tick * 3u) % 360u) * 0.0174532925f;
                r = static_cast<int>((0.5f + 0.5f * std::sin(h)) * 255.0f);
                g = static_cast<int>((0.5f + 0.5f * std::sin(h + 2.0943951f)) * 255.0f);
                b = static_cast<int>((0.5f + 0.5f * std::sin(h + 4.1887902f)) * 255.0f);
                break;
            }
            case 2: r = 30;  g = 230; b = 255; break;
            case 3: r = 255; g = 40;  b = 210; break;
            case 4: r = 255; g = 185; b = 40;  break;
            case 5: r = 255; g = 35;  b = 45;  break;
            case 6: r = 110; g = 255; b = 50;  break;
            case 7: r = 255; g = 255; b = 255; break;
            default: r = 255; g = 255; b = 255; break;
            }
        }

        void StopBlanksAura()
        {
            for (const Ped& p : g_blanksPeds)
                if (p.valid() && ENTITY::DOES_ENTITY_EXIST(p)) WEAPON::CLEAR_PED_CHANCE_OF_FIRING_BLANKS(p);
            g_blanksPeds.clear();
            g_applied.blanksAura = false;
        }

        void StopDrunkCity()
        {
            for (const Ped& p : g_drunkPeds)
                if (p.valid() && ENTITY::DOES_ENTITY_EXIST(p)) PED::SET_PED_DRUNKNESS(p, 0, 0.0f);
            g_drunkPeds.clear();
            g_applied.drunkCity = false;
        }

        void StopPedGravityOrbit()
        {
            for (const Ped& p : g_orbitPeds)
            {
                if (p.valid() && ENTITY::DOES_ENTITY_EXIST(p))
                    ENTITY::SET_ENTITY_HAS_GRAVITY(p, true);
            }
            g_orbitPeds.clear();
            g_applied.pedGravityOrbit = false;
        }

        void StopVehicleMagnet()
        {
            for (const Vehicle& v : g_orbitVehs)
                if (v.valid() && ENTITY::DOES_ENTITY_EXIST(v)) ENTITY::SET_ENTITY_HAS_GRAVITY(v, true);
            g_orbitVehs.clear();
            g_applied.vehicleMagnet = false;
        }

        void StopTrafficLightOverride()
        {
            for (const Entity& o : g_modTrafficLights)
                if (o.valid() && ENTITY::DOES_ENTITY_EXIST(o)) ENTITY::SET_ENTITY_TRAFFICLIGHT_OVERRIDE(o, 3);
            g_modTrafficLights.clear();
            g_applied.trafficLightMode = 0;
        }

        void StopStreetlightMode()
        {
            for (const Entity& o : g_modLights)
            {
                if (o.valid() && ENTITY::DOES_ENTITY_EXIST(o))
                {
                    ENTITY::_SET_ENTITY_LIGHTS_DISABLED(o, false);
                    ENTITY::_SET_LIGHTS_COLOR_FOR_ENTITY(o, 255, 255, 255);
                    ENTITY::_SET_LIGHTS_INTENSITY_FOR_ENTITY(o, 1.0f);
                }
            }
            g_modLights.clear();
            g_applied.streetlightMode = 0;
        }

        void StopSwerveTraffic()
        {
            for (const Vehicle& v : g_swerveVehs)
                if (v.valid() && ENTITY::DOES_ENTITY_EXIST(v)) VEHICLE::SET_VEHICLE_STEER_BIAS(v, 0.0f);
            g_swerveVehs.clear();
        }

        void StopQuicksandTraffic()
        {
            for (const Vehicle& v : g_quicksandVehs)
                if (v.valid() && ENTITY::DOES_ENTITY_EXIST(v)) ENTITY::SET_ENTITY_MAX_SPEED(v, 500.0f);
            g_quicksandVehs.clear();
            g_applied.quicksandTraffic = false;
        }

        void StopTrafficLodBoost()
        {
            for (const Vehicle& v : g_lodVehs)
                if (v.valid() && ENTITY::DOES_ENTITY_EXIST(v)) VEHICLE::SET_VEHICLE_LOD_MULTIPLIER(v, 1.0f);
            g_lodVehs.clear();
            g_applied.trafficLodBoost = false;
        }

        void StopW11Peds(bool all, const State& s)
        {
            const bool rstSilent    = all || (!s.silentKills && g_applied.silentKills);
            const bool rstOffDuty   = all || (!s.offDutyCops && g_applied.offDutyCops);
            const bool rstNoMelee   = all || (!s.noEnemyMelee && g_applied.noEnemyMelee);
            const bool rstBowling   = all || (!s.bowlingBall && g_applied.bowlingBall);
            const bool rstCarjack   = all || (!s.politeCarjack && g_applied.politeCarjack);
            const bool rstOneTap    = all || (!s.oneTapHeadshots && g_applied.oneTapHeadshots);
            const bool rstHeadLock  = all || (!s.headshotLockon && g_applied.headshotLockon);
            const bool rstNoLos     = all || (!s.throughCoverLock && g_applied.throughCoverLock);
            const bool rstMutePeds  = all || (!s.muteNearbyPeds && g_applied.muteNearbyPeds);

            if (rstSilent || rstOffDuty || rstNoMelee || rstBowling || rstCarjack || rstOneTap || rstHeadLock || rstNoLos || rstMutePeds)
            {
                for (const Ped& p : g_w11Peds)
                {
                    if (!p.valid() || !ENTITY::DOES_ENTITY_EXIST(p)) continue;
                    if (rstSilent)   PED::SET_PED_CONFIG_FLAG(p, 7, false);
                    if (rstOffDuty)  PED::SET_PED_CONFIG_FLAG(p, 96, false);
                    if (rstNoMelee)  PED::SET_PED_CONFIG_FLAG(p, 25, false);
                    if (rstBowling)
                    {
                        PED::SET_PED_CONFIG_FLAG(p, 94, false);
                        PED::SET_PED_CAN_RAGDOLL_FROM_PLAYER_IMPACT(p, true);
                    }
                    if (rstCarjack)  PED::SET_PED_CONFIG_FLAG(p, 32, false);
                    if (rstOneTap)   PED::_SET_PED_HEADSHOT_DAMAGE_MULTIPLIER(p, 1.0f);
                    if (rstHeadLock) ENTITY::_SET_ENTITY_LOCKON_POINT_OFFSET(p, { 0.0f, 0.0f, 0.0f });
                    if (rstNoLos)    ENTITY::SET_ENTITY_CAN_BE_TARGETED_WITHOUT_LOS(p, false);
                    if (rstMutePeds) AUDIO::SET_IS_SCRIPTED_SPEECH_DISABLED(p, false);
                }
            }
            if (rstSilent)   g_applied.silentKills      = false;
            if (rstOffDuty)  g_applied.offDutyCops      = false;
            if (rstNoMelee)  g_applied.noEnemyMelee     = false;
            if (rstBowling)  g_applied.bowlingBall      = false;
            if (rstCarjack)  g_applied.politeCarjack    = false;
            if (rstOneTap)   g_applied.oneTapHeadshots  = false;
            if (rstHeadLock) g_applied.headshotLockon   = false;
            if (rstNoLos)    g_applied.throughCoverLock = false;
            if (rstMutePeds) g_applied.muteNearbyPeds   = false;

            const bool anyStillOn = !all && (s.silentKills || s.offDutyCops || s.noEnemyMelee || s.bowlingBall ||
                s.politeCarjack || s.oneTapHeadshots || s.headshotLockon || s.throughCoverLock || s.muteNearbyPeds);
            if (!anyStillOn) g_w11Peds.clear();
        }

        void StopFlamingTires()
        {
            if (g_petrolActive)
            {
                GRAPHICS::END_PETROL_TRAIL_DECALS();
                g_petrolActive = false;
            }
            g_applied.flamingTires = false;
        }

        void StopFoliageClearer()
        {
            if (g_vegHandle >= 0)
            {
                WORLD::REMOVE_VEG_MODIFIER_SPHERE(&g_vegHandle, false);
                g_vegHandle = -1;
            }
            g_applied.foliageClearer = false;
        }

        void TickWave10World(const State& s, bool menuOpen, Ped ped, Vehicle veh)
        {
            ++g_w10Tick;
            const bool poolsReady = (shviIsWorldPoolReady() != 0);

            if (s.trophySystem && !s.returnToSender && ped.valid())
            {
                static constexpr Hash kProjTypes[5] = { 0x81F9D8A3u, 0xCCE1EA26u, 0x75086B75u, 0xCF9294B8u, 0x19CCE48Bu };
                for (Hash h : kProjTypes) WEAPON::REMOVE_ALL_PROJECTILES_OF_TYPE(h, false);
            }

            if (s.returnToSender && ped.valid())
            {
                static constexpr Hash kRetProjTypes[5] = { 0x81F9D8A3u, 0xCCE1EA26u, 0x75086B75u, 0xCF9294B8u, 0x19CCE48Bu };
                const Vec3 myPos = ENTITY::GET_ENTITY_COORDS(ped);
                if (std::isfinite(myPos.x))
                {
                    for (Hash h : kRetProjTypes)
                    {
                        alignas(16) float pCoords[4] = {};
                        Entity proj{};
                        if (WEAPON::GET_PROJECTILE_OF_PROJECTILE_TYPE_WITHIN_DISTANCE(ped, h, 26.0f, pCoords, &proj, false, false) &&
                            proj.valid() && ENTITY::DOES_ENTITY_EXIST(proj))
                        {
                            const Vec3 pv = ENTITY::GET_ENTITY_SPEED_VECTOR(proj, false);
                            const Vec3 pp = ENTITY::GET_ENTITY_COORDS(proj);
                            if (std::isfinite(pv.x) && std::isfinite(pp.x))
                            {
                                const float toMeX = myPos.x - pp.x, toMeY = myPos.y - pp.y, toMeZ = myPos.z - pp.z;
                                const float approach = pv.x * toMeX + pv.y * toMeY + pv.z * toMeZ;
                                if (approach > 0.0f)
                                {
                                    const Vec3 pr = ENTITY::GET_ENTITY_ROTATION(proj, 2);
                                    if (std::isfinite(pr.z))
                                        ENTITY::SET_ENTITY_ROTATION(proj, { -pr.x, pr.y, WrapPi(pr.z + 3.14159265f) }, 2, true);
                                    ENTITY::SET_ENTITY_VELOCITY(proj, { -pv.x * 1.4f, -pv.y * 1.4f, -pv.z * 1.4f + 2.5f });
                                }
                            }
                        }
                    }
                }
            }

            if (s.blanksAura && ped.valid() && poolsReady)
            {
                if ((g_w10Tick & 7u) == 0u)
                {
                    const Vec3 myPos = ENTITY::GET_ENTITY_COORDS(ped);
                    if (std::isfinite(myPos.x))
                    {
                        const ShviGuid* raw = nullptr;
                        const int32_t n = (std::min)(g_framePools.GetPeds(raw), 128);
                        for (int32_t i = 0; i < n; ++i)
                        {
                            const Ped p{ raw[i].lo, raw[i].hi };
                            if (!IsSafeChaosPed(p, ped)) continue;
                            const Vec3 pp = ENTITY::GET_ENTITY_COORDS(p);
                            if (!std::isfinite(pp.x)) continue;
                            const float dx = pp.x - myPos.x, dy = pp.y - myPos.y, dz = pp.z - myPos.z;
                            if (dx * dx + dy * dy + dz * dz > 6400.0f) continue;
                            WEAPON::SET_PED_CHANCE_OF_FIRING_BLANKS(p, 1.0f, 1.0f);
                            if (g_blanksPeds.size() < 96 && std::find(g_blanksPeds.begin(), g_blanksPeds.end(), p) == g_blanksPeds.end())
                                g_blanksPeds.push_back(p);
                        }
                    }
                }
                g_applied.blanksAura = true;
            }
            else if (g_applied.blanksAura)
            {
                StopBlanksAura();
            }

            const bool anyW11Ped = s.silentKills || s.offDutyCops || s.noEnemyMelee || s.bowlingBall ||
                s.politeCarjack || s.oneTapHeadshots || s.headshotLockon || s.throughCoverLock || s.muteNearbyPeds;
            const bool anyW10Ped = s.hostileKillAura || s.cashPinata || s.pacifyHandsUp || s.drunkCity || s.zeusStormAura;
            if ((anyW10Ped || anyW11Ped) && ped.valid() && poolsReady)
            {
                const bool slowPass = ((g_w10Tick & 7u) == 0u);
                const bool zeusReady = s.zeusStormAura && (++g_zeusTicks >= 72);
                if (slowPass || zeusReady)
                {
                    const Vec3 myPos = ENTITY::GET_ENTITY_COORDS(ped);
                    if (std::isfinite(myPos.x))
                    {
                        const ShviGuid* raw = nullptr;
                        const int32_t n = (std::min)(g_framePools.GetPeds(raw), 128);
                        bool smote = false;
                        for (int32_t i = 0; i < n; ++i)
                        {
                            const Ped p{ raw[i].lo, raw[i].hi };
                            if (!IsSafeChaosPed(p, ped)) continue;
                            const Vec3 pp = ENTITY::GET_ENTITY_COORDS(p);
                            if (!std::isfinite(pp.x)) continue;
                            const float dx = pp.x - myPos.x, dy = pp.y - myPos.y, dz = pp.z - myPos.z;
                            const float d2 = dx * dx + dy * dy + dz * dz;
                            if (d2 > 6400.0f) continue;

                            const bool needHostile = s.hostileKillAura || zeusReady;
                            const bool hostile = needHostile && ((PED::GET_RELATIONSHIP_BETWEEN_PEDS(p, ped) >= 4) || PED::IS_PED_IN_COMBAT(p, ped));
                            if (s.hostileKillAura && hostile && d2 <= 324.0f)
                            {
                                PED::APPLY_DAMAGE_TO_PED(p, 500, -1, ped);
                                continue;
                            }
                            if (zeusReady && !smote && hostile && d2 <= 2500.0f)
                            {
                                WEATHER::FORCE_LIGHTNING_FLASH_AT_COORDS(pp);
                                WORLD::ADD_OWNED_EXPLOSION(ped, pp, 2, 0.8f, true, false, 0.2f);
                                PED::APPLY_DAMAGE_TO_PED(p, 500, -1, ped);
                                smote = true;
                                g_zeusTicks = 0;
                                continue;
                            }
                            if (!slowPass) continue;
                            if (s.cashPinata && d2 <= 1600.0f && PED::IS_PED_HUMAN(p))
                                PED::SET_PED_MONEY(p, 500);
                            if (s.pacifyHandsUp && (g_w10Tick & 63u) == 0u && d2 <= 625.0f && !PED::IS_PED_IN_ANY_VEHICLE(p))
                                PED::TASK_HANDS_UP(p, 6000, ped, -1, 0);
                            if (s.drunkCity && d2 <= 1600.0f)
                            {
                                PED::SET_PED_DRUNKNESS(p, 1, 1.0f);
                                if (g_drunkPeds.size() < 96 && std::find(g_drunkPeds.begin(), g_drunkPeds.end(), p) == g_drunkPeds.end())
                                    g_drunkPeds.push_back(p);
                                g_applied.drunkCity = true;
                            }
                            if (anyW11Ped)
                            {
                                if (s.silentKills)      PED::SET_PED_CONFIG_FLAG(p, 7, true);
                                if (s.offDutyCops)      PED::SET_PED_CONFIG_FLAG(p, 96, true);
                                if (s.noEnemyMelee)     PED::SET_PED_CONFIG_FLAG(p, 25, true);
                                if (s.bowlingBall)
                                {
                                    PED::SET_PED_CONFIG_FLAG(p, 94, true);
                                    PED::SET_PED_CAN_RAGDOLL_FROM_PLAYER_IMPACT(p, true);
                                }
                                if (s.politeCarjack)    PED::SET_PED_CONFIG_FLAG(p, 32, true);
                                if (s.oneTapHeadshots)  PED::_SET_PED_HEADSHOT_DAMAGE_MULTIPLIER(p, 10.0f);
                                if (s.headshotLockon)   ENTITY::_SET_ENTITY_LOCKON_POINT_OFFSET(p, { 0.0f, 0.0f, 0.55f });
                                if (s.throughCoverLock) ENTITY::SET_ENTITY_CAN_BE_TARGETED_WITHOUT_LOS(p, true);
                                if (s.muteNearbyPeds)
                                {
                                    AUDIO::STOP_CURRENT_PLAYING_AMBIENT_SPEECH(p, 0);
                                    AUDIO::SET_IS_SCRIPTED_SPEECH_DISABLED(p, true);
                                }
                                if (g_w11Peds.size() < 128 && std::find(g_w11Peds.begin(), g_w11Peds.end(), p) == g_w11Peds.end())
                                    g_w11Peds.push_back(p);
                            }
                        }
                        if (zeusReady && !smote) g_zeusTicks = 48;
                    }
                    if (s.silentKills)      g_applied.silentKills      = true;
                    if (s.offDutyCops)      g_applied.offDutyCops      = true;
                    if (s.noEnemyMelee)     g_applied.noEnemyMelee     = true;
                    if (s.bowlingBall)      g_applied.bowlingBall      = true;
                    if (s.politeCarjack)    g_applied.politeCarjack    = true;
                    if (s.oneTapHeadshots)  g_applied.oneTapHeadshots  = true;
                    if (s.headshotLockon)   g_applied.headshotLockon   = true;
                    if (s.throughCoverLock) g_applied.throughCoverLock = true;
                    if (s.muteNearbyPeds)   g_applied.muteNearbyPeds   = true;
                }
            }
            if (!s.drunkCity && g_applied.drunkCity) StopDrunkCity();
            StopW11Peds(false, s);

            if (s.pedGravityOrbit && ped.valid() && poolsReady)
            {
                const Vec3 myPos = ENTITY::GET_ENTITY_COORDS(ped);
                if (std::isfinite(myPos.x))
                {
                    const float baseAng = static_cast<float>(g_w10Tick) * 0.035f;
                    const ShviGuid* raw = nullptr;
                    const int32_t n = (std::min)(g_framePools.GetPeds(raw), 128);
                    int idx = 0;
                    for (int32_t i = 0; i < n && idx < 18; ++i)
                    {
                        const Ped p{ raw[i].lo, raw[i].hi };
                        if (!IsSafeChaosPed(p, ped) || PED::IS_PED_IN_ANY_VEHICLE(p)) continue;
                        const Vec3 pp = ENTITY::GET_ENTITY_COORDS(p);
                        if (!std::isfinite(pp.x)) continue;
                        const float dx = pp.x - myPos.x, dy = pp.y - myPos.y, dz = pp.z - myPos.z;
                        if (dx * dx + dy * dy + dz * dz > 900.0f) continue;
                        ENTITY::SET_ENTITY_HAS_GRAVITY(p, false);
                        WakePedRagdollForVelocity(p, 2.5f);
                        const float a = baseAng + static_cast<float>(idx) * 0.52f;
                        const float rad = 5.5f + static_cast<float>(idx % 3) * 1.5f;
                        const Vec3 tgt{ myPos.x + std::cos(a) * rad, myPos.y + std::sin(a) * rad, myPos.z + 2.2f + std::sin(a * 2.0f) * 0.8f };
                        ENTITY::SET_ENTITY_VELOCITY(p, { (tgt.x - pp.x) * 3.0f, (tgt.y - pp.y) * 3.0f, (tgt.z - pp.z) * 3.0f });
                        if (g_orbitPeds.size() < 48 && std::find(g_orbitPeds.begin(), g_orbitPeds.end(), p) == g_orbitPeds.end())
                            g_orbitPeds.push_back(p);
                        ++idx;
                    }
                }
                g_applied.pedGravityOrbit = true;
            }
            else if (g_applied.pedGravityOrbit)
            {
                StopPedGravityOrbit();
            }

            if (s.vehicleMagnet && ped.valid() && poolsReady)
            {
                const Vec3 myPos = ENTITY::GET_ENTITY_COORDS(ped);
                const Vec3 camRot = CAMERA::GET_GAMEPLAY_CAM_ROT(2);
                if (std::isfinite(myPos.x) && std::isfinite(camRot.x))
                {
                    const bool slingshot = !menuOpen && (PAD::GET_CONTROL_VALUE(0, joaat("input_veh_horn")) > 150 ||
                                           PAD::GET_CONTROL_VALUE(0, 0x07CE1E61u) > 190);
                    const float cp = std::cos(camRot.x);
                    const Vec3 fwd{ -std::sin(camRot.z) * cp, std::cos(camRot.z) * cp, std::sin(camRot.x) };
                    const float baseAng = static_cast<float>(g_w10Tick) * 0.03f;
                    const ShviGuid* raw = nullptr;
                    const int32_t n = (std::min)(g_framePools.GetVehs(raw), 128);
                    int idx = 0;
                    for (int32_t i = 0; i < n && idx < 10; ++i)
                    {
                        const Vehicle v{ raw[i].lo, raw[i].hi };
                        if (!IsSafeChaosVehicle(v, veh)) continue;
                        const Vec3 vp = ENTITY::GET_ENTITY_COORDS(v);
                        if (!std::isfinite(vp.x)) continue;
                        const float dx = vp.x - myPos.x, dy = vp.y - myPos.y, dz = vp.z - myPos.z;
                        if (dx * dx + dy * dy + dz * dz > 2025.0f) continue;
                        WORLD::ACTIVATE_PHYSICS(v);
                        if (slingshot)
                        {
                            ENTITY::SET_ENTITY_HAS_GRAVITY(v, true);
                            ENTITY::SET_ENTITY_VELOCITY(v, { fwd.x * 65.0f, fwd.y * 65.0f, fwd.z * 65.0f + 8.0f });
                        }
                        else
                        {
                            ENTITY::SET_ENTITY_HAS_GRAVITY(v, false);
                            const float a = baseAng + static_cast<float>(idx) * 0.6283f;
                            const Vec3 tgt{ myPos.x + std::cos(a) * 10.5f, myPos.y + std::sin(a) * 10.5f, myPos.z + 4.5f };
                            ENTITY::SET_ENTITY_VELOCITY(v, { (tgt.x - vp.x) * 2.5f, (tgt.y - vp.y) * 2.5f, (tgt.z - vp.z) * 2.5f });
                        }
                        if (g_orbitVehs.size() < 32 && std::find(g_orbitVehs.begin(), g_orbitVehs.end(), v) == g_orbitVehs.end())
                            g_orbitVehs.push_back(v);
                        ++idx;
                    }
                }
                g_applied.vehicleMagnet = true;
            }
            else if (g_applied.vehicleMagnet)
            {
                StopVehicleMagnet();
            }

            if (s.vehPlowAura && veh.valid() && poolsReady)
            {
                const float spd = ENTITY::GET_ENTITY_SPEED(veh);
                if (spd > 6.0f && (g_w10Tick & 1u) == 0u)
                {
                    const Vec3 myPos = ENTITY::GET_ENTITY_COORDS(veh);
                    const Vec3 fwd = ENTITY::GET_ENTITY_FORWARD_VECTOR(veh);
                    if (std::isfinite(myPos.x) && std::isfinite(fwd.x))
                    {
                        const ShviGuid* raw = nullptr;
                        const int32_t n = (std::min)(g_framePools.GetVehs(raw), 128);
                        for (int32_t i = 0; i < n; ++i)
                        {
                            const Vehicle cv{ raw[i].lo, raw[i].hi };
                            if (!IsSafeChaosVehicle(cv, veh)) continue;
                            const Vec3 vp = ENTITY::GET_ENTITY_COORDS(cv);
                            if (!std::isfinite(vp.x)) continue;
                            const float dx = vp.x - myPos.x, dy = vp.y - myPos.y, dz = vp.z - myPos.z;
                            const float d2 = dx * dx + dy * dy + dz * dz;
                            if (d2 > 225.0f || d2 < 2.0f) continue;
                            const float ahead = dx * fwd.x + dy * fwd.y;
                            if (ahead > 1.5f)
                            {
                                const float inv = 1.0f / std::sqrt(d2);
                                WORLD::ACTIVATE_PHYSICS(cv);
                                ENTITY::SET_ENTITY_VELOCITY(cv, { dx * inv * 32.0f, dy * inv * 32.0f, 14.0f });
                            }
                        }
                    }
                }
            }

            if (s.ghostTraffic && veh.valid() && poolsReady)
            {
                const Vec3 myPos = ENTITY::GET_ENTITY_COORDS(veh);
                if (std::isfinite(myPos.x))
                {
                    const ShviGuid* raw = nullptr;
                    const int32_t n = (std::min)(g_framePools.GetVehs(raw), 128);
                    for (int32_t i = 0; i < n; ++i)
                    {
                        const Vehicle cv{ raw[i].lo, raw[i].hi };
                        if (!cv.valid() || cv == veh || !ENTITY::DOES_ENTITY_EXIST(cv)) continue;
                        const Vec3 vp = ENTITY::GET_ENTITY_COORDS(cv);
                        if (!std::isfinite(vp.x)) continue;
                        const float dx = vp.x - myPos.x, dy = vp.y - myPos.y, dz = vp.z - myPos.z;
                        if (dx * dx + dy * dy + dz * dz <= 900.0f)
                            ENTITY::SET_ENTITY_NO_COLLISION_ENTITY(veh, cv, true);
                    }
                }
            }

            if ((s.trafficChaosMode != 0 || s.quicksandTraffic || s.trafficLodBoost) && ped.valid() && poolsReady)
            {
                if ((g_w10Tick & 7u) == 0u)
                {
                    const Vec3 myPos = ENTITY::GET_ENTITY_COORDS(ped);
                    if (std::isfinite(myPos.x))
                    {
                        const ShviGuid* raw = nullptr;
                        const int32_t n = (std::min)(g_framePools.GetVehs(raw), 128);
                        for (int32_t i = 0; i < n; ++i)
                        {
                            const Vehicle cv{ raw[i].lo, raw[i].hi };
                            if (!IsSafeChaosVehicle(cv, veh)) continue;
                            const Vec3 vp = ENTITY::GET_ENTITY_COORDS(cv);
                            if (!std::isfinite(vp.x)) continue;
                            const float dx = vp.x - myPos.x, dy = vp.y - myPos.y, dz = vp.z - myPos.z;
                            const float d2 = dx * dx + dy * dy + dz * dz;

                            if (s.trafficLodBoost)
                            {
                                if (d2 > 625.0f)
                                {
                                    VEHICLE::SET_VEHICLE_LOD_MULTIPLIER(cv, 0.25f);
                                    if (g_lodVehs.size() < 64 && std::find(g_lodVehs.begin(), g_lodVehs.end(), cv) == g_lodVehs.end())
                                        g_lodVehs.push_back(cv);
                                    g_applied.trafficLodBoost = true;
                                }
                                else if (std::find(g_lodVehs.begin(), g_lodVehs.end(), cv) != g_lodVehs.end())
                                {
                                    VEHICLE::SET_VEHICLE_LOD_MULTIPLIER(cv, 1.0f);
                                }
                            }
                            if (d2 > 6400.0f) continue;

                            if (s.quicksandTraffic)
                            {
                                ENTITY::SET_ENTITY_MAX_SPEED(cv, 2.0f);
                                if (g_quicksandVehs.size() < 64 && std::find(g_quicksandVehs.begin(), g_quicksandVehs.end(), cv) == g_quicksandVehs.end())
                                    g_quicksandVehs.push_back(cv);
                                g_applied.quicksandTraffic = true;
                            }
                            if (s.trafficChaosMode != 0)
                            {
                                const Ped drv = VEHICLE::GET_PED_IN_VEHICLE_SEAT(cv, -1);
                                switch (s.trafficChaosMode)
                                {
                                case 1:
                                    if (drv.valid() && drv != ped)
                                    {
                                        PED::SET_DRIVER_AGGRESSIVENESS(drv, 1.0f);
                                        PED::SET_DRIVE_TASK_DRIVING_STYLE(drv, 2883621);
                                        PED::SET_DRIVE_TASK_CRUISE_SPEED(drv, 55.0f);
                                    }
                                    break;
                                case 2:
                                    VEHICLE::SET_VEHICLE_STEER_BIAS(cv, ((g_w10Tick >> 4) & 1u) ? 0.65f : -0.65f);
                                    if (g_swerveVehs.size() < 64 && std::find(g_swerveVehs.begin(), g_swerveVehs.end(), cv) == g_swerveVehs.end())
                                        g_swerveVehs.push_back(cv);
                                    break;
                                case 3:
                                    if (drv.valid() && drv != ped)
                                        VEHICLE::SET_VEHICLE_OUT_OF_CONTROL(cv, false, false, ped);
                                    break;
                                case 4:
                                    VEHICLE::SET_VEHICLE_FORWARD_SPEED(cv, 48.0f);
                                    break;
                                case 5:
                                    if (drv.valid() && drv != ped)
                                        PED::TASK_EVERYONE_LEAVE_VEHICLE(cv, false);
                                    break;
                                default:
                                    break;
                                }
                            }
                        }
                    }
                }
                if (s.trafficChaosMode != 2 && !g_swerveVehs.empty()) StopSwerveTraffic();
                g_applied.trafficChaosMode = s.trafficChaosMode;
            }
            else if (g_applied.trafficChaosMode != 0)
            {
                if (!g_swerveVehs.empty()) StopSwerveTraffic();
                g_applied.trafficChaosMode = 0;
            }
            if (!s.quicksandTraffic && g_applied.quicksandTraffic) StopQuicksandTraffic();
            if (!s.trafficLodBoost && g_applied.trafficLodBoost) StopTrafficLodBoost();

            if (s.flamingTires && veh.valid() && IsVehicleLandMotorized(veh))
            {
                const float spd = ENTITY::GET_ENTITY_SPEED(veh);
                if (spd > 4.0f)
                {
                    const Vec3 rear = ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(veh, { 0.0f, -2.4f, -0.35f });
                    if (std::isfinite(rear.x))
                    {
                        if (!g_petrolActive)
                        {
                            GRAPHICS::START_PETROL_TRAIL_DECALS(0, 0.9f);
                            g_petrolActive = true;
                            g_lastPetrolPos = { 1e9f, 1e9f, 1e9f };
                        }
                        const float dx = rear.x - g_lastPetrolPos.x, dy = rear.y - g_lastPetrolPos.y, dz = rear.z - g_lastPetrolPos.z;
                        if (dx * dx + dy * dy + dz * dz >= 6.25f)
                        {
                            GRAPHICS::ADD_PETROL_TRAIL_DECAL_INFO(rear, 0.9f);
                            WORLD::START_WORLD_FIRE(rear);
                            g_lastPetrolPos = rear;
                        }
                    }
                }
                else if (g_petrolActive)
                {
                    GRAPHICS::END_PETROL_TRAIL_DECALS();
                    g_petrolActive = false;
                }
                g_applied.flamingTires = true;
            }
            else if (g_applied.flamingTires || g_petrolActive)
            {
                StopFlamingTires();
            }

            if (s.foliageClearer && ped.valid())
            {
                const Vec3 myPos = ENTITY::GET_ENTITY_COORDS(veh.valid() ? veh : ped);
                if (std::isfinite(myPos.x))
                {
                    const float dx = myPos.x - g_vegLastPos.x, dy = myPos.y - g_vegLastPos.y, dz = myPos.z - g_vegLastPos.z;
                    if (g_vegHandle < 0 || (dx * dx + dy * dy + dz * dz) > 64.0f)
                    {
                        if (g_vegHandle >= 0) WORLD::REMOVE_VEG_MODIFIER_SPHERE(&g_vegHandle, false);
                        g_vegHandle  = WORLD::ADD_VEG_MODIFIER_SPHERE(myPos, 18.0f, 1, -1, veh.valid() ? veh : ped);
                        g_vegLastPos = myPos;
                    }
                }
                g_applied.foliageClearer = true;
            }
            else if (g_applied.foliageClearer || g_vegHandle >= 0)
            {
                StopFoliageClearer();
            }

            if (s.smartLootMagnet && ped.valid() && poolsReady)
            {
                const Vec3 myPos = ENTITY::GET_ENTITY_COORDS(ped);
                if (std::isfinite(myPos.x))
                {
                    if ((g_w10Tick & 7u) == 0u)
                    {
                        g_cachedLootHandles.clear();
                        const ShviGuid* raw = nullptr;
                        const int32_t n = (std::min)(g_framePools.GetObjs(raw), 256);
                        for (int32_t i = 0; i < n && g_cachedLootHandles.size() < 24; ++i)
                        {
                            const Entity o{ raw[i].lo, raw[i].hi };
                            if (!o.valid()) continue;
                            const Vec3 op = ENTITY::GET_ENTITY_COORDS(o);
                            if (!std::isfinite(op.x)) continue;
                            const float dx = op.x - myPos.x, dy = op.y - myPos.y, dz = op.z - myPos.z;
                            const float d2 = dx * dx + dy * dy + dz * dz;
                            if (d2 <= 2.25f || d2 > 1225.0f) continue;
                            if (ENTITY::IS_ENTITY_FULLY_LOOTED(o) || ENTITY::IS_ENTITY_ATTACHED_TO_ANY_PED(o)) continue;
                            if (ResolveItemEspName(o) != nullptr)
                                g_cachedLootHandles.push_back(o);
                        }
                    }
                    for (const Entity& o : g_cachedLootHandles)
                    {
                        if (!o.valid() || !ENTITY::DOES_ENTITY_EXIST(o) || ENTITY::IS_ENTITY_FULLY_LOOTED(o)) continue;
                        const Vec3 op = ENTITY::GET_ENTITY_COORDS(o);
                        if (!std::isfinite(op.x)) continue;
                        const float dx = myPos.x - op.x, dy = myPos.y - op.y, dz = myPos.z - op.z;
                        const float d2 = dx * dx + dy * dy + dz * dz;
                        if (d2 > 2.25f && d2 <= 1225.0f)
                        {
                            const Vec3 step{ op.x + dx * 0.25f, op.y + dy * 0.25f, op.z + dz * 0.25f };
                            ENTITY::SET_ENTITY_COORDS_NO_OFFSET(o, step, true, false, false);
                        }
                    }
                }
            }
            else if (!g_cachedLootHandles.empty())
            {
                g_cachedLootHandles.clear();
            }

            if ((s.trafficLightMode != 0 || s.streetlightMode != 0) && ped.valid() && poolsReady)
            {
                if ((g_w10Tick & 7u) == 0u)
                {
                    const Vec3 myPos = ENTITY::GET_ENTITY_COORDS(ped);
                    if (std::isfinite(myPos.x))
                    {
                        const ShviGuid* raw = nullptr;
                        const int32_t n = (std::min)(g_framePools.GetObjs(raw), 256);
                        int r = 255, g = 255, b = 255;
                        if (s.streetlightMode == 2) ColorPresetRgb(1, g_w10Tick, r, g, b);
                        const int tlState = (s.trafficLightMode == 4) ? static_cast<int>((g_w10Tick >> 5) % 3u) : (s.trafficLightMode - 1);
                        for (int32_t i = 0; i < n; ++i)
                        {
                            const Entity o{ raw[i].lo, raw[i].hi };
                            if (!o.valid()) continue;
                            const Vec3 op = ENTITY::GET_ENTITY_COORDS(o);
                            if (!std::isfinite(op.x)) continue;
                            const float dx = op.x - myPos.x, dy = op.y - myPos.y, dz = op.z - myPos.z;
                            if (dx * dx + dy * dy + dz * dz > 6400.0f) continue;

                            if (s.trafficLightMode != 0)
                            {
                                ENTITY::SET_ENTITY_TRAFFICLIGHT_OVERRIDE(o, tlState);
                                if (g_modTrafficLights.size() < 128 && std::find(g_modTrafficLights.begin(), g_modTrafficLights.end(), o) == g_modTrafficLights.end())
                                    g_modTrafficLights.push_back(o);
                                g_applied.trafficLightMode = s.trafficLightMode;
                            }
                            if (s.streetlightMode != 0)
                            {
                                if (s.streetlightMode == 1)
                                {
                                    ENTITY::_SET_ENTITY_LIGHTS_DISABLED(o, true);
                                }
                                else if (s.streetlightMode == 2)
                                {
                                    ENTITY::_SET_ENTITY_LIGHTS_DISABLED(o, false);
                                    ENTITY::_SET_LIGHTS_COLOR_FOR_ENTITY(o, r, g, b);
                                    ENTITY::_SET_LIGHTS_INTENSITY_FOR_ENTITY(o, 6.0f);
                                }
                                else
                                {
                                    ENTITY::_SET_ENTITY_LIGHTS_DISABLED(o, false);
                                    ENTITY::_SET_LIGHTS_INTENSITY_FOR_ENTITY(o, 14.0f);
                                }
                                if (g_modLights.size() < 128 && std::find(g_modLights.begin(), g_modLights.end(), o) == g_modLights.end())
                                    g_modLights.push_back(o);
                                g_applied.streetlightMode = s.streetlightMode;
                            }
                        }
                    }
                }
            }
            if (s.trafficLightMode == 0 && g_applied.trafficLightMode != 0) StopTrafficLightOverride();
            if (s.streetlightMode == 0 && g_applied.streetlightMode != 0) StopStreetlightMode();
        }

        template<typename T>
        void PruneDeadHandles(std::vector<T>& vec)
        {
            vec.erase(std::remove_if(vec.begin(), vec.end(), [](const T& e) {
                return !e.valid() || !ENTITY::DOES_ENTITY_EXIST(e);
            }), vec.end());
        }

        void PruneAllChaosVectors()
        {
            PruneDeadHandles(g_bodyguards);
            PruneDeadHandles(g_riotPeds);
            PruneDeadHandles(g_gangWarPeds);
            PruneDeadHandles(g_zeroGEnts);
            PruneDeadHandles(g_frozenEnts);
            PruneDeadHandles(g_friendlyGangPeds);
            PruneDeadHandles(g_stormPeds);
            PruneDeadHandles(g_dancePeds);
            PruneDeadHandles(g_blanksPeds);
            PruneDeadHandles(g_drunkPeds);
            PruneDeadHandles(g_orbitPeds);
            PruneDeadHandles(g_orbitVehs);
            PruneDeadHandles(g_swerveVehs);
            PruneDeadHandles(g_quicksandVehs);
            PruneDeadHandles(g_lodVehs);
            PruneDeadHandles(g_w11Peds);
            PruneDeadHandles(g_modLights);
            PruneDeadHandles(g_modTrafficLights);
            PruneDeadHandles(g_w12ScriptMutedPeds);
            PruneDeadHandles(g_w12PcfPeds);
        }

        void StopNavmeshBubble()
        {
            if (g_navBlockId >= 0)
            {
                WORLD::REMOVE_NAVMESH_BLOCKING_OBJECT(&g_navBlockId);
                g_navBlockId = -1;
            }
            g_applied.navmeshBubble = false;
        }

        void StopPoliceSanctuary(bool keepPoliceOff = false)
        {
            if (g_applied.policeSanctuary)
                WORLD::SET_POLICE_DISPATCH_DISABLED(keepPoliceOff);
            g_applied.policeSanctuary = false;
        }

        void RestoreAllHiddenObstacles()
        {
            for (const auto& h : g_hiddenObstacles)
                WORLD::REMOVE_MODEL_HIDE(h.pos, h.radius, h.model, false);
            g_hiddenObstacles.clear();
        }

        void RecomputePlayerDefenseTable(const State& s, Ped ped)
        {
            if (!ped.valid()) return;
            static constexpr float kDefVals[4] = { 1.0f, 0.50f, 0.15f, 2.50f };
            const float base = kDefVals[std::clamp(s.defenseTier, 0, 3)];
            for (int dt = 0; dt <= 18; ++dt)
                PLAYER::_SET_PLAYER_DEFENSE_TYPE_MODIFIER(0, dt, base);
            const float elemMult  = s.elementImmune ? 0.0f : base;
            const float blastMult = (s.blastImmunity || s.explosiveMelee) ? 0.0f : base;
            PED::SET_PED_DAMAGE_TYPE_MULTIPLIER(ped, 8, elemMult);
            PED::SET_PED_DAMAGE_TYPE_MULTIPLIER(ped, 10, elemMult);
            PED::SET_PED_DAMAGE_TYPE_MULTIPLIER(ped, 11, elemMult);
            PED::SET_PED_DAMAGE_TYPE_MULTIPLIER(ped, 7, blastMult);
            PED::SET_PED_DAMAGE_TYPE_MULTIPLIER(ped, 12, blastMult);
        }

        void RestoreOrphanVehicle(Vehicle v)
        {
            if (v.valid() && ENTITY::DOES_ENTITY_EXIST(v))
            {
                const bool isTrain = IsVehicleTrainOrRail(v);
                const bool isLand  = IsVehicleLandMotorized(v);
                if (g_applied.vehGod) ApplyVehicleGod(v, false);
                if (g_applied.vehBulletTyres) VEHICLE::SET_VEHICLE_TYRES_CAN_BURST(v, true);
                if (g_applied.vehNoFires) { VEHICLE::SET_DISABLE_VEHICLE_ENGINE_FIRES(v, false); VEHICLE::SET_DISABLE_VEHICLE_PETROL_TANK_FIRES(v, false); }
                if (g_applied.vehNoExplode) { VEHICLE::SET_ALLOW_VEHICLE_EXPLODES_ON_CONTACT(v, true); VEHICLE::SET_VEHICLE_EXPLODES_ON_HIGH_EXPLOSION_DAMAGE(v, true); }
                if (g_applied.vehNoGrav) ENTITY::SET_ENTITY_HAS_GRAVITY(v, true);
                if (g_applied.vehInvis) ENTITY::SET_ENTITY_VISIBLE(v, true);
                if (g_applied.vehGhost) ENTITY::RESET_ENTITY_ALPHA(v);
                if (g_applied.vehSiren && !g_applied.vehSirenNoDrv) VEHICLE::SET_VEHICLE_SIREN(v, false);
                if (g_applied.vehMuteSiren) VEHICLE::SET_VEHICLE_HAS_MUTED_SIRENS(v, false);
                if (g_applied.vehBurnout) VEHICLE::SET_VEHICLE_BURNOUT(v, false);
                if (g_applied.vehHandbrake && !isTrain) VEHICLE::SET_VEHICLE_HANDBRAKE(v, false);
                if (g_applied.vehAntiLockon) VEHICLE::SET_VEHICLE_ALLOW_HOMING_MISSLE_LOCKON(v, true);
                if (g_applied.vehNoDegrade) VEHICLE::SET_VEHICLE_ENGINE_CAN_DEGRADE(v, true);
                if (g_applied.vehNoStallSnd) AUDIO::ENABLE_STALL_WARNING_SOUNDS(v, true);
                if (g_applied.boatAnchor) VEHICLE::SET_BOAT_ANCHOR(v, false);
                if (g_applied.boatNoSink) VEHICLE::SET_BOAT_SINKS_WHEN_WRECKED(v, true);
                if (g_applied.boatStability >= 0.0f) VEHICLE::_SET_BOAT_STABILITY_SCALAR(v, 1.0f);
                if (g_applied.boatLandProbeOff) VEHICLE::SET_BOAT_IGNORE_LAND_PROBES(v, false);
                if (!g_applied.trainStops && g_applied.vehIsTrain && isTrain) VEHICLE::SET_TRAIN_STOPS_FOR_STATIONS(v, true);
                if (!g_applied.trainDestruct && g_applied.vehIsTrain && isTrain) VEHICLE::SET_TRAIN_DESTRUCTION_ENABLED(v, true);
                if (g_applied.vehHazards) { VEHICLE::SET_VEHICLE_INDICATOR_LIGHTS(v, 0, false); VEHICLE::SET_VEHICLE_INDICATOR_LIGHTS(v, 1, false); }
                if (g_applied.vehIntLight) VEHICLE::SET_VEHICLE_INTERIORLIGHT(v, false);
                if (g_applied.vehLightMode != 0) { VEHICLE::SET_VEHICLE_LIGHTS(v, 0); VEHICLE::SET_VEHICLE_FULLBEAM(v, false); }
                if (std::fabs(g_applied.vehPowerMult - 1.0f) > 0.01f) VEHICLE::SET_VEHICLE_CHEAT_POWER_INCREASE(v, 1.0f);
                if (std::fabs(g_applied.vehTopSpeedPct) > 0.5f) VEHICLE::MODIFY_VEHICLE_TOP_SPEED(v, 0.0f);
                if (g_applied.vehGrip >= 0.0f) VEHICLE::SET_VEHICLE_FRICTION_OVERRIDE(v, -1.0f);
                if (std::fabs(g_applied.vehLightGlow - 1.0f) > 0.05f) ENTITY::_SET_LIGHTS_INTENSITY_FOR_ENTITY(v, 1.0f);
                if (g_applied.vehLightColor != 0) ENTITY::_SET_LIGHTS_COLOR_FOR_ENTITY(v, 255, 255, 255);
                if (g_applied.vehTintColor != 0) VEHICLE::_SET_ENTITY_MATERIAL_TINT_RGB(v, 255, 255, 255);
                if (g_applied.vehLowered) { VEHICLE::_SET_VEHICLE_LOWERED_SUSPENSION(v, false); VEHICLE::SET_CAN_ADJUST_GROUND_CLEARANCE(v, false); }
                if (g_applied.vehWheelie) VEHICLE::SET_WHEELIE_ENABLED(v, false);
                if (g_applied.vehGhostSiren) VEHICLE::SET_VEHICLE_ACT_AS_IF_HAS_SIREN_ON(v, false);
                if (g_applied.vehRamSmash) VEHICLE::SET_VEHICLE_ACT_AS_IF_HIGH_SPEED_FOR_FRAG_SMASHING(v, false);
                if (g_applied.vehNoBreakDoors) { for (int d = 0; d < 6; ++d) VEHICLE::SET_DOOR_ALLOWED_TO_BE_BROKEN_OFF(v, d, true); }
                if (g_applied.vehDriftMode) VEHICLE::_SET_VEHICLE_REDUCE_GRIP(v, false);
                if (g_applied.vehDriftGear != 0 && isLand) VEHICLE::_SET_VEHICLE_GEAR_RANGE(v, -1, 0);
                if (g_applied.vehBrakeLock) VEHICLE::_SET_VEHICLE_BRAKE_LOCK(v, false);
                if (!g_applied.heliFlightAssist) VEHICLE::_SET_HELI_FLIGHT_ASSIST(v, true);
                if (g_applied.boatAnchorDrive) VEHICLE::SET_BOAT_REMAINS_ANCHORED_WHILE_PLAYER_IS_DRIVER(v, false, false);
                if (g_applied.vehAntiClimb) ENTITY::SET_CAN_CLIMB_ON_ENTITY(v, true);
                if (g_applied.vehElsStage != 0)
                {
                    VEHICLE::_SET_VEHICLE_EMERGENCY_LIGHT_STAGE(v, 0, 0, 0);
                    if (!g_applied.vehSiren && !g_applied.vehSirenNoDrv) VEHICLE::SET_VEHICLE_SIREN(v, false);
                }
                if (g_applied.vehTaxiSign) VEHICLE::_SET_TAXI_LIGHTS(v, false);
                if (g_applied.vehForceHd) VEHICLE::SET_FORCE_HD_VEHICLE(v, false);
                if (g_applied.vehUntargetable) { VEHICLE::SET_VEHICLE_CAN_BE_TARGETTED(v, true); VEHICLE::SET_VEHICLE_NOT_STEALABLE_AMBIENTLY(v, false); }
                if (g_applied.boatForceAnchor) { VEHICLE::SET_BOAT_ANCHOR_EX(v, false); VEHICLE::SET_BOAT_ANCHOR_FORCE(v, 1.0f); }
                if (!g_applied.vehHornEnabled) AUDIO::SET_HORN_ENABLED(v, true);
                if (g_applied.vehDanceDoors) VEHICLE::SET_VEHICLE_DOORS_SHUT(v, false);
                if (std::fabs(g_applied.vehRadioGain - 1.0f) > 0.05f) AUDIO::SET_ENTITY_RADIO_GAIN(v, 1.0f, true);
            }
            g_applied.vehGod = false;
            g_applied.vehBulletTyres = false;
            g_applied.vehNoFires = false;
            g_applied.vehNoExplode = false;
            g_applied.vehAutopilot = false;
            g_applied.vehCruise = false;
            g_applied.vehNoGrav = false;
            g_applied.vehInvis = false;
            g_applied.vehGhost = false;
            g_applied.vehBurnout = false;
            g_applied.vehHandbrake = false;
            g_applied.vehAntiLockon = false;
            g_applied.vehNoDegrade = false;
            g_applied.vehKeepEngOn = false;
            g_applied.vehSirenNoDrv = false;
            g_applied.vehNoStallSnd = false;
            g_applied.boatAnchor = false;
            g_applied.vehSiren = false;
            g_applied.vehMuteSiren = false;
            g_applied.vehHazards = false;
            g_applied.vehIntLight = false;
            g_applied.vehLightMode = 0;
            g_applied.boatNoSink = false;
            g_applied.boatStability = -1.0f;
            g_applied.boatLandProbeOff = false;
            g_applied.trainStops = true;
            g_applied.trainDestruct = true;
            g_applied.vehIsTrain = false;
            g_applied.vehPowerMult = 1.0f;
            g_applied.vehTopSpeedPct = 0.0f;
            g_applied.vehGrip = -1.0f;
            g_applied.vehDirt = -0.1f;
            g_applied.vehMud = -0.1f;
            g_applied.vehWet = -0.1f;
            g_applied.vehWear = -0.1f;
            g_applied.vehLightGlow = 1.0f;
            g_applied.vehLightColor = 0;
            g_applied.vehTintColor = 0;
            g_applied.vehLowered = false;
            g_applied.vehWheelie = false;
            g_applied.vehGhostSiren = false;
            g_applied.vehRamSmash = false;
            g_applied.vehNoBreakDoors = false;
            g_applied.vehDriftMode = false;
            g_applied.vehDriftGear = 0;
            g_applied.vehBrakeLock = false;
            g_applied.heliFlightAssist = true;
            g_applied.boatAnchorDrive = false;
            g_applied.vehAntiClimb = false;
            g_applied.vehDanceDoors = false;
            g_applied.vehElsStage = 0;
            g_applied.vehTaxiSign = false;
            g_applied.vehForceHd = false;
            g_applied.vehUntargetable = false;
            g_applied.vehAutoCopRadio = false;
            g_applied.boatForceAnchor = false;
            g_applied.vehHornEnabled = true;
            g_applied.vehRadioGain = 1.0f;
            g_cargobobRopeOut = false;
            g_applied.lastVeh = Vehicle{};
        }

        void TickWave12Features(const State& s, bool menuOpen, Ped ped, Vehicle veh, bool newPed, bool newVeh)
        {
            ++g_w12Tick;
            const bool poolsReady = (shviIsWorldPoolReady() != 0);
            if ((g_w12Tick & 63u) == 0u) PruneAllChaosVectors();

            if (ped.valid())
            {
                const bool switching = STREAMING::IS_PLAYER_SWITCH_IN_PROGRESS();
                if (!switching)
                {
                    const Ped partner = PLAYER::VI_GET_SECONDARY_PLAYER_PED();
                    if (partner.valid() && partner != ped && ENTITY::DOES_ENTITY_EXIST(partner))
                    {
                        const bool newPartner = (partner != g_lastPartner);
                        if (newPartner && g_lastPartner.valid() && ENTITY::DOES_ENTITY_EXIST(g_lastPartner))
                        {
                            const bool isNowPlayer = (g_lastPartner == ped);
                            if (g_applied.partnerGod && (!isNowPlayer || !s.godMode))
                            {
                                ENTITY::SET_ENTITY_INVINCIBLE(g_lastPartner, false);
                                PED::_SET_HEALTH_RECHARGE_MULTIPLIER(g_lastPartner, 1.0f);
                            }
                            if (g_applied.partnerInfAmmo && (!isNowPlayer || (!s.infAmmoAll && !s.noReload)))
                            {
                                WEAPON::SET_PED_INFINITE_AMMO_ALL(g_lastPartner, false);
                                WEAPON::SET_PED_INFINITE_AMMO_CLIP(g_lastPartner, false);
                            }
                            if (g_applied.partnerOverdrive)
                            {
                                PED::SET_PED_ACCURACY(g_lastPartner, 50);
                                if (!isNowPlayer || !s.noRagdoll) PED::SET_PED_CAN_RAGDOLL(g_lastPartner, true);
                                if (!isNowPlayer || !s.noCritHits) PED::_SET_PED_HEADSHOT_DAMAGE_MULTIPLIER(g_lastPartner, 1.0f);
                            }
                        }
                        if (s.partnerGod != g_applied.partnerGod || (s.partnerGod && newPartner))
                        {
                            ENTITY::SET_ENTITY_INVINCIBLE(partner, s.partnerGod);
                            PED::_SET_HEALTH_RECHARGE_MULTIPLIER(partner, s.partnerGod ? 8.0f : 1.0f);
                            g_applied.partnerGod = s.partnerGod;
                        }
                        if (s.partnerInfAmmo != g_applied.partnerInfAmmo || (s.partnerInfAmmo && newPartner))
                        {
                            WEAPON::SET_PED_INFINITE_AMMO_ALL(partner, s.partnerInfAmmo);
                            WEAPON::SET_PED_INFINITE_AMMO_CLIP(partner, s.partnerInfAmmo);
                            g_applied.partnerInfAmmo = s.partnerInfAmmo;
                        }
                        if (s.partnerOverdrive != g_applied.partnerOverdrive || (s.partnerOverdrive && newPartner))
                        {
                            PED::SET_PED_ACCURACY(partner, s.partnerOverdrive ? 100 : 50);
                            PED::SET_PED_CAN_RAGDOLL(partner, !s.partnerOverdrive);
                            PED::_SET_PED_HEADSHOT_DAMAGE_MULTIPLIER(partner, s.partnerOverdrive ? 0.0f : 1.0f);
                            g_applied.partnerOverdrive = s.partnerOverdrive;
                        }
                        g_lastPartner = partner;
                    }
                }

                if (s.infBodyArmour && (g_w12Tick & 7u) == 1u)
                {
                    for (int sl = 0; sl < 6; ++sl)
                    {
                        const float mx = PED::GET_PED_MAX_ARMOUR_IN_SLOT(ped, sl);
                        if (mx > 0.0f)
                        {
                            const float cur = PED::GET_PED_ARMOUR_IN_SLOT(ped, sl);
                            if (cur >= 0.0f && cur < mx - 0.5f)
                                PED::SET_PED_ARMOUR_IN_SLOT_EX(ped, mx, sl, false);
                        }
                    }
                }
                if (s.defenseTier != g_applied.defenseTier || (s.defenseTier != 0 && newPed))
                {
                    RecomputePlayerDefenseTable(s, ped);
                    g_applied.defenseTier = s.defenseTier;
                }
                if (s.upperBodyOnly != g_applied.upperBodyOnly || (s.upperBodyOnly && newPed))
                {
                    PED::SET_PED_UPPER_BODY_DAMAGE_ONLY(ped, s.upperBodyOnly);
                    g_applied.upperBodyOnly = s.upperBodyOnly;
                }
                if (s.infWaterTime != g_applied.infWaterTime || (s.infWaterTime && newPed))
                {
                    PED::SET_PED_MAX_TIME_IN_WATER(ped, s.infWaterTime ? 99999.0f : -1.0f);
                    g_applied.infWaterTime = s.infWaterTime;
                }
                if (s.noDownedWrithing != g_applied.noDownedWrithing || (s.noDownedWrithing && newPed))
                {
                    if (s.noDownedWrithing) PED::DISABLE_PED_INJURED_ON_GROUND_BEHAVIOUR(ped);
                    else                    PED::_ENABLE_PED_INJURED_ON_GROUND_BEHAVIOUR(ped);
                    PED::SET_PED_CAN_BE_TARGETED_WHEN_INJURED(ped, !s.noDownedWrithing);
                    g_applied.noDownedWrithing = s.noDownedWrithing;
                }
                if (s.antiGrapple && PED::GET_PED_IS_BEING_GRAPPLED(ped))
                {
                    const Ped grp = PED::_GET_PED_GRAPPLER(ped);
                    if (grp.valid() && ENTITY::DOES_ENTITY_EXIST(grp))
                    {
                        PED::SET_PED_TO_RAGDOLL(grp, 2500, 2500);
                        ENTITY::APPLY_FORCE_TO_ENTITY_CENTER_OF_MASS(grp, 1, { 0.0f, 0.0f, 6.0f }, false, false, true);
                    }
                    PED::CLEAR_PED_TASKS_IMMEDIATELY(ped);
                }
                if (s.antiCarjack && PED::IS_PED_BEING_JACKED(ped))
                {
                    const Ped jk = PED::GET_PEDS_JACKER(ped);
                    if (jk.valid() && ENTITY::DOES_ENTITY_EXIST(jk))
                    {
                        PED::CLEAR_PED_TASKS_IMMEDIATELY(jk);
                        PED::SET_PED_TO_RAGDOLL(jk, 3000, 3000);
                    }
                }
                if (s.qteTurboMash && !menuOpen)
                {
                    static constexpr Hash kMashCtrls[5] = { 0x8FFC75D6u, 0xD9D0E1C0u, 0xB2F377E8u, 0x07CE1E61u, 0xB73BCA77u };
                    const uint32_t phase = g_w12Tick & 3u;
                    for (Hash ch : kMashCtrls)
                    {
                        if (PAD::GET_CONTROL_UNBOUND_NORMAL(0, ch) > 0.5f)
                        {
                            if (phase < 2u) PAD::SET_CONTROL_VALUE_NEXT_FRAME(0, ch, 1.0f);
                            else            PAD::DISABLE_CONTROL_ACTION(0, ch, true);
                        }
                    }
                }
                if (s.autoUnlockVeh && poolsReady && !veh.valid() &&
                    (((g_w12Tick & 7u) == 0u) || PED::IS_PED_TRYING_TO_ENTER_A_LOCKED_VEHICLE(ped)))
                {
                    const Vec3 mp = ENTITY::GET_ENTITY_COORDS(ped);
                    const ShviGuid* rawV = nullptr;
                    const int32_t nv = (std::min)(g_framePools.GetVehs(rawV), 128);
                    for (int32_t i = 0; i < nv; ++i)
                    {
                        const Vehicle tv{ rawV[i].lo, rawV[i].hi };
                        if (!tv.valid() || !ENTITY::DOES_ENTITY_EXIST(tv)) continue;
                        const Vec3 vp = ENTITY::GET_ENTITY_COORDS(tv);
                        const float dx = vp.x - mp.x, dy = vp.y - mp.y, dz = vp.z - mp.z;
                        if (dx * dx + dy * dy + dz * dz > 49.0f) continue;
                        VEHICLE::SET_DONT_ALLOW_PLAYER_TO_ENTER_VEHICLE_IF_LOCKED_FOR_PLAYER(tv, false);
                        VEHICLE::SET_VEHICLE_DOORS_LOCKED(tv, 1);
                    }
                }
                if (s.silentBreakIn)
                {
                    if (veh.valid())
                        VEHICLE::SET_VEHICLE_ALARM(veh, false);
                    else if (poolsReady && (g_w12Tick & 7u) == 2u)
                    {
                        const Vec3 mp = ENTITY::GET_ENTITY_COORDS(ped);
                        const ShviGuid* rawV = nullptr;
                        const int32_t nv = (std::min)(g_framePools.GetVehs(rawV), 96);
                        for (int32_t i = 0; i < nv; ++i)
                        {
                            const Vehicle tv{ rawV[i].lo, rawV[i].hi };
                            if (!tv.valid() || !ENTITY::DOES_ENTITY_EXIST(tv)) continue;
                            const Vec3 vp = ENTITY::GET_ENTITY_COORDS(tv);
                            const float dx = vp.x - mp.x, dy = vp.y - mp.y, dz = vp.z - mp.z;
                            if (dx * dx + dy * dy + dz * dz <= 64.0f)
                                VEHICLE::SET_VEHICLE_ALARM(tv, false);
                        }
                    }
                }
                if (s.autoWalk && !veh.valid() && !menuOpen)
                {
                    if ((g_w12Tick & 7u) == 0u)
                        PLAYER::SIMULATE_PLAYER_INPUT_GAIT(0, 1.0f, 350, 0.0f, false, false);
                    g_applied.autoWalk = true;
                }
                else if (g_applied.autoWalk)
                {
                    PLAYER::RESET_PLAYER_INPUT_GAIT(0);
                    g_applied.autoWalk = false;
                }
                if (s.capsuleMode != 0)
                {
                    PED::SET_PED_CAPSULE(ped, s.capsuleMode == 1 ? 0.18f : 1.35f, true);
                    g_applied.capsuleMode = s.capsuleMode;
                }
                else if (g_applied.capsuleMode != 0)
                {
                    PED::SET_PED_CAPSULE(ped, 0.0f, false);
                    g_applied.capsuleMode = 0;
                }
                if (s.stiffNoIk != g_applied.stiffNoIk || (s.stiffNoIk && newPed))
                {
                    PED::_INVERSE_KINEMATICS_SET_DISABLED_FOR_PED(ped, 0, s.stiffNoIk);
                    PED::SET_PED_LEG_IK_MODE(ped, s.stiffNoIk ? 0 : 2);
                    g_applied.stiffNoIk = s.stiffNoIk;
                }
                if (s.spotlessShield != g_applied.spotlessShield || (s.spotlessShield && newPed))
                {
                    PED::SET_ENABLE_PED_ENVEFF_SCALE(ped, !s.spotlessShield);
                    g_applied.spotlessShield = s.spotlessShield;
                }
                if (s.keepEngOnExitPcf != g_applied.keepEngOnExitPcf || (s.keepEngOnExitPcf && newPed))
                {
                    PED::SET_PED_CONFIG_FLAG(ped, 72, s.keepEngOnExitPcf);
                    g_applied.keepEngOnExitPcf = s.keepEngOnExitPcf;
                }
                if (s.wildlifeTruce != g_applied.wildlifeTruce || (s.wildlifeTruce && newPed))
                {
                    PED::SET_PED_CONFIG_FLAG(ped, 640, s.wildlifeTruce);
                    g_applied.wildlifeTruce = s.wildlifeTruce;
                }
                if (s.agileVehBail != g_applied.agileVehBail || (s.agileVehBail && newPed))
                {
                    PED::SET_PED_CONFIG_FLAG(ped, 44, s.agileVehBail);
                    PED::SET_PED_CONFIG_FLAG(ped, 64, s.agileVehBail);
                    g_applied.agileVehBail = s.agileVehBail;
                }
                if (s.ignoreAutoDoors != g_applied.ignoreAutoDoors || (s.ignoreAutoDoors && newPed))
                {
                    PED::SET_PED_IS_IGNORED_BY_AUTO_OPEN_DOORS(ped, s.ignoreAutoDoors);
                    g_applied.ignoreAutoDoors = s.ignoreAutoDoors;
                }
                if (s.noPadShake)
                    PAD::STOP_CONTROL_SHAKE(0);

                if (s.lockInteriorRoom)
                {
                    if (g_lockedInteriorId != 0 && !INTERIOR::IS_VALID_INTERIOR(g_lockedInteriorId))
                        g_lockedInteriorId = 0;
                    if (!g_applied.lockInteriorRoom || g_lockedInteriorId == 0)
                    {
                        const int curInt = INTERIOR::GET_INTERIOR_FROM_ENTITY(ped);
                        if (curInt != 0 && INTERIOR::IS_VALID_INTERIOR(curInt))
                        {
                            g_lockedInteriorId = curInt;
                            g_lockedRoomKey = INTERIOR::GET_ROOM_KEY_FROM_ENTITY(ped);
                            g_applied.lockInteriorRoom = true;
                        }
                    }
                    if (g_lockedInteriorId != 0 && INTERIOR::IS_VALID_INTERIOR(g_lockedInteriorId))
                    {
                        INTERIOR::FORCE_ROOM_FOR_ENTITY(ped, g_lockedInteriorId);
                        INTERIOR::RETAIN_ENTITY_IN_INTERIOR(ped, g_lockedInteriorId);
                    }
                }
                else if (g_applied.lockInteriorRoom)
                {
                    INTERIOR::CLEAR_ROOM_FOR_ENTITY(ped);
                    g_lockedInteriorId = 0;
                    g_lockedRoomKey = 0;
                    g_applied.lockInteriorRoom = false;
                }

                if (s.fireSanctuary && (g_w12Tick & 3u) == 0u)
                {
                    const Vec3 myPos = ENTITY::GET_ENTITY_COORDS(ped);
                    if (std::isfinite(myPos.x))
                    {
                        if (ENTITY::IS_ENTITY_ON_FIRE(ped) || ENTITY::_IS_ENTITY_BEING_DAMAGED_BY_FIRE(ped))
                            ENTITY::STOP_ENTITY_FIRE(ped);
                        if (veh.valid() && (ENTITY::IS_ENTITY_ON_FIRE(veh) || ENTITY::_IS_ENTITY_BEING_DAMAGED_BY_FIRE(veh)))
                            ENTITY::STOP_ENTITY_FIRE(veh);
                        if (WORLD::GET_NUMBER_OF_FIRES_IN_RANGE(myPos, 10.0f) > 0)
                            WORLD::STOP_FIRE_IN_RANGE(myPos, 10.0f);
                    }
                }

                if (s.apEngineBuster && PLAYER::IS_PLAYER_FREE_AIMING(0))
                {
                    Entity aimed{};
                    if (PLAYER::GET_ENTITY_PLAYER_IS_FREE_AIMING_AT(0, &aimed) && aimed.valid() &&
                        ENTITY::DOES_ENTITY_EXIST(aimed) && ENTITY::IS_ENTITY_A_VEHICLE(aimed))
                        VEHICLE::SET_FORCE_VEHICLE_ENGINE_DAMAGE_BY_BULLET(aimed, true);
                }

                if (g_grappleActive)
                {
                    const Entity mover = veh.valid() ? veh : ped;
                    const int curMode = kSpecialGuns[std::clamp(s.specialGunMode, 0, kSpecialGunCount - 1)].modeId;
                    if (ENTITY::IS_ENTITY_DEAD(ped) || s.noclip || curMode != 21 || g_grappleEnt == mover)
                    {
                        g_grappleActive = false;
                        g_grappleEnt = Entity{};
                    }
                    else
                    {
                        if (g_grappleEnt.valid() && ENTITY::DOES_ENTITY_EXIST(g_grappleEnt))
                            g_grappleAnchor = ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(g_grappleEnt, g_grappleLocalOff);
                        const Vec3 cur = ENTITY::GET_ENTITY_COORDS(mover);
                        const float dx = g_grappleAnchor.x - cur.x, dy = g_grappleAnchor.y - cur.y, dz = g_grappleAnchor.z - cur.z;
                        const float d = std::sqrt(dx * dx + dy * dy + dz * dz);
                        if (!std::isfinite(d) || d < 2.6f || --g_grappleTicks <= 0 || PAD::GET_CONTROL_UNBOUND_NORMAL(0, 0xD9D0E1C0u) > 0.6f)
                        {
                            if (std::isfinite(d) && d < 2.6f)
                                ENTITY::SET_ENTITY_VELOCITY(mover, { 0.0f, 0.0f, 0.5f });
                            g_grappleActive = false;
                            g_grappleEnt = Entity{};
                        }
                        else
                        {
                            const float pull = std::clamp(d * 1.15f, 14.0f, 38.0f);
                            ENTITY::SET_ENTITY_VELOCITY(mover, { dx / d * pull, dy / d * pull, dz / d * pull + 1.8f });
                        }
                    }
                }

                if (s.publicEnemyNo1 != g_applied.publicEnemyNo1 || (s.publicEnemyNo1 && newPed))
                {
                    ENTITY::SET_ENTITY_IS_TARGET_PRIORITY(ped, s.publicEnemyNo1);
                    g_applied.publicEnemyNo1 = s.publicEnemyNo1;
                }

                if (s.navmeshBubble)
                {
                    const Vec3 mp = ENTITY::GET_ENTITY_COORDS(ped);
                    if (std::isfinite(mp.x))
                    {
                        if (g_navBlockId < 0)
                        {
                            g_navBlockId = WORLD::ADD_NAVMESH_BLOCKING_OBJECT(mp, { 8.0f, 8.0f, 4.0f }, 0.0f, 7);
                            g_navBlockPos = mp;
                            g_applied.navmeshBubble = true;
                        }
                        else if ((g_w12Tick & 7u) == 2u)
                        {
                            const float dx = mp.x - g_navBlockPos.x, dy = mp.y - g_navBlockPos.y;
                            if (dx * dx + dy * dy > 4.0f)
                            {
                                WORLD::UPDATE_NAVMESH_BLOCKING_OBJECT(g_navBlockId, mp, { 8.0f, 8.0f, 4.0f }, 0.0f, 7);
                                g_navBlockPos = mp;
                            }
                        }
                    }
                }
                else if (g_applied.navmeshBubble)
                {
                    StopNavmeshBubble();
                }

                if (s.policeSanctuary)
                {
                    if (!g_applied.policeSanctuary)
                    {
                        WORLD::SET_POLICE_DISPATCH_DISABLED(true);
                        g_applied.policeSanctuary = true;
                    }
                    WORLD::SUPPRESS_CRIME_REPORTS_THIS_FRAME();
                    if ((g_w12Tick & 7u) == 2u && PLAYER::GET_PLAYER_WANTED_LEVEL(ped) > 0)
                        PLAYER::CLEAR_PLAYER_WANTED_LEVEL(ped);
                }
                else if (g_applied.policeSanctuary)
                {
                    StopPoliceSanctuary(s.policeOff);
                }
            }

            if (veh.valid())
            {
                if (s.vehUnderglow && s.vehUnderglowCol != 0)
                {
                    const Vec3 vpF = ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(veh, { 0.0f,  1.15f, -0.05f });
                    const Vec3 vpR = ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(veh, { 0.0f, -1.15f, -0.05f });
                    int r = 0, g = 220, b = 255;
                    ColorPresetRgb(s.vehUnderglowCol, g_w12Tick, r, g, b);
                    GRAPHICS::DRAW_LIGHT_WITH_RANGE(vpF, r, g, b, 6.0f, 18.0f);
                    GRAPHICS::DRAW_LIGHT_WITH_RANGE(vpR, r, g, b, 6.0f, 18.0f);
                }
                if (std::fabs(s.vehAirDragMult - g_applied.vehAirDragMult) > 0.05f || (std::fabs(s.vehAirDragMult - 1.0f) > 0.05f && newVeh))
                {
                    PLAYER::SET_AIR_DRAG_MULTIPLIER_FOR_PLAYERS_VEHICLE(0, std::clamp(s.vehAirDragMult, 1.0f, 50.0f));
                    g_applied.vehAirDragMult = s.vehAirDragMult;
                }
                if (s.vehElsStage != g_applied.vehElsStage || (s.vehElsStage != 0 && newVeh))
                {
                    if (s.vehElsStage > 0) VEHICLE::SET_VEHICLE_SIREN(veh, true);
                    else if (!s.vehSiren)  VEHICLE::SET_VEHICLE_SIREN(veh, false);
                    VEHICLE::_SET_VEHICLE_EMERGENCY_LIGHT_STAGE(veh, s.vehElsStage, 0, 0);
                    g_applied.vehElsStage = s.vehElsStage;
                }
                if (s.vehTaxiSign != g_applied.vehTaxiSign || (s.vehTaxiSign && newVeh))
                {
                    VEHICLE::_SET_TAXI_LIGHTS(veh, s.vehTaxiSign);
                    g_applied.vehTaxiSign = s.vehTaxiSign;
                }
                if (s.vehForceHd != g_applied.vehForceHd || (s.vehForceHd && newVeh))
                {
                    VEHICLE::SET_FORCE_HD_VEHICLE(veh, s.vehForceHd);
                    g_applied.vehForceHd = s.vehForceHd;
                }
                if (s.vehUntargetable != g_applied.vehUntargetable || (s.vehUntargetable && newVeh))
                {
                    VEHICLE::SET_VEHICLE_CAN_BE_TARGETTED(veh, !s.vehUntargetable);
                    VEHICLE::SET_VEHICLE_NOT_STEALABLE_AMBIENTLY(veh, s.vehUntargetable);
                    g_applied.vehUntargetable = s.vehUntargetable;
                }
                if (s.vehAutoCopRadio && (!g_applied.vehAutoCopRadio || newVeh))
                {
                    VEHICLE::SET_VEH_HAS_NORMAL_RADIO(veh);
                    g_applied.vehAutoCopRadio = true;
                }
                else if (!s.vehAutoCopRadio)
                {
                    g_applied.vehAutoCopRadio = false;
                }
                if (s.vehVtolNozzle >= 0.0f)
                    VEHICLE::SET_VEHICLE_FLIGHT_NOZZLE_POSITION(veh, s.vehVtolNozzle, false);
                if (s.vehForkHeight >= 0.0f)
                    VEHICLE::SET_FORKLIFT_FORK_HEIGHT(veh, s.vehForkHeight);
                if (s.vehTowArmHeight >= 0.0f)
                    VEHICLE::_SET_VEHICLE_TOW_TRUCK_ARM_POSITION(veh, s.vehTowArmHeight);
                if (s.boatForceAnchor != g_applied.boatForceAnchor || (s.boatForceAnchor && newVeh))
                {
                    VEHICLE::SET_BOAT_ANCHOR_EX(veh, s.boatForceAnchor);
                    VEHICLE::SET_BOAT_ANCHOR_FORCE(veh, s.boatForceAnchor ? 100.0f : 1.0f);
                    g_applied.boatForceAnchor = s.boatForceAnchor;
                }
                if (s.vehHornEnabled != g_applied.vehHornEnabled || (!s.vehHornEnabled && newVeh))
                {
                    AUDIO::SET_HORN_ENABLED(veh, s.vehHornEnabled);
                    g_applied.vehHornEnabled = s.vehHornEnabled;
                }
                if (s.vehShockBumper && poolsReady && ENTITY::HAS_ENTITY_COLLIDED_WITH_ANYTHING(veh) &&
                    ENTITY::_GET_COLLISION_INTENSITY(veh) > 0.35f)
                {
                    const Vec3 vp = ENTITY::GET_ENTITY_COORDS(veh);
                    const ShviGuid* rawV = nullptr;
                    const int32_t nv = (std::min)(g_framePools.GetVehs(rawV), 128);
                    for (int32_t i = 0; i < nv; ++i)
                    {
                        const Vehicle cv{ rawV[i].lo, rawV[i].hi };
                        if (!IsSafeChaosVehicle(cv, veh)) continue;
                        const Vec3 cp = ENTITY::GET_ENTITY_COORDS(cv);
                        const float dx = cp.x - vp.x, dy = cp.y - vp.y, dz = cp.z - vp.z;
                        const float d2 = dx * dx + dy * dy + dz * dz;
                        if (d2 > 0.25f && d2 < 144.0f)
                        {
                            const float inv = 34.0f / std::sqrt(d2);
                            ENTITY::SET_ENTITY_VELOCITY(cv, { dx * inv, dy * inv, 11.0f });
                        }
                    }
                }
            }
            else if (std::fabs(g_applied.vehAirDragMult - 1.0f) > 0.05f)
            {
                PLAYER::SET_AIR_DRAG_MULTIPLIER_FOR_PLAYERS_VEHICLE(0, 1.0f);
                g_applied.vehAirDragMult = 1.0f;
            }

            if (std::fabs(s.bulletVfxScale - g_applied.bulletVfxScale) > 0.05f ||
                (std::fabs(s.bulletVfxScale - 1.0f) > 0.05f && (g_w12Tick & 31u) == 0u))
            {
                GRAPHICS::SET_PARTICLE_FX_BULLET_IMPACT_SCALE(s.bulletVfxScale);
                g_applied.bulletVfxScale = s.bulletVfxScale;
            }
            if (s.pauseMapZoomLock != g_applied.pauseMapZoomLock)
            {
                MAP::_SET_PAUSEMAP_ZOOM_LOCK(s.pauseMapZoomLock);
                g_applied.pauseMapZoomLock = s.pauseMapZoomLock;
            }
            if (s.minimapZoomOver != g_applied.minimapZoomOver)
            {
                MAP::_SET_MINIMAP_ZOOM_OVERRIDE(s.minimapZoomOver);
                g_applied.minimapZoomOver = s.minimapZoomOver;
            }
            if (s.hideAltimeter != g_applied.hideAltimeter)
            {
                MAP::_SET_MINIMAP_ALTIMETER_HIDE(s.hideAltimeter);
                g_applied.hideAltimeter = s.hideAltimeter;
            }
            if (s.hideInfoCards != g_applied.hideInfoCards || (s.hideInfoCards && newPed))
            {
                HUD::_SET_SHOW_INFO_CARD(0, !s.hideInfoCards);
                g_applied.hideInfoCards = s.hideInfoCards;
            }
            if (s.movieSubtitles != g_applied.movieSubtitles)
            {
                HUD::ENABLE_MOVIE_SUBTITLES(s.movieSubtitles);
                g_applied.movieSubtitles = s.movieSubtitles;
            }
            if (s.autoClearSpinner && (g_w12Tick & 7u) == 3u && HUD::BUSYSPINNER_IS_ON())
                GRAPHICS::BUSYSPINNER_OFF();

            constexpr float kD2R = 0.0174532925f;
            if (ped.valid() && !CAMERA::IS_SCREEN_FADED_OUT() && CAMERA::IS_GAMEPLAY_CAM_RENDERING())
            {
                if (s.camRigMode == 1)
                {
                    const float dt = std::clamp(WORLD::GET_FRAME_TIME(), 0.002f, 0.10f);
                    g_camOrbitDeg = std::fmod(g_camOrbitDeg + 45.0f * dt * 0.5f, 360.0f);
                    CAMERA::_SET_GAMEPLAY_CAM_RELATIVE_HEADING_AND_PITCH(WrapPi(g_camOrbitDeg * kD2R), -10.0f * kD2R, 1.0f);
                }
                else if (s.camRigMode == 2)
                {
                    CAMERA::_SET_GAMEPLAY_CAM_RELATIVE_HEADING_AND_PITCH(3.14159265f, -4.0f * kD2R, 1.0f);
                }
                else if (s.camRigMode == 3)
                {
                    if (s.hardCamDist == 0) CAMERA::_FORCE_FOLLOW_CAM_DISTANCE_OVERRIDE(2);
                    CAMERA::_SET_GAMEPLAY_CAM_RELATIVE_HEADING_AND_PITCH(0.0f, -65.0f * kD2R, 1.0f);
                }
                else if (g_applied.camRigMode != 0)
                {
                    if (g_applied.camRigMode == 3 && s.hardCamDist == 0)
                        CAMERA::_CLEAR_FOLLOW_CAM_DISTANCE_OVERRIDE();
                    CAMERA::_SET_GAMEPLAY_CAM_RELATIVE_HEADING_AND_PITCH(0.0f, 0.0f, 0.35f);
                }
                g_applied.camRigMode = s.camRigMode;
            }
            if (s.hardCamDist != g_applied.hardCamDist)
            {
                if (s.hardCamDist == 0) CAMERA::_CLEAR_FOLLOW_CAM_DISTANCE_OVERRIDE();
                else                    CAMERA::_FORCE_FOLLOW_CAM_DISTANCE_OVERRIDE(s.hardCamDist - 1);
                g_applied.hardCamDist = s.hardCamDist;
            }
            if (s.autoClearGrade && s.filterIdx == 0 && s.fpsBoostPreset == 0 && (g_w12Tick & 7u) == 4u)
            {
                if (GRAPHICS::GET_TIMECYCLE_MODIFIER_INDEX() >= 0)
                    GRAPHICS::CLEAR_TIMECYCLE_MODIFIER();
            }

            if (s.persistCarConv != g_applied.persistCarConv)
            {
                AUDIO::SET_VEHICLE_CONVERSATIONS_PERSIST(s.persistCarConv, s.persistCarConv, s.persistCarConv);
                g_applied.persistCarConv = s.persistCarConv;
            }

            if (std::fabs(s.parkedVehDensity - 1.0f) > 0.01f)
                WORLD::SET_PARKED_VEHICLE_DENSITY_MULTIPLIER_THIS_FRAME(s.parkedVehDensity);
            if (std::fabs(s.trafficVehDensity - 1.0f) > 0.01f)
                WORLD::SET_RANDOM_VEHICLE_DENSITY_MULTIPLIER_THIS_FRAME(s.trafficVehDensity);
            if (std::fabs(s.scenarioPedDens - 1.0f) > 0.01f)
                WORLD::SET_SCENARIO_PED_DENSITY_MULTIPLIER_THIS_FRAME(std::clamp(s.scenarioPedDens, 0.0f, 1.0f));

            const bool needW12PedPass = s.enemiesDropWpns || s.hunterTrails || s.tameWildlife || s.avianMode != 0
                || s.piedPiperCrowd || s.stareDownAura || s.buoyantRagdolls || s.noPedCarDodge || s.muteScriptSpeech;
            if (needW12PedPass && ped.valid() && poolsReady && (g_w12Tick & 7u) == 5u)
            {
                const bool slowTaskPass = ((g_w12Tick & 31u) == 5u);
                const Vec3 myPos = ENTITY::GET_ENTITY_COORDS(ped);
                if (std::isfinite(myPos.x))
                {
                    Vec3 birdTarget{ myPos.x, myPos.y, myPos.z + 2.0f };
                    if (s.avianMode == 2 && slowTaskPass)
                    {
                        ShotHit sh{};
                        if (ResolveShotPureNative(ped, veh, sh) && sh.hasPoint)
                            birdTarget = { sh.pos.x, sh.pos.y, sh.pos.z + 1.5f };
                    }
                    const ShviGuid* rawP = nullptr;
                    const int32_t np = (std::min)(g_framePools.GetPeds(rawP), 160);
                    int budget = 0;
                    for (int32_t i = 0; i < np && budget < 40; ++i)
                    {
                        const Ped p{ rawP[i].lo, rawP[i].hi };
                        if (!p.valid() || p == ped || !ENTITY::DOES_ENTITY_EXIST(p) || ENTITY::IS_ENTITY_DEAD(p)) continue;
                        const Vec3 pp = ENTITY::GET_ENTITY_COORDS(p);
                        if (!std::isfinite(pp.x)) continue;
                        const float dx = pp.x - myPos.x, dy = pp.y - myPos.y, dz = pp.z - myPos.z;
                        if (dx * dx + dy * dy + dz * dz > 4900.0f) continue;
                        ++budget;

                        if (s.hunterTrails) ENTITY::_ADD_ENTITY_TRACKING_TRAILS(p);
                        if (s.tameWildlife && slowTaskPass && PED::GET_IS_ANIMAL(p))
                        {
                            PED::_SET_ANIMAL_IS_WILD(p, false);
                            PED::TASK_ANIMAL_UNALERTED(p);
                        }
                        if (s.avianMode != 0 && slowTaskPass && PED::_GET_IS_BIRD(p))
                        {
                            if (s.avianMode == 1)      PED::TASK_FLYING_CIRCLE(p, 2.0f, { myPos.x, myPos.y, myPos.z + 10.0f }, 12.0f, 0.0f);
                            else if (s.avianMode == 2) PED::TASK_FLY_TO_COORD(p, 2.0f, birdTarget, false, 0);
                            else                       PED::TASK_FLY_AWAY(p, ped);
                        }
                        if (IsSafeChaosPed(p, ped))
                        {
                            if (s.enemiesDropWpns)
                            {
                                WEAPON::SET_ALLOW_ANY_WEAPON_DROP(p, true);
                                WEAPON::SET_PED_DROPS_WEAPONS_WHEN_DEAD(p, true, true);
                            }
                            if (s.piedPiperCrowd && slowTaskPass)
                                PED::TASK_FOLLOW_TO_OFFSET_OF_ENTITY(p, ped, { static_cast<float>((i % 5) - 2) * 2.0f, -3.0f - static_cast<float>(i % 4) * 1.5f, 0.0f }, 2.0f, 4000, 1.5f, true, 0);
                            else if (s.stareDownAura && slowTaskPass)
                                PED::TASK_TURN_PED_TO_FACE_ENTITY(p, ped, 3500);
                            if (s.buoyantRagdolls)
                            {
                                PED::SET_PED_CONFIG_FLAG(p, 477, true);
                                if (g_w12PcfPeds.size() < 96 && std::find(g_w12PcfPeds.begin(), g_w12PcfPeds.end(), p) == g_w12PcfPeds.end())
                                    g_w12PcfPeds.push_back(p);
                            }
                            if (s.noPedCarDodge)
                            {
                                PED::SET_PED_CONFIG_FLAG(p, 135, true);
                                PED::SET_PED_CONFIG_FLAG(p, 229, true);
                                if (g_w12PcfPeds.size() < 96 && std::find(g_w12PcfPeds.begin(), g_w12PcfPeds.end(), p) == g_w12PcfPeds.end())
                                    g_w12PcfPeds.push_back(p);
                            }
                            if (s.muteScriptSpeech)
                            {
                                AUDIO::SET_IS_SCRIPTED_SPEECH_DISABLED(p, true);
                                if (g_w12ScriptMutedPeds.size() < 96 && std::find(g_w12ScriptMutedPeds.begin(), g_w12ScriptMutedPeds.end(), p) == g_w12ScriptMutedPeds.end())
                                    g_w12ScriptMutedPeds.push_back(p);
                            }
                        }
                    }
                }
            }
            if (s.muteScriptSpeech) g_applied.muteScriptSpeech = true;
            else if (g_applied.muteScriptSpeech || !g_w12ScriptMutedPeds.empty())
            {
                for (const Ped& p : g_w12ScriptMutedPeds)
                    if (p.valid() && ENTITY::DOES_ENTITY_EXIST(p)) AUDIO::SET_IS_SCRIPTED_SPEECH_DISABLED(p, false);
                g_w12ScriptMutedPeds.clear();
                g_applied.muteScriptSpeech = false;
            }
            if (s.buoyantRagdolls) g_applied.buoyantRagdolls = true;
            else if (g_applied.buoyantRagdolls)
            {
                for (const Ped& p : g_w12PcfPeds)
                    if (p.valid() && ENTITY::DOES_ENTITY_EXIST(p)) PED::SET_PED_CONFIG_FLAG(p, 477, false);
                g_applied.buoyantRagdolls = false;
            }
            if (s.noPedCarDodge) g_applied.noPedCarDodge = true;
            else if (g_applied.noPedCarDodge)
            {
                for (const Ped& p : g_w12PcfPeds)
                    if (p.valid() && ENTITY::DOES_ENTITY_EXIST(p))
                    {
                        PED::SET_PED_CONFIG_FLAG(p, 135, false);
                        PED::SET_PED_CONFIG_FLAG(p, 229, false);
                    }
                g_applied.noPedCarDodge = false;
            }
            if (!s.buoyantRagdolls && !s.noPedCarDodge && !g_w12PcfPeds.empty())
                g_w12PcfPeds.clear();

            if (!g_bodyguards.empty())
            {
                if (s.bgGodMode != g_applied.bgGodMode)
                {
                    const Hash myRel = ped.valid() ? PED::GET_PED_RELATIONSHIP_GROUP_HASH(ped) : 0x6F0783F5u;
                    for (const Ped& bg : g_bodyguards)
                        if (bg.valid() && ENTITY::DOES_ENTITY_EXIST(bg))
                        {
                            ENTITY::SET_ENTITY_INVINCIBLE(bg, s.bgGodMode);
                            ENTITY::SET_ENTITY_CAN_BE_DAMAGED_BY_RELATIONSHIP_GROUP(bg, !s.bgGodMode, myRel ? myRel : 0x6F0783F5u);
                        }
                    g_applied.bgGodMode = s.bgGodMode;
                }
                if (s.bgFormation != g_applied.bgFormIdx && ped.valid())
                {
                    const Guid grp = PED::GET_PED_GROUP_INDEX(ped);
                    if (IsValidDirectPlayerGroup(grp))
                        PED::SET_GROUP_FORMATION(grp, std::clamp(s.bgFormation, 0, 3));
                    g_applied.bgFormIdx = s.bgFormation;
                }
                if (s.bgAggroDecoy != g_applied.bgAggroDecoy)
                {
                    for (const Ped& bg : g_bodyguards)
                        if (bg.valid() && ENTITY::DOES_ENTITY_EXIST(bg))
                            PED::SET_PED_CONFIG_FLAG(bg, 24, s.bgAggroDecoy);
                    g_applied.bgAggroDecoy = s.bgAggroDecoy;
                }
                if ((s.bgConvoyEscort || s.bgAggroDecoy) && (g_w12Tick & 31u) == 6u)
                {
                    for (const Ped& bg : g_bodyguards)
                    {
                        if (!bg.valid() || !ENTITY::DOES_ENTITY_EXIST(bg)) continue;
                        PED::SET_PED_CONFIG_FLAG(bg, 24, s.bgAggroDecoy);
                        if (s.bgConvoyEscort && veh.valid() && PED::IS_PED_IN_ANY_VEHICLE(bg))
                        {
                            const Vehicle bv = PED::GET_VEHICLE_PED_IS_USING(bg);
                            if (bv.valid() && bv != veh)
                            {
                                PED::SET_DRIVER_ABILITY(bg, 1.0f);
                                PED::SET_DRIVER_RACING_MODIFIER(bg, 1.0f);
                                PED::TASK_VEHICLE_ESCORT(bg, bv, veh, -1, 32.0f, 786603, 10.0f);
                            }
                        }
                    }
                }
            }
        }

        void RestoreAllState()
        {
            shviClearAllControlLocks();
            g_controlsWereLocked = false;
            const Ped ped = PLAYER::GET_PLAYER_PED(0);
            if (ped.valid())
            {
                if (g_animPhase != StreamPhase::Idle) StopActiveAnim(ped);
                if (g_facePhase != StreamPhase::Idle) ClearActiveFace(ped);
                if (g_applied.godMode)        { ENTITY::SET_ENTITY_INVINCIBLE(ped, false); PLAYER::SET_PLAYER_INVINCIBLE(ped, false); ENTITY::SET_ENTITY_CAN_BE_DAMAGED(ped, true); }
                if (g_applied.damageProofs)   ENTITY::SET_ENTITY_PROOFS(ped, 0, false);
                if (g_applied.infStamina)     { PED::SET_PED_CONFIG_FLAG(ped, 540, false); PED::SET_STAMINA_DEPLETION_MULTIPLIER(ped, 1.0f); }
                if (std::fabs(g_applied.stamRechMult - 1.0f) > 0.05f) PED::SET_STAMINA_RECHARGE_MULTIPLIER(ped, 1.0f);
                if (g_applied.noRagdoll)      { PED::SET_PED_CAN_RAGDOLL(ped, true); PED::CLEAR_PED_RAGDOLL_BLOCKING_FLAGS(ped, 0x1FF7FFu); }
                if (g_applied.noCritHits)     { PED::SET_PED_CONFIG_FLAG(ped, 209, false); PED::_SET_PED_HEADSHOT_DAMAGE_MULTIPLIER(ped, 1.0f); }
                if (g_applied.bulletproofInVeh) PED::SET_PED_CONFIG_FLAG(ped, 216, true);
                if (g_applied.ironJaw)        PED::SET_PED_CONFIG_FLAG(ped, 26, false);
                if (g_applied.skydiveBail)    PED::SET_PED_CONFIG_FLAG(ped, 65, false);
                if (g_applied.interiorSprint) PED::RESET_PED_MAX_MOVE_BLEND_RATIO(ped);
                if (g_applied.autoSprint)     PED::RESET_PED_MIN_MOVE_BLEND_RATIO(ped);
                if (g_applied.infBreath)      PED::SET_PED_MAX_TIME_UNDERWATER(ped, -1.0f);
                if (g_applied.elementImmune)
                {
                    PED::SET_PED_DAMAGE_TYPE_MULTIPLIER(ped, 8, 1.0f);
                    PED::SET_PED_DAMAGE_TYPE_MULTIPLIER(ped, 10, 1.0f);
                    PED::SET_PED_DAMAGE_TYPE_MULTIPLIER(ped, 11, 1.0f);
                    PED::SET_PED_CONFIG_FLAG(ped, 211, true);
                    PED::SET_PED_CONFIG_FLAG(ped, 213, true);
                    PED::SET_PED_CONFIG_FLAG(ped, 206, false);
                }
                if (g_applied.antiGrab)       { PED::SET_PED_CONFIG_FLAG(ped, 105, false); PED::SET_PED_CONFIG_FLAG(ped, 3, false); PED::SET_PED_CONFIG_FLAG(ped, 242, false); }
                if (g_applied.blastImmunity || g_applied.explosiveMelee)
                {
                    PED::SET_PED_DAMAGE_TYPE_MULTIPLIER(ped, 7, 1.0f);
                    PED::SET_PED_DAMAGE_TYPE_MULTIPLIER(ped, 12, 1.0f);
                    PED::SET_PED_CONFIG_FLAG(ped, 59, false);
                }
                if (g_applied.mutePainAudio)  PED::DISABLE_PED_PAIN_AUDIO(ped, false);
                if (g_applied.noSeatShuffle)  PED::SET_PED_CONFIG_FLAG(ped, 51, false);
                if (g_applied.playerInvis)    ENTITY::SET_ENTITY_VISIBLE(ped, true);
                if (g_applied.playerGhost)    ENTITY::RESET_ENTITY_ALPHA(ped);
                if (g_applied.playerNoCol)    ENTITY::SET_ENTITY_COMPLETELY_DISABLE_COLLISION(ped, true, true);
                if (g_applied.everyoneIgnore) PLAYER::SET_EVERYONE_IGNORE_PLAYER(ped, false);
                if (g_applied.silentSteps)    PED::SET_PED_CONFIG_FLAG(ped, 61, true);
                if (std::fabs(g_applied.regenMult - 1.0f) > 0.05f) PLAYER::SET_PLAYER_HEALTH_RECHARGE_MULTIPLIER(0, 1.0f);
                if (std::fabs(g_applied.playerTimeScale - 1.0f) > 0.02f) PLAYER::RESET_PLAYER_TIME_SCALE_OVERRIDE(0);
                if (g_applied.drunkWalk)      PED::SET_PED_DRUNKNESS(ped, 0, 0.0f);
                if (g_applied.injuredWalk)    PED::FAKE_SET_PED_LOCO_INJURED(ped, false, 0.0f);
                if (g_applied.actionStance)   PED::SET_PED_USING_ACTION_MODE(ped, false, -1);
                if (g_applied.hideWeapon)     WEAPON::SET_PED_CURRENT_WEAPON_VISIBLE(ped, true);
                if (g_applied.wantedDiff >= 0.0f) PLAYER::RESET_WANTED_LEVEL_DIFFICULTY(ped);
                if (g_applied.factionIdx != 0) PED::SET_PED_RELATIONSHIP_GROUP_HASH(ped, 0x6F0783F5u);
                if (g_applied.freezePlayer || g_applied.noclip) ENTITY::FREEZE_ENTITY_POSITION(ped, false);
                if (g_applied.zeroGravity || g_applied.noclip)  ENTITY::SET_ENTITY_HAS_GRAVITY(ped, true);
                if (g_noclipMover.valid() && ENTITY::DOES_ENTITY_EXIST(g_noclipMover))
                {
                    ENTITY::FREEZE_ENTITY_POSITION(g_noclipMover, false);
                    ENTITY::SET_ENTITY_HAS_GRAVITY(g_noclipMover, true);
                }
                if (g_freezeMover.valid() && ENTITY::DOES_ENTITY_EXIST(g_freezeMover))
                    ENTITY::FREEZE_ENTITY_POSITION(g_freezeMover, false);
                g_noclipMover = Entity{};
                g_freezeMover = Entity{};
                if (g_applied.vehSeatbelt)    { PED::SET_PED_CAN_BE_KNOCKED_OFF_VEHICLE(ped, 1); PED::SET_PED_CONFIG_FLAG(ped, 1107, false); }
                if (g_applied.mobileRadio)    { AUDIO::TURN_ENTITY_RADIO_OFF(ped, true); AUDIO::SET_PED_MOBILE_RADIO(ped, false); }
                if (g_applied.pedHeightCm != 0) PED::SET_PED_HEIGHT_CM(ped, 180);
                if (g_applied.maxHealthBonus != 0) PED::SET_PED_MAX_HEALTH(ped, 200);
                if (std::fabs(g_applied.pedMoveRate - 1.0f) > 0.01f) PED::RESET_PED_MOVE_RATE_OVERRIDE(ped);
                if (std::fabs(g_applied.aiDmgTakenMult - 1.0f) > 0.05f) PLAYER::_SET_AI_PLAYER_DEFENSE_MODIFIER_AGAINST_AI(0, 1.0f);
                if (g_applied.infTrailVision) PLAYER::_MODIFY_INFINITE_TRAIL_VISION(ped, 0, false);
                if (g_applied.pedEmissive >= 0.0f) PED::SET_PED_EMISSIVE_SCALE(ped, -1.0f);
                if (g_applied.noWeaponDecals) ENTITY::SET_ENTITY_NOWEAPONDECALS(ped, false);
                if (g_applied.noReload)       WEAPON::SET_PED_INFINITE_AMMO_CLIP(ped, false);
                if (g_applied.infAmmoAll)     WEAPON::SET_PED_INFINITE_AMMO_ALL(ped, false);
                if (g_applied.wpnDmgHash != 0) WEAPON::SET_PED_WEAPON_DAMAGE_MODIFIER(ped, g_applied.wpnDmgHash, 1.0f);
                if (std::fabs(g_applied.accFloorMult - 1.0f) > 0.05f) PLAYER::_SET_PLAYER_LOCAL_ACCURACY_FLOOR_MODIFIER(0, 1.0f);
            }
            if (g_mobilePed.valid() && g_mobilePed != ped && ENTITY::DOES_ENTITY_EXIST(g_mobilePed))
            {
                AUDIO::TURN_ENTITY_RADIO_OFF(g_mobilePed, true);
                AUDIO::SET_PED_MOBILE_RADIO(g_mobilePed, false);
            }
            g_mobilePed = Ped{};
            for (const Hash fh : g_frozenStations)
                AUDIO::UNFREEZE_STATION(fh);
            g_frozenStations.clear();
            if (g_pendingMusicHash != 0)
            {
                AUDIO::CANCEL_MUSIC_EVENT(g_pendingMusicHash);
                g_pendingMusicHash  = 0;
                g_pendingMusicLabel = nullptr;
                g_pendingMusicTicks = 0;
            }
            if (g_hdAreaTicks > 0)
            {
                WORLD::CLEAR_HD_AREA();
                g_hdAreaTicks = 0;
            }
            g_pendingGroundWarp = false;
            const Hash rstMyRel = ped.valid() ? PED::GET_PED_RELATIONSHIP_GROUP_HASH(ped) : 0x6F0783F5u;
            for (const Ped& bg : g_bodyguards)
                if (bg.valid() && ENTITY::DOES_ENTITY_EXIST(bg))
                {
                    ENTITY::SET_ENTITY_INVINCIBLE(bg, false);
                    ENTITY::SET_ENTITY_CAN_BE_DAMAGED_BY_RELATIONSHIP_GROUP(bg, true, rstMyRel ? rstMyRel : 0x6F0783F5u);
                    PED::SET_PED_CONFIG_FLAG(bg, 222, false);
                    PED::SET_PED_CONFIG_FLAG(bg, 724, false);
                    PED::SET_PED_CONFIG_FLAG(bg, 24, false);
                    PED::REMOVE_PED_FROM_GROUP(bg);
                }
            g_bodyguards.clear();
            if (g_frozenNpc.valid() && ENTITY::DOES_ENTITY_EXIST(g_frozenNpc))
                ENTITY::FREEZE_ENTITY_POSITION(g_frozenNpc, false);
            g_frozenNpc = Ped{};
            ReleaseGravityGunTarget();
            DetachAllTrackedEntities();
            if (g_applied.npcRiot) StopNpcRiot();
            if (g_applied.friendlyGangs) StopFriendlyGangs();
            if (g_applied.gangWars) StopGangWars();
            if (g_applied.stormtrooperAi) StopStormtrooperAi();
            if (g_applied.worldZeroG) StopWorldZeroG();
            if (g_applied.worldFreeze) StopWorldFreeze();
            if (g_applied.npcDance) StopNpcDance();
            if (g_applied.blanksAura) StopBlanksAura();
            if (g_applied.drunkCity) StopDrunkCity();
            if (g_applied.pedGravityOrbit) StopPedGravityOrbit();
            if (g_applied.vehicleMagnet) StopVehicleMagnet();
            if (g_applied.trafficLightMode != 0) StopTrafficLightOverride();
            if (g_applied.streetlightMode != 0) StopStreetlightMode();
            if (!g_swerveVehs.empty()) StopSwerveTraffic();
            if (g_applied.quicksandTraffic || !g_quicksandVehs.empty()) StopQuicksandTraffic();
            if (g_applied.trafficLodBoost || !g_lodVehs.empty()) StopTrafficLodBoost();
            if (!g_w11Peds.empty()) StopW11Peds(true, State{});
            if (g_applied.flamingTires || g_petrolActive) StopFlamingTires();
            if (g_applied.foliageClearer || g_vegHandle >= 0) StopFoliageClearer();
            g_cachedLootHandles.clear();
            if (g_applied.noclip) STREAMING::CLEAR_FOCUS();
            if (g_applied.ghostHighway) WORLD::ENABLE_AMBIENT_ROAD_POPULATION();
            if (g_applied.fpsBoostPreset > 0 && g_applied.fpsBoostPreset < 5)
                GRAPHICS::_SET_TIMECYCLE_FADED_MODIFIER(kFpsPresetHashes[g_applied.fpsBoostPreset], 0, 0.0f);
            if (g_applied.disableLawResp) PLAYER::_SET_LAW_INCIDENT_RESPONSE_DISABLED(false);
            if (g_applied.vehSlipstream) VEHICLE::SET_ENABLE_VEHICLE_SLIPSTREAMING(false);
            if (g_applied.mutePoliceScanner) AUDIO::SET_POLICE_SCANNER_ENABLED(true);
            if (g_applied.defenseTier != 0) { for (int dt = 0; dt <= 18; ++dt) PLAYER::_SET_PLAYER_DEFENSE_TYPE_MODIFIER(0, dt, 1.0f); }
            if (ped.valid())
            {
                if (g_applied.upperBodyOnly)    PED::SET_PED_UPPER_BODY_DAMAGE_ONLY(ped, false);
                if (g_applied.infWaterTime)     PED::SET_PED_MAX_TIME_IN_WATER(ped, -1.0f);
                if (g_applied.noDownedWrithing) { PED::_ENABLE_PED_INJURED_ON_GROUND_BEHAVIOUR(ped); PED::SET_PED_CAN_BE_TARGETED_WHEN_INJURED(ped, true); }
                if (g_applied.autoWalk)         PLAYER::RESET_PLAYER_INPUT_GAIT(0);
                if (g_applied.capsuleMode != 0) PED::SET_PED_CAPSULE(ped, 0.0f, false);
                if (g_applied.stiffNoIk)        { PED::_INVERSE_KINEMATICS_SET_DISABLED_FOR_PED(ped, 0, false); PED::SET_PED_LEG_IK_MODE(ped, 2); }
                if (g_applied.spotlessShield)   PED::SET_ENABLE_PED_ENVEFF_SCALE(ped, true);
                if (g_applied.keepEngOnExitPcf) PED::SET_PED_CONFIG_FLAG(ped, 72, false);
                if (g_applied.wildlifeTruce)    PED::SET_PED_CONFIG_FLAG(ped, 640, false);
                if (g_applied.agileVehBail)     { PED::SET_PED_CONFIG_FLAG(ped, 44, false); PED::SET_PED_CONFIG_FLAG(ped, 64, false); }
                if (g_applied.ignoreAutoDoors)  PED::SET_PED_IS_IGNORED_BY_AUTO_OPEN_DOORS(ped, false);
                if (g_applied.lockInteriorRoom) INTERIOR::CLEAR_ROOM_FOR_ENTITY(ped);
                if (g_applied.publicEnemyNo1)   ENTITY::SET_ENTITY_IS_TARGET_PRIORITY(ped, false);
            }
            if (g_lastPartner.valid() && ENTITY::DOES_ENTITY_EXIST(g_lastPartner))
            {
                if (g_applied.partnerGod)       { ENTITY::SET_ENTITY_INVINCIBLE(g_lastPartner, false); PED::_SET_HEALTH_RECHARGE_MULTIPLIER(g_lastPartner, 1.0f); }
                if (g_applied.partnerInfAmmo)   { WEAPON::SET_PED_INFINITE_AMMO_ALL(g_lastPartner, false); WEAPON::SET_PED_INFINITE_AMMO_CLIP(g_lastPartner, false); }
                if (g_applied.partnerOverdrive) { PED::SET_PED_ACCURACY(g_lastPartner, 50); PED::SET_PED_CAN_RAGDOLL(g_lastPartner, true); PED::_SET_PED_HEADSHOT_DAMAGE_MULTIPLIER(g_lastPartner, 1.0f); }
            }
            g_lastPartner = Ped{};
            if (std::fabs(g_applied.bulletVfxScale - 1.0f) > 0.05f) GRAPHICS::SET_PARTICLE_FX_BULLET_IMPACT_SCALE(1.0f);
            if (std::fabs(g_applied.vehAirDragMult - 1.0f) > 0.05f) PLAYER::SET_AIR_DRAG_MULTIPLIER_FOR_PLAYERS_VEHICLE(0, 1.0f);
            if (g_applied.hardCamDist != 0) CAMERA::_CLEAR_FOLLOW_CAM_DISTANCE_OVERRIDE();
            if (g_applied.pauseMapZoomLock) MAP::_SET_PAUSEMAP_ZOOM_LOCK(false);
            if (g_applied.minimapZoomOver)  MAP::_SET_MINIMAP_ZOOM_OVERRIDE(false);
            if (g_applied.hideAltimeter)    MAP::_SET_MINIMAP_ALTIMETER_HIDE(false);
            if (g_applied.hideInfoCards)    HUD::_SET_SHOW_INFO_CARD(0, true);
            if (!g_applied.movieSubtitles)  HUD::ENABLE_MOVIE_SUBTITLES(true);
            if (g_applied.persistCarConv)   AUDIO::SET_VEHICLE_CONVERSATIONS_PERSIST(false, false, false);
            StopNavmeshBubble();
            StopPoliceSanctuary();
            RestoreAllHiddenObstacles();
            for (const Ped& p : g_w12ScriptMutedPeds)
                if (p.valid() && ENTITY::DOES_ENTITY_EXIST(p)) AUDIO::SET_IS_SCRIPTED_SPEECH_DISABLED(p, false);
            g_w12ScriptMutedPeds.clear();
            for (const Ped& p : g_w12PcfPeds)
                if (p.valid() && ENTITY::DOES_ENTITY_EXIST(p))
                {
                    PED::SET_PED_CONFIG_FLAG(p, 477, false);
                    PED::SET_PED_CONFIG_FLAG(p, 135, false);
                    PED::SET_PED_CONFIG_FLAG(p, 229, false);
                }
            g_w12PcfPeds.clear();
            g_grappleActive = false;
            g_grappleEnt = Entity{};
            g_ragdollQueue.clear();
            if (g_applied.lastVeh.valid() && ENTITY::DOES_ENTITY_EXIST(g_applied.lastVeh))
            {
                const bool isTrain = IsVehicleTrainOrRail(g_applied.lastVeh);
                const bool isLand  = IsVehicleLandMotorized(g_applied.lastVeh);
                if (g_applied.vehAutopilot || g_applied.vehCruise) { VEHICLE::CLEAR_VEHICLE_TASKS(g_applied.lastVeh); if (ped.valid()) PED::CLEAR_PED_TASKS(ped, false); }
                if (g_applied.noclip || g_applied.freezePlayer) ENTITY::FREEZE_ENTITY_POSITION(g_applied.lastVeh, false);
                if (g_applied.vehGod)       ApplyVehicleGod(g_applied.lastVeh, false);
                if (g_applied.vehBulletTyres) VEHICLE::SET_VEHICLE_TYRES_CAN_BURST(g_applied.lastVeh, true);
                if (g_applied.vehNoFires)
                {
                    VEHICLE::SET_DISABLE_VEHICLE_ENGINE_FIRES(g_applied.lastVeh, false);
                    VEHICLE::SET_DISABLE_VEHICLE_PETROL_TANK_DAMAGE(g_applied.lastVeh, false);
                    VEHICLE::SET_DISABLE_VEHICLE_PETROL_TANK_FIRES(g_applied.lastVeh, false);
                }
                if (g_applied.vehNoExplode)
                {
                    VEHICLE::SET_ALLOW_VEHICLE_EXPLODES_ON_CONTACT(g_applied.lastVeh, true);
                    VEHICLE::SET_VEHICLE_EXPLODES_ON_HIGH_EXPLOSION_DAMAGE(g_applied.lastVeh, true);
                }
                if (g_applied.vehNoGrav)    ENTITY::SET_ENTITY_HAS_GRAVITY(g_applied.lastVeh, true);
                if (g_applied.vehInvis)     ENTITY::SET_ENTITY_VISIBLE(g_applied.lastVeh, true);
                if (g_applied.vehGhost)     ENTITY::RESET_ENTITY_ALPHA(g_applied.lastVeh);
                if (g_applied.vehBurnout)   VEHICLE::SET_VEHICLE_BURNOUT(g_applied.lastVeh, false);
                if (g_applied.vehHandbrake && !isTrain) VEHICLE::SET_VEHICLE_HANDBRAKE(g_applied.lastVeh, false);
                if (g_applied.vehAntiLockon) VEHICLE::SET_VEHICLE_ALLOW_HOMING_MISSLE_LOCKON(g_applied.lastVeh, true);
                if (g_applied.vehNoDegrade) VEHICLE::SET_VEHICLE_ENGINE_CAN_DEGRADE(g_applied.lastVeh, true);
                if (g_applied.vehKeepEngOn) VEHICLE::SET_VEHICLE_KEEP_ENGINE_ON_WHEN_ABANDONED(g_applied.lastVeh, false);
                if (g_applied.vehSirenNoDrv) AUDIO::SET_SIREN_WITH_NO_DRIVER(g_applied.lastVeh, false);
                if (g_applied.vehNoStallSnd) AUDIO::ENABLE_STALL_WARNING_SOUNDS(g_applied.lastVeh, true);
                if (g_applied.boatAnchor)   VEHICLE::SET_BOAT_ANCHOR(g_applied.lastVeh, false);
                if (g_applied.vehSiren)     VEHICLE::SET_VEHICLE_SIREN(g_applied.lastVeh, false);
                if (g_applied.vehMuteSiren) VEHICLE::SET_VEHICLE_HAS_MUTED_SIRENS(g_applied.lastVeh, false);
                if (g_applied.vehIntLight)  VEHICLE::SET_VEHICLE_INTERIORLIGHT(g_applied.lastVeh, false);
                if (g_applied.vehLightMode != 0) { VEHICLE::SET_VEHICLE_LIGHTS(g_applied.lastVeh, 0); VEHICLE::SET_VEHICLE_FULLBEAM(g_applied.lastVeh, false); }
                if (g_applied.vehHazards)   { VEHICLE::SET_VEHICLE_INDICATOR_LIGHTS(g_applied.lastVeh, 0, false); VEHICLE::SET_VEHICLE_INDICATOR_LIGHTS(g_applied.lastVeh, 1, false); }
                if (g_applied.boatNoSink)   VEHICLE::SET_BOAT_SINKS_WHEN_WRECKED(g_applied.lastVeh, true);
                if (std::fabs(g_applied.vehPowerMult - 1.0f) > 0.01f) VEHICLE::SET_VEHICLE_CHEAT_POWER_INCREASE(g_applied.lastVeh, 1.0f);
                if (g_applied.vehTopSpeedPct > 0.5f) VEHICLE::MODIFY_VEHICLE_TOP_SPEED(g_applied.lastVeh, 0.0f);
                if (g_applied.vehGrip >= 0.0f) VEHICLE::SET_VEHICLE_FRICTION_OVERRIDE(g_applied.lastVeh, -1.0f);
                if (g_applied.vehLowered) { VEHICLE::_SET_VEHICLE_LOWERED_SUSPENSION(g_applied.lastVeh, false); VEHICLE::SET_CAN_ADJUST_GROUND_CLEARANCE(g_applied.lastVeh, false); }
                if (g_applied.vehWheelie) VEHICLE::SET_WHEELIE_ENABLED(g_applied.lastVeh, false);
                if (g_applied.vehGhostSiren) VEHICLE::SET_VEHICLE_ACT_AS_IF_HAS_SIREN_ON(g_applied.lastVeh, false);
                if (g_applied.vehRamSmash) VEHICLE::SET_VEHICLE_ACT_AS_IF_HIGH_SPEED_FOR_FRAG_SMASHING(g_applied.lastVeh, false);
                if (std::fabs(g_applied.vehLightGlow - 1.0f) > 0.05f) ENTITY::_SET_LIGHTS_INTENSITY_FOR_ENTITY(g_applied.lastVeh, 1.0f);
                if (g_applied.vehLightColor != 0) ENTITY::_SET_LIGHTS_COLOR_FOR_ENTITY(g_applied.lastVeh, 255, 255, 255);
                if (g_applied.vehTintColor != 0) VEHICLE::_SET_ENTITY_MATERIAL_TINT_RGB(g_applied.lastVeh, 255, 255, 255);
                if (g_applied.vehDriftMode) VEHICLE::_SET_VEHICLE_REDUCE_GRIP(g_applied.lastVeh, false);
                if (g_applied.vehDriftGear != 0 && isLand) VEHICLE::_SET_VEHICLE_GEAR_RANGE(g_applied.lastVeh, -1, 0);
                if (g_applied.vehBrakeLock) VEHICLE::_SET_VEHICLE_BRAKE_LOCK(g_applied.lastVeh, false);
                if (!g_applied.heliFlightAssist) VEHICLE::_SET_HELI_FLIGHT_ASSIST(g_applied.lastVeh, true);
                if (g_applied.boatAnchorDrive) VEHICLE::SET_BOAT_REMAINS_ANCHORED_WHILE_PLAYER_IS_DRIVER(g_applied.lastVeh, false, false);
                if (g_applied.vehAntiClimb) ENTITY::SET_CAN_CLIMB_ON_ENTITY(g_applied.lastVeh, true);
                if (!g_applied.trainStops && g_applied.vehIsTrain && isTrain) VEHICLE::SET_TRAIN_STOPS_FOR_STATIONS(g_applied.lastVeh, true);
                if (!g_applied.trainDestruct && g_applied.vehIsTrain && isTrain) VEHICLE::SET_TRAIN_DESTRUCTION_ENABLED(g_applied.lastVeh, true);
                if (g_applied.vehNoBreakDoors)
                    for (int d = 0; d < 6; ++d) VEHICLE::SET_DOOR_ALLOWED_TO_BE_BROKEN_OFF(g_applied.lastVeh, d, true);
                if (g_applied.boatStability >= 0.0f) VEHICLE::_SET_BOAT_STABILITY_SCALAR(g_applied.lastVeh, 1.0f);
                if (g_applied.boatLandProbeOff) VEHICLE::SET_BOAT_IGNORE_LAND_PROBES(g_applied.lastVeh, false);
                if (std::fabs(g_applied.vehRadioGain - 1.0f) > 0.05f) AUDIO::SET_ENTITY_RADIO_GAIN(g_applied.lastVeh, 1.0f, true);
                if (g_applied.vehElsStage != 0)
                {
                    VEHICLE::_SET_VEHICLE_EMERGENCY_LIGHT_STAGE(g_applied.lastVeh, 0, 0, 0);
                    VEHICLE::SET_VEHICLE_SIREN(g_applied.lastVeh, false);
                }
                if (g_applied.vehTaxiSign) VEHICLE::_SET_TAXI_LIGHTS(g_applied.lastVeh, false);
                if (g_applied.vehForceHd) VEHICLE::SET_FORCE_HD_VEHICLE(g_applied.lastVeh, false);
                if (g_applied.vehUntargetable) { VEHICLE::SET_VEHICLE_CAN_BE_TARGETTED(g_applied.lastVeh, true); VEHICLE::SET_VEHICLE_NOT_STEALABLE_AMBIENTLY(g_applied.lastVeh, false); }
                if (g_applied.boatForceAnchor) { VEHICLE::SET_BOAT_ANCHOR_EX(g_applied.lastVeh, false); VEHICLE::SET_BOAT_ANCHOR_FORCE(g_applied.lastVeh, 1.0f); }
                if (!g_applied.vehHornEnabled) AUDIO::SET_HORN_ENABLED(g_applied.lastVeh, true);
                if (g_applied.vehDanceDoors) VEHICLE::SET_VEHICLE_DOORS_SHUT(g_applied.lastVeh, false);
            }
            if (g_applied.neverWanted || g_applied.maxWantedCap != 6)
                PLAYER::SET_MAX_WANTED_LEVEL(g_origMaxWantedValid ? g_origMaxWanted : 5);
            if (g_applied.policeOff)    WORLD::SET_POLICE_DISPATCH_DISABLED(false);
            if (g_applied.noReports)    WORLD::SET_CRIME_REPORTS_DISABLED(false);
            if (g_applied.hoodView)     { CAMERA::CLEAR_HOOD_OVERRIDE(); CAMERA::SET_HOOD_VIEW(false); }
            if (g_applied.camRigMode == 3) CAMERA::_CLEAR_FOLLOW_CAM_DISTANCE_OVERRIDE();
            if (g_applied.camRigMode != 0) CAMERA::_SET_GAMEPLAY_CAM_RELATIVE_HEADING_AND_PITCH(0.0f, 0.0f, 0.35f);
            if (g_applied.nightVision)  GRAPHICS::SET_NIGHTVISION(false);
            if (g_applied.focusFx)      GRAPHICS::ANIMPOSTFX_STOP(0xC9B1AD37u);
            if (g_applied.worldFxIdx > 0 && g_applied.worldFxIdx < kWorldFxCount)
                GRAPHICS::ANIMPOSTFX_STOP(kWorldFxHashes[g_applied.worldFxIdx]);
            if (g_applied.camShakeIdx != 0) CAMERA::STOP_GAMEPLAY_CAM_SHAKING(true);
            if (g_applied.filterIdx != 0) GRAPHICS::CLEAR_TIMECYCLE_MODIFIER();
            if (g_applied.espNativeGlow) ClearNativeGlow();
            if (g_applied.firstPerson)  CAMERA::SET_FIRST_PERSON_VIEW(false);
            if (g_applied.bulletActive) AUDIO::DEACTIVATE_AUDIO_SLOWMO_MODE(0xB419D101u);
            if (std::fabs(g_applied.timeScale - 1.0f) > 0.01f || g_applied.bulletActive) WORLD::SET_TIME_SCALE(1.0f);
            if (std::fabs(g_applied.aiMeleeMult - 1.0f) > 0.05f) PED::RESET_AI_MELEE_WEAPON_DAMAGE_MODIFIER();
            if (g_applied.gravityMode != 0) WORLD::SET_GRAVITY_LEVEL(0);
            if (g_applied.densityCapBoost) { WORLD::SET_PARKED_VEHICLE_DENSITY_CAP(1.0f); WORLD::SET_AMBIENT_VEHICLE_DENSITY_CAP(1.0f); }
            if (!g_applied.randomCops)   WORLD::SET_CREATE_RANDOM_COPS(true);
            if (!g_applied.randomTrains) WORLD::SET_RANDOM_TRAINS(true);
            if (!g_applied.randomBoats)  WORLD::SET_RANDOM_BOATS(true);
            if (g_applied.farBlackout)   WORLD::SET_FAR_ARTIFICIAL_LIGHTS_DISABLED(false);
            if (g_applied.clockSpeedIdx != 2) CLOCK::SET_MILLISECONDS_PER_GAME_MINUTE(5000);
            if (g_applied.weatherLock)   WEATHER::SET_WEATHER_LOCK(false);
            if (g_applied.windSpeed >= 0.0f) WEATHER::SET_WIND_SPEED(-1.0f);
            if (g_applied.rainOverride >= 0.0f) WEATHER::SET_RAIN(-1.0f);
            if (g_applied.roadWetness >= 0.0f) WEATHER::RESET_ROAD_WETNESS();
            if (g_applied.puddleLevel >= 0.0f) WEATHER::RESET_PUDDLES();
            if (g_applied.calmWaterZone) WEATHER::RESET_WATER_CALM_ZONE();
            if (std::fabs(g_applied.seaLevel) > 0.05f) WEATHER::SET_SEA_LEVEL_OFFSET(0.0f);
            if (g_applied.oceanBeaufort >= 0) WEATHER::SET_OCEAN_BEAUFORT(-1, true);
            if (std::fabs(g_applied.waveCalm - 1.0f) > 0.01f) WEATHER::SET_OCEAN_WAVE_CALM_SCALER(1.0f);
            if (g_photoPhase != 0) { CAMERA::FREE_MEMORY_FOR_HIGH_QUALITY_PHOTO(); g_photoPhase = 0; }
            WORLD::CLEAR_HD_AREA();
            if (g_txdRequested)
            {
                TXD::SET_STREAMED_TXD_AS_NO_LONGER_NEEDED(TXD::kTxdBlip);
                g_txdRequested = false;
            }
            g_applied = {};
        }

        void GetSelectedPresetLoc(const State& s, Vec3& outPos, const char*& outLabel)
        {
            switch (g_lastLocCategory)
            {
            case 0:
            {
                const auto& l = kSafehouses[std::clamp(s.safehouseIdx, 0, kSafehouseCount - 1)];
                outPos = { l.x, l.y, l.z }; outLabel = l.label; return;
            }
            case 2:
            {
                const auto& l = kHotspots[std::clamp(s.hotspotIdx, 0, kHotspotCount - 1)];
                outPos = { l.x, l.y, l.z }; outLabel = l.label; return;
            }
            case 3:
            {
                const auto& l = kInteriors[std::clamp(s.interiorIdx, 0, kInteriorCount - 1)];
                outPos = { l.x, l.y, l.z }; outLabel = l.label; return;
            }
            case 4:
            {
                const auto& l = kShopsAndWrecks[std::clamp(s.shopWreckIdx, 0, kShopWreckCount - 1)];
                outPos = { l.x, l.y, l.z }; outLabel = l.label; return;
            }
            case 5:
            {
                const auto& l = kKeypadCodes[std::clamp(s.keypadIdx, 0, kKeypadCodeCount - 1)];
                outPos = { l.x, l.y, l.z }; outLabel = l.label; return;
            }
            default:
            {
                const auto& l = kLandmarks[std::clamp(s.landmarkIdx, 0, kLandmarkCount - 1)];
                outPos = { l.x, l.y, l.z }; outLabel = l.label; return;
            }
            }
        }

        void ExecuteOneShot(Cmd cmd, State& s, Ped ped, Vehicle veh)
        {
            const Entity mover = veh.valid() ? veh : ped;

            switch (cmd)
            {
            case Cmd::HealPlayer:
                if (ped.valid())
                {
                    const int maxHp = ENTITY::GET_ENTITY_MAX_HEALTH(ped);
                    ENTITY::SET_ENTITY_HEALTH(ped, maxHp > 0 ? maxHp : 200);
                    PED::SET_PED_STAMINA_FULL_FRACTION(ped, 1.0f);
                    PLAYER::SET_PLAYER_UNDERWATER_BREATH_PERCENT(0, 100.0f);
                    PED::CLEAR_PED_BLOOD_DAMAGE(ped);
                    PostToast("Health, stamina & breath restored");
                }
                break;

            case Cmd::ResetStamina:
                if (ped.valid()) { PED::RESET_PED_STAMINA(ped); PostToast("Stamina reset to full"); }
                break;

            case Cmd::TriggerSpecialAbility:
                if (ped.valid()) { PLAYER::SPECIAL_ABILITY_ACTIVATE(ped, 0); PostToast("Special ability triggered"); }
                break;

            case Cmd::ApplyBodyMuscle:
                if (ped.valid() && !WORLD::GET_IS_LOADING_SCREEN_ACTIVE())
                {
                    const int lvl = std::clamp(s.bodyMuscle, 0, 100);
                    PED::SET_ATTRIBUTE_BASE_RANK(ped, 29, lvl);
                    char msg[64];
                    std::snprintf(msg, sizeof(msg), "Body muscle set to %d (save-persistent)", lvl);
                    PostToast(msg);
                }
                break;

            case Cmd::ApplyBodyWeight:
                if (ped.valid() && !WORLD::GET_IS_LOADING_SCREEN_ACTIVE())
                {
                    const int lvl = std::clamp(s.bodyWeight, 0, 100);
                    PED::SET_ATTRIBUTE_BASE_RANK(ped, 14, lvl);
                    char msg[64];
                    std::snprintf(msg, sizeof(msg), "Body weight set to %d (save-persistent)", lvl);
                    PostToast(msg);
                }
                break;

            case Cmd::ApplyRelLevel:
                if (ped.valid() && !WORLD::GET_IS_LOADING_SCREEN_ACTIVE())
                {
                    const int lvl = std::clamp(s.relLevel, 1, 4);
                    PLAYER::SET_RELATIONSHIP_LEVEL(lvl - 1);
                    char msg[64];
                    std::snprintf(msg, sizeof(msg), "Relationship level set to %d/4 (save-persistent)", lvl);
                    PostToast(msg);
                }
                break;

            case Cmd::ApplyRelScore:
                if (ped.valid() && !WORLD::GET_IS_LOADING_SCREEN_ACTIVE())
                {
                    const int sc = std::clamp(s.relScore, 0, 100);
                    PLAYER::SET_RELATIONSHIP_FLOOR(0);
                    PLAYER::SET_RELATIONSHIP_SCORE(sc, 0);
                    PLAYER::SET_RELATIONSHIP_CONTRIBUTION(0x257E5BACu, sc);
                    PLAYER::SET_RELATIONSHIP_CONTRIBUTION(0x2FE5AF54u, sc);
                    char msg[64];
                    std::snprintf(msg, sizeof(msg), "Relationship score set to %d (save-persistent)", sc);
                    PostToast(msg);
                }
                break;

            case Cmd::ClearWanted:
                if (ped.valid()) { PLAYER::CLEAR_PLAYER_WANTED_LEVEL(ped); PostToast("Wanted level cleared"); }
                break;

            case Cmd::ApplyWanted:
                if (ped.valid())
                {
                    const int cap = (std::max)(s.wantedLevel, s.maxWantedCap);
                    PLAYER::SET_MAX_WANTED_LEVEL(std::clamp(cap, 0, 6));
                    PLAYER::SET_PLAYER_WANTED_LEVEL(ped, std::clamp(s.wantedLevel, 0, 6), false);
                    PostToast("Wanted level updated");
                }
                break;

            case Cmd::ClearHeatId:
                if (ped.valid())
                {
                    PLAYER::CLEAR_APPEARANCE_AND_WEAPON_HEAT(ped, 0);
                    PostToast("Face, outfit & weapon heat cleared");
                }
                break;

            case Cmd::CancelPoliceAudio:
                AUDIO::CANCEL_ALL_POLICE_REPORTS();
                PostToast("Police scanner reports cancelled");
                break;

            case Cmd::CleanPlayer:
                if (ped.valid())
                {
                    PED::CLEAR_PED_BLOOD_DAMAGE(ped);
                    PED::CLEAR_PED_ENV_DIRT(ped);
                    PED::CLEAR_PED_WETNESS(ped);
                    PED::CLEAR_PED_SWEAT(ped);
                    PED::SET_PED_SWEAT(ped, 0.0f);
                    PostToast("Player cleaned");
                }
                break;

            case Cmd::ApplyWetness:
                if (ped.valid())
                {
                    if (s.wetnessHeight <= 0.01f) PED::CLEAR_PED_WETNESS(ped);
                    else PED::SET_PED_WETNESS_HEIGHT(ped, s.wetnessHeight);
                }
                break;

            case Cmd::ApplySweat:
                if (ped.valid())
                    PED::SET_PED_SWEAT(ped, s.sweatLevel);
                break;

            case Cmd::SuperHop:
                if (ped.valid() && !veh.valid())
                {
                    Vec3 v = ENTITY::GET_ENTITY_SPEED_VECTOR(ped, false);
                    v.z = 13.5f;
                    ENTITY::SET_ENTITY_VELOCITY(ped, v);
                    PostToast("Super hop!");
                }
                else if (veh.valid())
                {
                    PostToast("Exit vehicle for Super Hop (or use Vehicle Hop)");
                }
                break;

            case Cmd::SuperDash:
                if (ped.valid() && !veh.valid())
                {
                    const Vec3 rot = CAMERA::GET_GAMEPLAY_CAM_ROT(2);
                    const float fx = -std::sin(rot.z);
                    const float fy =  std::cos(rot.z);
                    ENTITY::SET_ENTITY_VELOCITY(ped, { fx * 42.0f, fy * 42.0f, 6.0f });
                    PostToast("Super dash!");
                }
                else if (veh.valid()) PostToast("Exit vehicle for on-foot Super Dash");
                break;

            case Cmd::RocketLaunch:
                if (ped.valid() && !veh.valid())
                {
                    ENTITY::SET_ENTITY_VELOCITY(ped, { 0.0f, 0.0f, 45.0f });
                    PostToast("Rocket sky launch!");
                }
                else if (veh.valid()) PostToast("Exit vehicle for Rocket Sky Launch");
                break;

            case Cmd::SkyDrop:
                if (ped.valid() && !veh.valid())
                {
                    Vec3 p = ENTITY::GET_ENTITY_COORDS(ped);
                    p.z += 300.0f;
                    ENTITY::SET_ENTITY_COORDS(ped, p);
                    if (g_applied.noclip) g_noclipPos = p;
                    PED::TASK_SKY_DIVE(ped);
                    PostToast("Sky-drop initiated (+300 m)");
                }
                else if (veh.valid())
                {
                    PostToast("Exit vehicle to sky-drop");
                }
                break;

            case Cmd::DeployParachute:
                if (ped.valid() && !veh.valid())
                {
                    if (PED::IS_PED_IN_PARACHUTE_FREE_FALL(ped))
                        PED::FORCE_PED_TO_OPEN_PARACHUTE(ped);
                    else
                        PED::TASK_PARACHUTE(ped);
                    PostToast("Parachute deploy triggered");
                }
                else if (veh.valid())
                {
                    PostToast("Exit vehicle to deploy parachute");
                }
                break;

            case Cmd::ReviveNearbyNpcs:
                if (ped.valid() && shviIsWorldPoolReady())
                {
                    const Vec3 myPos = ENTITY::GET_ENTITY_COORDS(ped);
                    const ShviGuid* raw = nullptr;
                    const int32_t n = (std::min)(g_framePools.GetPeds(raw), 192);
                    int revived = 0;
                    for (int32_t i = 0; i < n && revived < 20; ++i)
                    {
                        const Ped c{ raw[i].lo, raw[i].hi };
                        if (!c.valid() || c == ped || !ENTITY::DOES_ENTITY_EXIST(c)) continue;
                        if (!ENTITY::IS_ENTITY_DEAD(c) && ENTITY::GET_ENTITY_HEALTH(c) >= ENTITY::GET_ENTITY_MAX_HEALTH(c)) continue;
                        const Vec3 p = ENTITY::GET_ENTITY_COORDS(c);
                        const float dx = p.x - myPos.x, dy = p.y - myPos.y, dz = p.z - myPos.z;
                        if (dx * dx + dy * dy + dz * dz > 50.0f * 50.0f) continue;
                        PED::RESURRECT_PED(c);
                        PED::REVIVE_INJURED_PED(c);
                        const int maxHp = ENTITY::GET_ENTITY_MAX_HEALTH(c);
                        ENTITY::SET_ENTITY_HEALTH(c, maxHp > 0 ? maxHp : 200);
                        PED::CLEAR_PED_TASKS_IMMEDIATELY(c);
                        ++revived;
                    }
                    char msg[64];
                    std::snprintf(msg, sizeof(msg), "Revived %d downed NPCs", revived);
                    PostToast(msg);
                }
                else PostToast("World pools unavailable");
                break;

            case Cmd::RecruitBodyguard:
                if (ped.valid() && shviIsWorldPoolReady())
                {
                    if (g_bodyguards.size() >= 18) { PostToast("Squad limit reached (18 max)"); break; }
                    const Guid grp = PED::GET_PED_GROUP_INDEX(ped);
                    if (!IsValidDirectPlayerGroup(grp)) { PostToast("Bodyguards require free-roam player group"); break; }

                    const Vec3 myPos = ENTITY::GET_ENTITY_COORDS(ped);
                    const ShviGuid* raw = nullptr;
                    const int32_t n = (std::min)(g_framePools.GetPeds(raw), 192);
                    Ped best{};
                    float bestD2 = 45.0f * 45.0f;
                    for (int32_t i = 0; i < n; ++i)
                    {
                        const Ped c{ raw[i].lo, raw[i].hi };
                        if (!c.valid() || c == ped || IsProtagonistPed(c) || ENTITY::IS_ENTITY_DEAD(c) || !PED::IS_PED_HUMAN(c)) continue;
                        if (std::find(g_bodyguards.begin(), g_bodyguards.end(), c) != g_bodyguards.end()) continue;
                        const Vec3 p = ENTITY::GET_ENTITY_COORDS(c);
                        const float dx = p.x - myPos.x, dy = p.y - myPos.y, dz = p.z - myPos.z;
                        const float d2 = dx * dx + dy * dy + dz * dz;
                        if (d2 < bestD2 && d2 > 0.5f) { bestD2 = d2; best = c; }
                    }
                    if (!best.valid()) { PostToast("No nearby NPC found within 45 m"); break; }

                    ConfigureBodyguard(best, ped, grp, s);
                    g_bodyguards.push_back(best);
                    g_applied.bgGodMode = s.bgGodMode;
                    g_applied.bgFormIdx = s.bgFormation;
                    char msg[64];
                    std::snprintf(msg, sizeof(msg), "Recruited bodyguard (%zu active)", g_bodyguards.size());
                    PostToast(msg);
                }
                else PostToast("World pools unavailable");
                break;

            case Cmd::RecruitAimedGuard:
                if (ped.valid())
                {
                    if (g_bodyguards.size() >= 18) { PostToast("Squad limit reached (18 max)"); break; }
                    const Guid grp = PED::GET_PED_GROUP_INDEX(ped);
                    if (!IsValidDirectPlayerGroup(grp)) { PostToast("Bodyguards require free-roam player group"); break; }
                    Entity aimed{};
                    if (!PLAYER::GET_ENTITY_PLAYER_IS_FREE_AIMING_AT(0, &aimed) || !aimed.valid() ||
                        !ENTITY::IS_ENTITY_A_PED(aimed) || aimed == ped || IsProtagonistPed(aimed) || ENTITY::IS_ENTITY_DEAD(aimed))
                    {
                        PostToast("Aim at a living NPC to recruit");
                        break;
                    }
                    if (std::find(g_bodyguards.begin(), g_bodyguards.end(), aimed) == g_bodyguards.end())
                    {
                        ConfigureBodyguard(aimed, ped, grp, s);
                        g_bodyguards.push_back(aimed);
                    }
                    char msg[64];
                    std::snprintf(msg, sizeof(msg), "Recruited aimed NPC (%zu active)", g_bodyguards.size());
                    PostToast(msg);
                }
                break;

            case Cmd::SummonBodyguards:
                if (ped.valid() && !g_bodyguards.empty())
                {
                    const Vec3 mp = ENTITY::GET_ENTITY_COORDS(ped);
                    int moved = 0;
                    for (size_t i = 0; i < g_bodyguards.size(); ++i)
                    {
                        const Ped bg = g_bodyguards[i];
                        if (!bg.valid() || !ENTITY::DOES_ENTITY_EXIST(bg) || ENTITY::IS_ENTITY_DEAD(bg)) continue;
                        const float ang = static_cast<float>(i) * 1.05f;
                        ENTITY::SET_ENTITY_COORDS(bg, { mp.x + std::cos(ang) * 2.4f, mp.y + std::sin(ang) * 2.4f, mp.z + 0.25f });
                        ++moved;
                    }
                    char msg[64];
                    std::snprintf(msg, sizeof(msg), "Summoned %d bodyguards", moved);
                    PostToast(msg);
                }
                else PostToast("No active bodyguards");
                break;

            case Cmd::SquadAttackAimed:
                if (ped.valid() && !g_bodyguards.empty())
                {
                    Entity aimed{};
                    if (!PLAYER::GET_ENTITY_PLAYER_IS_FREE_AIMING_AT(0, &aimed) || !aimed.valid() || aimed == ped)
                    {
                        PostToast("Aim at a target for your squad to attack");
                        break;
                    }
                    int ordered = 0;
                    for (const Ped& bg : g_bodyguards)
                    {
                        if (!bg.valid() || !ENTITY::DOES_ENTITY_EXIST(bg) || ENTITY::IS_ENTITY_DEAD(bg)) continue;
                        PED::REMOVE_PED_DEFENSIVE_AREA(bg, 0);
                        PED::REGISTER_TARGET(bg, aimed, true);
                        if (ENTITY::IS_ENTITY_A_PED(aimed))
                            PED::TASK_COMBAT_PED(bg, aimed, 0, 16, 0, 0);
                        ++ordered;
                    }
                    char msg[64];
                    std::snprintf(msg, sizeof(msg), "%d bodyguards engaging target", ordered);
                    PostToast(msg);
                }
                else PostToast("No active bodyguards");
                break;

            case Cmd::SquadHoldPosition:
                if (ped.valid() && !g_bodyguards.empty())
                {
                    int held = 0;
                    for (const Ped& bg : g_bodyguards)
                    {
                        if (!bg.valid() || !ENTITY::DOES_ENTITY_EXIST(bg) || ENTITY::IS_ENTITY_DEAD(bg)) continue;
                        const Vec3 bp = ENTITY::GET_ENTITY_COORDS(bg);
                        PED::SET_PED_SPHERE_DEFENSIVE_AREA(bg, bp, 6.0f);
                        PED::TASK_GUARD_CURRENT_POSITION(bg, 6.0f, 6.0f, true);
                        ++held;
                    }
                    char msg[64];
                    std::snprintf(msg, sizeof(msg), "%d bodyguards holding position", held);
                    PostToast(msg);
                }
                else PostToast("No active bodyguards");
                break;

            case Cmd::SquadStandDown:
                if (!g_bodyguards.empty())
                {
                    for (const Ped& bg : g_bodyguards)
                    {
                        if (!bg.valid() || !ENTITY::DOES_ENTITY_EXIST(bg)) continue;
                        PED::REMOVE_PED_DEFENSIVE_AREA(bg, 0);
                        PED::CLEAR_PED_TASKS(bg, false);
                    }
                    PostToast("Bodyguards standing down");
                }
                else PostToast("No active bodyguards");
                break;

            case Cmd::SquadWarpToVeh:
                if (ped.valid() && veh.valid() && !g_bodyguards.empty())
                {
                    const int maxPass = (std::min)(8, VEHICLE::GET_VEHICLE_MAX_NUMBER_OF_PASSENGERS(veh));
                    int seated = 0;
                    int nextSeat = 0;
                    for (const Ped& bg : g_bodyguards)
                    {
                        if (!bg.valid() || !ENTITY::DOES_ENTITY_EXIST(bg) || ENTITY::IS_ENTITY_DEAD(bg)) continue;
                        while (nextSeat < maxPass && !VEHICLE::IS_VEHICLE_SEAT_FREE(veh, nextSeat)) ++nextSeat;
                        if (nextSeat >= maxPass) break;
                        PED::SET_PED_INTO_VEHICLE(bg, veh, nextSeat);
                        ++nextSeat;
                        ++seated;
                    }
                    char msg[64];
                    std::snprintf(msg, sizeof(msg), "Seated %d bodyguards in vehicle", seated);
                    PostToast(msg);
                }
                else PostToast("Enter a vehicle with active bodyguards first");
                break;

            case Cmd::DismissBodyguards:
            {
                const Hash dmRel = ped.valid() ? PED::GET_PED_RELATIONSHIP_GROUP_HASH(ped) : 0x6F0783F5u;
                for (const Ped& bg : g_bodyguards)
                {
                    if (bg.valid() && ENTITY::DOES_ENTITY_EXIST(bg))
                    {
                        ENTITY::SET_ENTITY_INVINCIBLE(bg, false);
                        ENTITY::SET_ENTITY_CAN_BE_DAMAGED_BY_RELATIONSHIP_GROUP(bg, true, dmRel ? dmRel : 0x6F0783F5u);
                        PED::SET_PED_CONFIG_FLAG(bg, 222, false);
                        PED::SET_PED_CONFIG_FLAG(bg, 724, false);
                        PED::SET_PED_CONFIG_FLAG(bg, 24, false);
                        PED::REMOVE_PED_FROM_GROUP(bg);
                    }
                }
                g_bodyguards.clear();
                PostToast("Bodyguards dismissed");
                break;
            }

            case Cmd::PlayAnim:
                if (ped.valid() && !veh.valid())
                {
                    const auto& a = kAnims[std::clamp(s.animIdx, 0, kAnimCount - 1)];
                    if (!STREAMING::DOES_ANIM_DICT_EXIST(a.dictHash))
                    {
                        PostToast("Animation dict not present in this build");
                        break;
                    }
                    if (g_animRefHeld && g_animDict && g_animDict != a.dictHash)
                    {
                        STREAMING::REMOVE_ANIM_DICT(g_animDict);
                        g_animRefHeld = false;
                    }
                    g_animDict      = a.dictHash;
                    g_animClip      = a.clipHash;
                    g_animLooping   = s.animLoop;
                    g_animLabel     = a.label;
                    g_animLoadTicks = 0;
                    if (STREAMING::HAS_ANIM_DICT_LOADED(g_animDict))
                    {
                        PED::TASK_PLAY_ANIM(ped, g_animDict, g_animClip, 0.25f, 0.25f, -1, g_animLooping ? 1ull : 0ull);
                        g_animPhase = StreamPhase::Active;
                        char msg[96];
                        std::snprintf(msg, sizeof(msg), "Playing: %s", g_animLabel ? g_animLabel : "Emote");
                        PostToast(msg);
                    }
                    else
                    {
                        g_animPhase = StreamPhase::Loading;
                        STREAMING::REQUEST_ANIM_DICT(g_animDict);
                        g_animRefHeld = true;
                    }
                }
                else if (veh.valid())
                {
                    PostToast("Emotes only work on foot");
                }
                break;

            case Cmd::StopAnim:
                StopActiveAnim(ped);
                PostToast("Animation stopped");
                break;

            case Cmd::ApplyFace:
                if (ped.valid())
                {
                    const auto& f = kFaces[std::clamp(s.faceIdx, 0, kFaceCount - 1)];
                    const bool isMale = PED::IS_PED_MALE(ped);
                    const uint32_t primary  = f.isOneShot ? (isMale ? kFaceDictJasonOne  : kFaceDictLuciaOne)
                                                          : (isMale ? kFaceDictJasonMood : kFaceDictLuciaMood);
                    const uint32_t fallback = f.isOneShot ? (isMale ? kFaceDictLuciaOne  : kFaceDictJasonOne)
                                                          : (isMale ? kFaceDictLuciaMood : kFaceDictJasonMood);
                    uint32_t dict = 0;
                    if (STREAMING::DOES_ANIM_DICT_EXIST(primary))       dict = primary;
                    else if (STREAMING::DOES_ANIM_DICT_EXIST(fallback)) dict = fallback;

                    if (g_faceRefHeld && g_faceDict && g_faceDict != dict)
                    {
                        STREAMING::REMOVE_ANIM_DICT(g_faceDict);
                        g_faceRefHeld = false;
                    }
                    g_faceDict      = dict;
                    g_faceClip      = f.clipHash;
                    g_faceLabel     = f.label;
                    g_faceLoadTicks = 0;

                    if (!dict || STREAMING::HAS_ANIM_DICT_LOADED(dict))
                    {
                        PED::PLAY_FACIAL_ANIM(ped, g_faceClip, dict);
                        g_facePhase = StreamPhase::Active;
                        char msg[96];
                        std::snprintf(msg, sizeof(msg), "Expression: %s", g_faceLabel ? g_faceLabel : "Applied");
                        PostToast(msg);
                    }
                    else
                    {
                        g_facePhase = StreamPhase::Loading;
                        STREAMING::REQUEST_ANIM_DICT(g_faceDict);
                        g_faceRefHeld = true;
                    }
                }
                break;

            case Cmd::ResetFace:
                if (ped.valid())
                {
                    ClearActiveFace(ped);
                    PED::CLEAR_FACIAL_IDLE_ANIM_OVERRIDE(ped);
                    PostToast("Facial expression reset");
                }
                break;

            case Cmd::StartScenario:
                if (ped.valid() && !veh.valid())
                {
                    const auto& sc = kScenarios[std::clamp(s.scenarioIdx, 0, kScenarioCount - 1)];
                    PED::TASK_START_SCENARIO_IN_PLACE(ped, sc.hash, -1, true, 0, -1.0f, false);
                    char msg[96];
                    std::snprintf(msg, sizeof(msg), "Scenario: %s", sc.label);
                    PostToast(msg);
                }
                else if (veh.valid())
                {
                    PostToast("Scenarios only work on foot");
                }
                break;

            case Cmd::PlayPainVoice:
                if (ped.valid())
                {
                    if (s.mutePainAudio) PostToast("Disable Mute Pain Audio first");
                    else PED::PLAY_PAIN(ped, kPainVoices[std::clamp(s.painIdx, 0, kPainCount - 1)].id, 1.0f, false);
                }
                break;

            case Cmd::RagdollFlop:
                if (ped.valid() && !veh.valid()) PED::SET_PED_TO_RAGDOLL(ped, 2500, 2500);
                else if (veh.valid()) PostToast("Exit vehicle to ragdoll");
                break;

            case Cmd::ClearTasks:
                if (ped.valid()) { PED::CLEAR_PED_TASKS_IMMEDIATELY(ped); PostToast("Tasks cleared"); }
                break;

            case Cmd::TpWaypoint:
                if (mover.valid())
                {
                    if (!MAP::IS_WAYPOINT_ACTIVE())
                    {
                        PostToast("No map waypoint set");
                    }
                    else
                    {
                        const Vec3 wp = MAP::GET_WAYPOINT_COORDS();
                        SafeWarpTo(mover, veh, { wp.x, wp.y, 0.0f }, false);
                        PostToast("Teleported to waypoint (ground-snapped)");
                    }
                }
                break;

            case Cmd::TpForward:
                if (mover.valid())
                {
                    const Vec3 dst = ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(mover, { 0.0f, s.tpForwardDist, 0.5f });
                    ENTITY::SET_ENTITY_COORDS_NO_OFFSET(mover, dst, true, false, false);
                    if (g_applied.noclip) g_noclipPos = dst;
                    PostToast("Teleported forward");
                }
                break;

            case Cmd::TpUp:
                if (mover.valid())
                {
                    Vec3 p = ENTITY::GET_ENTITY_COORDS(mover);
                    p.z += 50.0f;
                    ENTITY::SET_ENTITY_COORDS_NO_OFFSET(mover, p, true, false, false);
                    if (g_applied.noclip) g_noclipPos = p;
                    PostToast("Teleported up +50 m");
                }
                break;

            case Cmd::TpNudgeUp:
                if (mover.valid())
                {
                    Vec3 p = ENTITY::GET_ENTITY_COORDS(mover);
                    p.z += 3.0f;
                    ENTITY::SET_ENTITY_COORDS_NO_OFFSET(mover, p, true, false, false);
                    if (g_applied.noclip) g_noclipPos = p;
                }
                break;

            case Cmd::TpNudgeDown:
                if (mover.valid())
                {
                    Vec3 p = ENTITY::GET_ENTITY_COORDS(mover);
                    p.z -= 3.0f;
                    ENTITY::SET_ENTITY_COORDS_NO_OFFSET(mover, p, true, false, false);
                    if (g_applied.noclip) g_noclipPos = p;
                }
                break;

            case Cmd::TpNearestVeh:
                if (ped.valid() && shviIsWorldPoolReady())
                {
                    const Vec3 myPos = ENTITY::GET_ENTITY_COORDS(ped);
                    const ShviGuid* raw = nullptr;
                    const int32_t nv = (std::min)(g_framePools.GetVehs(raw), 128);
                    Vehicle best{};
                    float bestD2 = 1e9f;
                    for (int32_t i = 0; i < nv; ++i)
                    {
                        const Vehicle v{ raw[i].lo, raw[i].hi };
                        if (!v.valid() || v == veh || !ENTITY::DOES_ENTITY_EXIST(v)) continue;
                        const Vec3 p = ENTITY::GET_ENTITY_COORDS(v);
                        const float dx = p.x - myPos.x, dy = p.y - myPos.y, dz = p.z - myPos.z;
                        const float d2 = dx * dx + dy * dy + dz * dz;
                        if (d2 < bestD2) { bestD2 = d2; best = v; }
                    }
                    if (!best.valid()) { PostToast("No nearby vehicle found"); break; }
                    int seat = -99;
                    if (VEHICLE::IS_VEHICLE_SEAT_FREE(best, -1))
                    {
                        seat = -1;
                    }
                    else
                    {
                        const int maxP = (std::min)(6, VEHICLE::GET_VEHICLE_MAX_NUMBER_OF_PASSENGERS(best));
                        for (int si = 0; si < maxP; ++si)
                            if (VEHICLE::IS_VEHICLE_SEAT_FREE(best, si)) { seat = si; break; }
                    }
                    if (seat == -99) { PostToast("Nearest vehicle has no free seats"); break; }
                    PED::SET_PED_INTO_VEHICLE(ped, best, seat);
                    if (g_applied.noclip) g_noclipPos = ENTITY::GET_ENTITY_COORDS(best);
                    PostToast("Warped into nearest vehicle");
                }
                else PostToast("World pools unavailable");
                break;

            case Cmd::TpNearestNpc:
                if (ped.valid() && shviIsWorldPoolReady())
                {
                    const Vec3 myPos = ENTITY::GET_ENTITY_COORDS(ped);
                    const ShviGuid* raw = nullptr;
                    const int32_t np = (std::min)(g_framePools.GetPeds(raw), 192);
                    Ped best{};
                    float bestD2 = 1e9f;
                    for (int32_t i = 0; i < np; ++i)
                    {
                        const Ped c{ raw[i].lo, raw[i].hi };
                        if (!c.valid() || c == ped || ENTITY::IS_ENTITY_DEAD(c)) continue;
                        const Vec3 p = ENTITY::GET_ENTITY_COORDS(c);
                        const float dx = p.x - myPos.x, dy = p.y - myPos.y, dz = p.z - myPos.z;
                        const float d2 = dx * dx + dy * dy + dz * dz;
                        if (d2 < bestD2 && d2 > 1.0f) { bestD2 = d2; best = c; }
                    }
                    if (!best.valid()) { PostToast("No nearby NPC found"); break; }
                    const Vec3 dst = ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(best, { 0.0f, -1.8f, 0.25f });
                    ENTITY::SET_ENTITY_COORDS(mover, dst);
                    if (g_applied.noclip) g_noclipPos = dst;
                    PostToast("Teleported to nearest NPC");
                }
                else PostToast("World pools unavailable");
                break;

            case Cmd::TpNextToLastVeh:
                if (ped.valid())
                {
                    Vehicle last = VEHICLE::GET_LAST_DRIVEN_VEHICLE();
                    if (!last.valid() || !ENTITY::DOES_ENTITY_EXIST(last)) last = PLAYER::GET_PLAYERS_LAST_VEHICLE();
                    if (!last.valid() || !ENTITY::DOES_ENTITY_EXIST(last)) { PostToast("No last vehicle found"); break; }
                    const Vec3 dst = ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(last, { -2.2f, 0.0f, 0.35f });
                    ENTITY::SET_ENTITY_COORDS(ped, dst);
                    if (g_applied.noclip) g_noclipPos = dst;
                    PostToast("Teleported next to last vehicle");
                }
                break;

            case Cmd::SummonLastVeh:
                if (ped.valid())
                {
                    Vehicle last = VEHICLE::GET_LAST_DRIVEN_VEHICLE();
                    if (!last.valid() || !ENTITY::DOES_ENTITY_EXIST(last)) last = PLAYER::GET_PLAYERS_LAST_VEHICLE();
                    if (!last.valid() || !ENTITY::DOES_ENTITY_EXIST(last)) { PostToast("No last vehicle found"); break; }
                    const Vec3 dst = ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(ped, { 0.0f, 5.5f, 0.4f });
                    ENTITY::SET_ENTITY_COORDS(last, dst);
                    ENTITY::SET_ENTITY_VELOCITY(last, { 0.0f, 0.0f, 0.0f });
                    VEHICLE::SET_VEHICLE_ON_GROUND_PROPERLY(last);
                    PostToast("Summoned last vehicle ahead");
                }
                break;

            case Cmd::TpSafehouse:
                if (mover.valid())
                {
                    const auto& loc = kSafehouses[std::clamp(s.safehouseIdx, 0, kSafehouseCount - 1)];
                    const bool exactZ = (loc.z > 100.0f);
                    SafeWarpTo(mover, veh, { loc.x, loc.y, loc.z }, exactZ);
                    char msg[128];
                    std::snprintf(msg, sizeof(msg), "Warped to %s", loc.label);
                    PostToast(msg);
                }
                break;

            case Cmd::TpLandmark:
                if (mover.valid())
                {
                    const auto& loc = kLandmarks[std::clamp(s.landmarkIdx, 0, kLandmarkCount - 1)];
                    SafeWarpTo(mover, veh, { loc.x, loc.y, loc.z }, false);
                    char msg[128];
                    std::snprintf(msg, sizeof(msg), "Warped to %s", loc.label);
                    PostToast(msg);
                }
                break;

            case Cmd::TpHotspot:
                if (mover.valid())
                {
                    const auto& loc = kHotspots[std::clamp(s.hotspotIdx, 0, kHotspotCount - 1)];
                    const bool exactZ = (loc.z > 80.0f || loc.z < 0.0f);
                    SafeWarpTo(mover, veh, { loc.x, loc.y, loc.z }, exactZ);
                    char msg[128];
                    std::snprintf(msg, sizeof(msg), "Warped to %s", loc.label);
                    PostToast(msg);
                }
                break;

            case Cmd::TpInterior:
                if (mover.valid())
                {
                    const auto& loc = kInteriors[std::clamp(s.interiorIdx, 0, kInteriorCount - 1)];
                    const bool exactZ = (loc.z > 80.0f || loc.z < 0.0f);
                    SafeWarpTo(mover, veh, { loc.x, loc.y, loc.z }, exactZ);
                    char msg[128];
                    std::snprintf(msg, sizeof(msg), "Warped to %s", loc.label);
                    PostToast(msg);
                }
                break;

            case Cmd::TpShopWreck:
                if (mover.valid())
                {
                    const auto& loc = kShopsAndWrecks[std::clamp(s.shopWreckIdx, 0, kShopWreckCount - 1)];
                    const bool exactZ = (loc.z > 80.0f || loc.z < -0.5f);
                    SafeWarpTo(mover, veh, { loc.x, loc.y, loc.z }, exactZ);
                    char msg[128];
                    std::snprintf(msg, sizeof(msg), "Warped to %s", loc.label);
                    PostToast(msg);
                }
                break;

            case Cmd::TpKeypadCode:
                if (mover.valid())
                {
                    const auto& kp = kKeypadCodes[std::clamp(s.keypadIdx, 0, kKeypadCodeCount - 1)];
                    const bool exactZ = (kp.z > 80.0f || kp.z < 0.0f);
                    SafeWarpTo(mover, veh, { kp.x, kp.y, kp.z }, exactZ);
                    char msg[128];
                    std::snprintf(msg, sizeof(msg), "Warped: %s", kp.label);
                    PostToast(msg);
                }
                break;

            case Cmd::SavePos:
                if (mover.valid())
                {
                    const int slot = std::clamp(s.saveSlotIdx, 0, 4);
                    const Vec3 p = ENTITY::GET_ENTITY_COORDS(mover);
                    {
                        std::lock_guard<std::mutex> lock(g_stateMutex);
                        g_state.savedPos[slot]    = p;
                        g_state.hasSavedPos[slot] = true;
                    }
                    char msg[48];
                    std::snprintf(msg, sizeof(msg), "Position saved to Slot %d", slot + 1);
                    PostToast(msg);
                }
                break;

            case Cmd::LoadPos:
                if (mover.valid())
                {
                    const int slot = std::clamp(s.saveSlotIdx, 0, 4);
                    if (!s.hasSavedPos[slot]) PostToast("Save a position in this slot first");
                    else
                    {
                        SafeWarpTo(mover, veh, s.savedPos[slot], true);
                        char msg[48];
                        std::snprintf(msg, sizeof(msg), "Returned to Slot %d", slot + 1);
                        PostToast(msg);
                    }
                }
                break;

            case Cmd::StartFowReveal:
                g_fowActive = true;
                g_fowIdx    = 0;
                PostToast("Revealing map fog-of-war...");
                break;

            case Cmd::ResetFowMap:
                g_fowActive = false;
                MAP::RESET_MINIMAP_FOW();
                PostToast("Map fog-of-war reset");
                break;

            case Cmd::RefillClip:
                if (ped.valid())
                {
                    WEAPON::REFILL_AMMO_IN_CURRENT_PED_WEAPON(ped);
                    PostToast("Weapon clip refilled");
                }
                break;

            case Cmd::RefillActiveWpn:
                if (ped.valid())
                {
                    WEAPON::REFILL_AMMO_IN_CURRENT_PED_WEAPON(ped);
                    PostToast("Active weapon ammo refilled");
                }
                break;

            case Cmd::RefillAllAmmo:
                if (ped.valid())
                {
                    for (uint32_t ah : kAllAmmoHashes)
                        WEAPON::SET_PED_AMMO_BY_TYPE(ped, ah, 999);
                    PostToast("All 33 ammo & throwable types refilled");
                }
                break;

            case Cmd::GiveLoadout:
                if (ped.valid())
                {
                    const auto& kit = kLoadouts[std::clamp(s.loadoutIdx, 0, kLoadoutCount - 1)];
                    WEAPON::GIVE_WEAPON_COLLECTION_TO_PED(ped, kit.hash);
                    for (uint32_t ah : kAllAmmoHashes)
                        WEAPON::SET_PED_AMMO_BY_TYPE(ped, ah, 999);
                    char msg[96];
                    std::snprintf(msg, sizeof(msg), "Equipped: %s", kit.label);
                    PostToast(msg);
                }
                break;

            case Cmd::DropHeldWeapon:
                if (ped.valid() && !veh.valid())
                {
                    WEAPON::MAKE_PED_DROP_WEAPON(ped, 1, 0, 0, 0);
                    PostToast("Dropped held weapon");
                }
                else if (veh.valid()) PostToast("Exit vehicle to drop weapon");
                break;

            case Cmd::EquipAttachment:
            case Cmd::DetachAttachment:
                if (ped.valid())
                {
                    const auto& att = kWeaponAttachments[std::clamp(s.attachIdx, 0, kWeaponAttachCount - 1)];
                    const bool wantFit = (cmd == Cmd::EquipAttachment);
                    if (!wantFit && !att.detachable)
                    {
                        PostToast("Structural slot cannot be detached (swap instead)");
                        break;
                    }
                    const int invId = INVENTORY::GET_INVENTORY_ID_FROM_PED(ped);
                    if (!INVENTORY::IS_INVENTORY_ID_VALID(invId))
                    {
                        PostToast("Inventory unavailable");
                        break;
                    }
                    const uint32_t zeroGuid[4] = {};
                    uint32_t itemGuid[4] = {};
                    if (!INVENTORY::GET_GUID_FROM_ITEMID(invId, zeroGuid, att.itemHash, att.slotHash, itemGuid))
                    {
                        PostToast("Owned attachment not found in inventory");
                        break;
                    }
                    const int tx = INVENTORY::EQUIP_ITEM_WITH_GUID(invId, itemGuid, wantFit, 0xE4DF46D5u);
                    char msg[96];
                    std::snprintf(msg, sizeof(msg), "%s: %s",
                        tx > 0 ? (wantFit ? "Fitted" : "Detached") : "Refused", att.label);
                    PostToast(msg);
                }
                break;

            case Cmd::ExplodeAhead:
                if (ped.valid())
                {
                    const auto& ex = kExplosionTypes[std::clamp(s.explTypeIdx, 0, kExplosionTypeCount - 1)];
                    ShotHit hit{};
                    Vec3 p = ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(mover, { 0.0f, 18.0f, 0.0f });
                    if (ResolveShotPureNative(ped, veh, hit) && hit.hasPoint)
                        p = hit.pos;
                    WORLD::ADD_OWNED_EXPLOSION(ped, p, ex.tag, 1.0f);
                }
                break;

            case Cmd::ExplosionRing:
                if (ped.valid())
                {
                    const auto& ex = kExplosionTypes[std::clamp(s.explTypeIdx, 0, kExplosionTypeCount - 1)];
                    const Vec3 mp = ENTITY::GET_ENTITY_COORDS(mover);
                    for (int k = 0; k < 4; ++k)
                    {
                        const float a = static_cast<float>(k) * 1.5707963f;
                        WORLD::ADD_OWNED_EXPLOSION(ped, { mp.x + std::cos(a) * 14.0f, mp.y + std::sin(a) * 14.0f, mp.z + 0.5f }, ex.tag, 1.0f);
                    }
                    PostToast("360 explosion ring triggered");
                }
                break;

            case Cmd::ExplosionBarrage:
                if (ped.valid())
                {
                    const auto& ex = kExplosionTypes[std::clamp(s.explTypeIdx, 0, kExplosionTypeCount - 1)];
                    for (int k = 1; k <= 4; ++k)
                    {
                        const Vec3 p = ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(mover, { 0.0f, 10.0f + k * 9.0f, 0.4f });
                        WORLD::ADD_OWNED_EXPLOSION(ped, p, ex.tag, 1.0f);
                    }
                    PostToast("Forward explosion barrage fired");
                }
                break;

            case Cmd::ExplodeNearbyVehs:
                if (ped.valid() && shviIsWorldPoolReady())
                {
                    const Vec3 mp = ENTITY::GET_ENTITY_COORDS(mover);
                    const ShviGuid* raw = nullptr;
                    const int32_t nv = (std::min)(g_framePools.GetVehs(raw), 128);
                    int hit = 0;
                    for (int32_t i = 0; i < nv && hit < 4; ++i)
                    {
                        const Vehicle v{ raw[i].lo, raw[i].hi };
                        if (!IsSafeChaosVehicle(v, veh)) continue;
                        const Vec3 p = ENTITY::GET_ENTITY_COORDS(v);
                        const float dx = p.x - mp.x, dy = p.y - mp.y, dz = p.z - mp.z;
                        const float d2 = dx * dx + dy * dy + dz * dz;
                        if (d2 < 64.0f || d2 > 60.0f * 60.0f) continue;
                        WORLD::ADD_OWNED_EXPLOSION(ped, p, 5, 1.0f);
                        ++hit;
                    }
                    char msg[64];
                    std::snprintf(msg, sizeof(msg), "Detonated %d nearby vehicles", hit);
                    PostToast(msg);
                }
                else PostToast("World pools unavailable");
                break;

            case Cmd::LaunchNearbyVehs:
                if (ped.valid() && shviIsWorldPoolReady())
                {
                    const Vec3 mp = ENTITY::GET_ENTITY_COORDS(mover);
                    const ShviGuid* raw = nullptr;
                    const int32_t nv = (std::min)(g_framePools.GetVehs(raw), 128);
                    int hit = 0;
                    for (int32_t i = 0; i < nv && hit < 20; ++i)
                    {
                        const Vehicle v{ raw[i].lo, raw[i].hi };
                        if (!IsSafeChaosVehicle(v, veh)) continue;
                        const Vec3 p = ENTITY::GET_ENTITY_COORDS(v);
                        const float dx = p.x - mp.x, dy = p.y - mp.y, dz = p.z - mp.z;
                        if (dx * dx + dy * dy + dz * dz > 65.0f * 65.0f) continue;
                        WORLD::ACTIVATE_PHYSICS(v);
                        ENTITY::SET_ENTITY_VELOCITY(v, { 0.0f, 0.0f, 38.0f });
                        ENTITY::SET_ENTITY_ANGULAR_VELOCITY(v, { 3.0f, 6.0f, 8.0f });
                        ++hit;
                    }
                    char msg[64];
                    std::snprintf(msg, sizeof(msg), "Launched %d nearby vehicles", hit);
                    PostToast(msg);
                }
                else PostToast("World pools unavailable");
                break;

            case Cmd::LaunchNearbyNpcs:
                if (ped.valid() && shviIsWorldPoolReady())
                {
                    const Vec3 mp = ENTITY::GET_ENTITY_COORDS(mover);
                    const ShviGuid* raw = nullptr;
                    const int32_t np = (std::min)(g_framePools.GetPeds(raw), 192);
                    int hit = 0;
                    for (int32_t i = 0; i < np && hit < 24; ++i)
                    {
                        const Ped c{ raw[i].lo, raw[i].hi };
                        if (!IsSafeChaosPed(c, ped) || IsProtagonistPed(c) || PED::IS_PED_IN_ANY_VEHICLE(c)) continue;
                        const Vec3 p = ENTITY::GET_ENTITY_COORDS(c);
                        const float dx = p.x - mp.x, dy = p.y - mp.y, dz = p.z - mp.z;
                        if (dx * dx + dy * dy + dz * dz > 50.0f * 50.0f) continue;
                        WakePedRagdollForVelocity(c, 5.0f);
                        ENTITY::SET_ENTITY_VELOCITY(c, { 0.0f, 0.0f, 32.0f });
                        ++hit;
                    }
                    char msg[64];
                    std::snprintf(msg, sizeof(msg), "Launched %d nearby NPCs", hit);
                    PostToast(msg);
                }
                else PostToast("World pools unavailable");
                break;

            case Cmd::KillNearbyNpcs:
                if (ped.valid() && shviIsWorldPoolReady())
                {
                    const Vec3 mp = ENTITY::GET_ENTITY_COORDS(mover);
                    const ShviGuid* raw = nullptr;
                    const int32_t np = (std::min)(g_framePools.GetPeds(raw), 192);
                    int hit = 0;
                    for (int32_t i = 0; i < np && hit < 32; ++i)
                    {
                        const Ped c{ raw[i].lo, raw[i].hi };
                        if (!IsSafeChaosPed(c, ped) || IsProtagonistPed(c)) continue;
                        const Vec3 p = ENTITY::GET_ENTITY_COORDS(c);
                        const float dx = p.x - mp.x, dy = p.y - mp.y, dz = p.z - mp.z;
                        if (dx * dx + dy * dy + dz * dz > 55.0f * 55.0f) continue;
                        ENTITY::SET_ENTITY_HEALTH(c, 0);
                        ++hit;
                    }
                    char msg[64];
                    std::snprintf(msg, sizeof(msg), "Eliminated %d nearby NPCs", hit);
                    PostToast(msg);
                }
                else PostToast("World pools unavailable");
                break;

            case Cmd::PullNearestNpc:
            case Cmd::LaunchNearestNpc:
            case Cmd::ExplodeNearestNpc:
            case Cmd::FreezeNearestNpc:
                if (ped.valid() && shviIsWorldPoolReady())
                {
                    if (cmd == Cmd::FreezeNearestNpc && g_frozenNpc.valid() && ENTITY::DOES_ENTITY_EXIST(g_frozenNpc))
                    {
                        ENTITY::FREEZE_ENTITY_POSITION(g_frozenNpc, false);
                        g_frozenNpc = Ped{};
                        PostToast("Unfroze held NPC");
                        break;
                    }
                    const Vec3 mp = ENTITY::GET_ENTITY_COORDS(ped);
                    const ShviGuid* raw = nullptr;
                    const int32_t np = (std::min)(g_framePools.GetPeds(raw), 192);
                    Ped best{};
                    float bestD2 = 60.0f * 60.0f;
                    for (int32_t i = 0; i < np; ++i)
                    {
                        const Ped c{ raw[i].lo, raw[i].hi };
                        if (!IsSafeChaosPed(c, ped) || IsProtagonistPed(c)) continue;
                        const Vec3 p = ENTITY::GET_ENTITY_COORDS(c);
                        const float dx = p.x - mp.x, dy = p.y - mp.y, dz = p.z - mp.z;
                        const float d2 = dx * dx + dy * dy + dz * dz;
                        if (d2 < bestD2 && d2 > 0.5f) { bestD2 = d2; best = c; }
                    }
                    if (!best.valid()) { PostToast("No nearby NPC within 60 m"); break; }
                    if (cmd == Cmd::PullNearestNpc)
                    {
                        const Vec3 dst = ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(ped, { 0.0f, 2.5f, 0.25f });
                        ENTITY::SET_ENTITY_COORDS(best, dst);
                        PostToast("Pulled nearest NPC ahead");
                    }
                    else if (cmd == Cmd::LaunchNearestNpc)
                    {
                        WakePedRagdollForVelocity(best, 6.0f);
                        ENTITY::SET_ENTITY_VELOCITY(best, { 0.0f, 0.0f, 38.0f });
                        PostToast("Launched nearest NPC skyward");
                    }
                    else if (cmd == Cmd::ExplodeNearestNpc)
                    {
                        WORLD::ADD_OWNED_EXPLOSION(ped, ENTITY::GET_ENTITY_COORDS(best), 0, 1.0f);
                        PostToast("Detonated nearest NPC");
                    }
                    else
                    {
                        ENTITY::FREEZE_ENTITY_POSITION(best, true);
                        g_frozenNpc = best;
                        PostToast("Froze nearest NPC (press again to unfreeze)");
                    }
                }
                else PostToast("World pools unavailable");
                break;

            case Cmd::TakeHighQualityPhoto:
                if (g_photoPhase == 0)
                {
                    if (CAMERA::BEGIN_TAKE_HIGH_QUALITY_PHOTO())
                    {
                        g_photoPhase = 1;
                        g_photoTicks = 0;
                        PostToast("Capturing high-quality photo...");
                    }
                    else PostToast("Photo capture busy or unavailable");
                }
                break;

            case Cmd::ShockwaveBlast:
                if (ped.valid())
                {
                    const Vec3 myPos = ENTITY::GET_ENTITY_COORDS(mover);
                    WORLD::ADD_EXPLOSION({ myPos.x, myPos.y, myPos.z - 0.85f }, 0, 0.0f, true, false, 0.85f);
                    if (shviIsWorldPoolReady())
                    {
                        int hitPeds = 0, hitVehs = 0;
                        const ShviGuid* rawPeds = nullptr;
                        const int32_t np = (std::min)(g_framePools.GetPeds(rawPeds), 192);
                        for (int32_t i = 0; i < np && hitPeds < 24; ++i)
                        {
                            const Ped c{ rawPeds[i].lo, rawPeds[i].hi };
                            if (!IsSafeChaosPed(c, ped) || PED::IS_PED_IN_ANY_VEHICLE(c)) continue;
                            const Vec3 p = ENTITY::GET_ENTITY_COORDS(c);
                            float dx = p.x - myPos.x, dy = p.y - myPos.y, dz = p.z - myPos.z;
                            const float d = std::sqrt(dx * dx + dy * dy + dz * dz);
                            if (d < 0.6f || d > 28.0f) continue;
                            dx /= d; dy /= d;
                            const float power = 26.0f * (1.0f - d / 32.0f);
                            WakePedRagdollForVelocity(c, 4.0f);
                            ENTITY::SET_ENTITY_VELOCITY(c, { dx * power, dy * power, 12.0f + power * 0.35f });
                            ++hitPeds;
                        }
                        const ShviGuid* rawVehs = nullptr;
                        const int32_t nv = (std::min)(g_framePools.GetVehs(rawVehs), 128);
                        for (int32_t i = 0; i < nv && hitVehs < 16; ++i)
                        {
                            const Vehicle v{ rawVehs[i].lo, rawVehs[i].hi };
                            if (!IsSafeChaosVehicle(v, veh)) continue;
                            const Vec3 p = ENTITY::GET_ENTITY_COORDS(v);
                            float dx = p.x - myPos.x, dy = p.y - myPos.y, dz = p.z - myPos.z;
                            const float d = std::sqrt(dx * dx + dy * dy + dz * dz);
                            if (d < 1.0f || d > 32.0f) continue;
                            dx /= d; dy /= d;
                            const float power = 24.0f * (1.0f - d / 36.0f);
                            WORLD::ACTIVATE_PHYSICS(v);
                            ENTITY::SET_ENTITY_VELOCITY(v, { dx * power, dy * power, 9.0f + power * 0.25f });
                            ++hitVehs;
                        }
                        char msg[80];
                        std::snprintf(msg, sizeof(msg), "Shockwave launched %d NPCs & %d vehicles", hitPeds, hitVehs);
                        PostToast(msg);
                    }
                }
                break;

            case Cmd::RagdollWave:
                if (ped.valid() && shviIsWorldPoolReady())
                {
                    const Vec3 myPos = ENTITY::GET_ENTITY_COORDS(ped);
                    const ShviGuid* raw = nullptr;
                    const int32_t n = (std::min)(g_framePools.GetPeds(raw), 192);
                    g_ragdollQueue.clear();
                    for (int32_t i = 0; i < n && g_ragdollQueue.size() < 24; ++i)
                    {
                        const Ped c{ raw[i].lo, raw[i].hi };
                        if (!IsSafeChaosPed(c, ped) || PED::IS_PED_IN_ANY_VEHICLE(c)) continue;
                        const Vec3 p = ENTITY::GET_ENTITY_COORDS(c);
                        const float dx = p.x - myPos.x, dy = p.y - myPos.y, dz = p.z - myPos.z;
                        if (dx * dx + dy * dy + dz * dz <= 40.0f * 40.0f)
                            g_ragdollQueue.push_back(c);
                    }
                    char msg[64];
                    std::snprintf(msg, sizeof(msg), "Ragdoll wave queued (%zu NPCs)", g_ragdollQueue.size());
                    PostToast(msg);
                }
                else PostToast("World pools unavailable");
                break;

            case Cmd::AttachAimedEntity:
                if (ped.valid())
                {
                    if (g_attachedEnts.size() >= 32)
                    {
                        PostToast("Max 32 attached entities reached (detach first)");
                        break;
                    }
                    ShotHit hit{};
                    if (!ResolveShotPureNative(ped, veh, hit) || !hit.ent.valid())
                    {
                        PostToast("Look directly at a nearby object, NPC, or vehicle");
                        break;
                    }
                    const Entity target = hit.ent;
                    if (!ENTITY::DOES_ENTITY_EXIST(target) || ENTITY::IS_ENTITY_A_MISSION_ENTITY(target))
                    {
                        PostToast("Cannot attach this entity");
                        break;
                    }
                    if (ENTITY::IS_ENTITY_A_VEHICLE(target) && !IsSafeChaosVehicle(target, veh))
                    {
                        PostToast("Cannot attach train or protected vehicle");
                        break;
                    }
                    if (veh.valid())
                    {
                        ENTITY::ATTACH_ENTITY_TO_ENTITY(target, veh, -1, { 0.0f, 0.0f, 1.35f }, { 0.0f, 0.0f, 0.0f }, false, false, false, true, 2);
                        g_attachedEnts.push_back(target);
                        PostToast("Attached aimed entity to vehicle roof");
                    }
                    else
                    {
                        int bone = ENTITY::GET_ENTITY_BONE_INDEX_BY_NAME(ped, 0x34C53E77u);
                        if (bone < 0) bone = ENTITY::GET_ENTITY_BONE_INDEX_BY_NAME(ped, 0x216B0232u);
                        const Vec3 off = (bone >= 0) ? Vec3{ 0.0f, 0.0f, 0.35f } : Vec3{ 0.0f, 0.0f, 1.85f };
                        ENTITY::ATTACH_ENTITY_TO_ENTITY(target, ped, bone, off, { 0.0f, 0.0f, 0.0f }, false, false, false, true, 2);
                        g_attachedEnts.push_back(target);
                        PostToast("Attached aimed entity above player head");
                    }
                }
                break;

            case Cmd::DetachAllEntities:
                DetachAllTrackedEntities();
                PostToast("Detached all attached entities");
                break;

            case Cmd::ClearNearbyArea:
                if (ped.valid())
                {
                    const Vec3 p = ENTITY::GET_ENTITY_COORDS(mover);
                    WORLD::CLEAR_AREA(p, 55.0f, 0xB5C0583ull);
                    WORLD::STOP_FIRE_IN_RANGE(p, 55.0f);
                    WORLD::REMOVE_DECALS_IN_RANGE(p, 55.0f);
                    WORLD::REMOVE_PARTICLE_FX_IN_RANGE(p, 55.0f);
                    PostToast("Cleared nearby area, fires & decals");
                }
                break;

            case Cmd::ExtinguishFires:
                if (ped.valid())
                {
                    const Vec3 p = ENTITY::GET_ENTITY_COORDS(mover);
                    WORLD::STOP_FIRE_IN_RANGE(p, 65.0f);
                    if (ENTITY::IS_ENTITY_ON_FIRE(ped)) ENTITY::STOP_ENTITY_FIRE(ped);
                    if (veh.valid() && ENTITY::IS_ENTITY_ON_FIRE(veh)) ENTITY::STOP_ENTITY_FIRE(veh);
                    PostToast("Extinguished nearby fires");
                }
                break;

            case Cmd::ClearDecals:
                if (ped.valid())
                {
                    const Vec3 p = ENTITY::GET_ENTITY_COORDS(mover);
                    WORLD::REMOVE_DECALS_IN_RANGE(p, 65.0f);
                    if (veh.valid()) GRAPHICS::WASH_DECALS_FROM_VEHICLE(veh, 1.0f);
                    PostToast("Cleared nearby blood, scorch & bullet decals");
                }
                break;

            case Cmd::StopAllFx:
                GRAPHICS::ANIMPOSTFX_STOP_ALL();
                GRAPHICS::CLEAR_TIMECYCLE_MODIFIER();
                {
                    std::lock_guard<std::mutex> lock(g_stateMutex);
                    g_state.focusFx    = false;
                    g_state.worldFxIdx = 0;
                    g_state.filterIdx  = 0;
                }
                g_applied.focusFx    = false;
                g_applied.worldFxIdx = 0;
                g_applied.filterIdx  = 0;
                PostToast("Stopped all screen & filter FX");
                break;

            case Cmd::VehFix:
                if (veh.valid())
                {
                    VEHICLE::SET_VEHICLE_FIXED(veh);
                    VEHICLE::SET_VEHICLE_ENGINE_HEALTH(veh, 1.0f);
                    for (int i = 0; i < 8; ++i) VEHICLE::SET_VEHICLE_TYRE_FIXED(veh, i);
                    VEHICLE::SET_VEHICLE_WHEELS_FIXED(veh);
                    VEHICLE::SET_VEHICLE_DIRT_LEVEL(veh, 0.0f);
                    VEHICLE::_SET_VEHICLE_SHADER_DIRT_LEVEL(veh, 0.0f);
                    VEHICLE::SET_VEHICLE_MUD_LEVEL(veh, 0.0f);
                    GRAPHICS::WASH_DECALS_FROM_VEHICLE(veh, 1.0f);
                    PostToast("Vehicle repaired");
                }
                else PostToast("Not in a vehicle");
                break;

            case Cmd::VehFixTyres:
                if (veh.valid())
                {
                    for (int i = 0; i < 8; ++i) VEHICLE::SET_VEHICLE_TYRE_FIXED(veh, i);
                    VEHICLE::SET_VEHICLE_WHEELS_FIXED(veh);
                    PostToast("Tyres repaired");
                }
                else PostToast("Not in a vehicle");
                break;

            case Cmd::VehWash:
                if (veh.valid())
                {
                    VEHICLE::SET_VEHICLE_DIRT_LEVEL(veh, 0.0f);
                    VEHICLE::_SET_VEHICLE_SHADER_DIRT_LEVEL(veh, 0.0f);
                    VEHICLE::SET_VEHICLE_MUD_LEVEL(veh, 0.0f);
                    GRAPHICS::WASH_DECALS_FROM_VEHICLE(veh, 1.0f);
                    PostToast("Vehicle washed");
                }
                else PostToast("Not in a vehicle");
                break;

            case Cmd::VehFactoryClean:
                if (veh.valid())
                {
                    int applied = 0;
                    for (uint32_t h : kCleanWearHashes)
                    {
                        if (VEHICLE::IS_RECIPE_AVAILABLE_FOR_VEHICLE(veh, h))
                        {
                            VEHICLE::ADD_VEHICLE_RECIPE(veh, h);
                            ++applied;
                        }
                    }
                    VEHICLE::SET_VEHICLE_DIRT_LEVEL(veh, 0.0f);
                    VEHICLE::SET_VEHICLE_MUD_LEVEL(veh, 0.0f);
                    GRAPHICS::WASH_DECALS_FROM_VEHICLE(veh, 1.0f);
                    char msg[64];
                    std::snprintf(msg, sizeof(msg), "Factory clean restored (%d wear states)", applied);
                    PostToast(msg);
                }
                else PostToast("Not in a vehicle");
                break;

            case Cmd::VehStealthClean:
                if (veh.valid())
                {
                    VEHICLE::SET_VEHICLE_IS_STOLEN(veh, false);
                    VEHICLE::SET_VEHICLE_INFLUENCES_WANTED_LEVEL(veh, false);
                    int removed = 0;
                    const bool hasMods = VEHICLE::IS_RECIPE_AVAILABLE_FOR_VEHICLE(veh, 0xCD483452u) ||
                                         VEHICLE::IS_RECIPE_AVAILABLE_FOR_VEHICLE(veh, 0x0BAF33D1u);
                    if (hasMods)
                    {
                        const Hash curTrk = VEHICLE::GET_VEHICLE_MOD_IN_SLOT(veh, 0x8C570222u);
                        if (curTrk != 0u)
                        {
                            VEHICLE::REMOVE_VEHICLE_RECIPE(veh, curTrk);
                            ++removed;
                        }
                        for (uint32_t th : kTrackerHashes)
                        {
                            if (th != curTrk && VEHICLE::IS_VEHICLE_RECIPE_SET(veh, th))
                            {
                                VEHICLE::REMOVE_VEHICLE_RECIPE(veh, th);
                                ++removed;
                            }
                        }
                    }
                    PostToast(removed > 0 ? "Stolen flag, law record & tracker cleared" : "Stolen flag & law record cleared");
                }
                else PostToast("Not in a vehicle");
                break;

            case Cmd::VehApplyMod:
                if (veh.valid())
                {
                    const auto& mp = kVehModPresets[std::clamp(s.vehModIdx, 0, kVehModPresetCount - 1)];
                    if (VEHICLE::IS_RECIPE_AVAILABLE_FOR_VEHICLE(veh, mp.hash))
                    {
                        VEHICLE::ADD_VEHICLE_RECIPE(veh, mp.hash);
                        char msg[80];
                        std::snprintf(msg, sizeof(msg), "Applied: %s", mp.label);
                        PostToast(msg);
                    }
                    else
                    {
                        PostToast("Mod not supported on this vehicle");
                    }
                }
                else PostToast("Not in a vehicle");
                break;

            case Cmd::VehInstallNitro:
                if (veh.valid())
                {
                    bool installed = false;
                    for (uint32_t h : kNitroRecipeHashes)
                    {
                        if (VEHICLE::IS_RECIPE_AVAILABLE_FOR_VEHICLE(veh, h))
                        {
                            VEHICLE::ADD_VEHICLE_RECIPE(veh, h);
                            installed = true;
                            break;
                        }
                    }
                    PostToast(installed ? "Nitro boost kit installed!" : "No nitro recipe supported on this vehicle");
                }
                else PostToast("Not in a vehicle");
                break;

            case Cmd::VehNextPreset:
                if (veh.valid())
                {
                    if (g_presetCd > 0) { PostToast("Wait a moment between vehicle presets"); break; }
                    const uint64_t mdl = ENTITY::GET_ENTITY_MODEL(veh);
                    int matches[32] = {};
                    int matchCount = 0;
                    for (int i = 0; i < kVehLookPresetCount && matchCount < 32; ++i)
                    {
                        if (kVehLookPresets[i].modelHash == mdl)
                            matches[matchCount++] = i;
                    }
                    if (matchCount == 0)
                    {
                        PostToast("No Rockstar look presets for this model");
                        break;
                    }
                    const int pick = matches[g_presetMatchIdx % matchCount];
                    ++g_presetMatchIdx;
                    VEHICLE::SET_VEHICLE_PRESET(veh, kVehLookPresets[pick].presetHash);
                    g_presetCd = 150;
                    char msg[96];
                    std::snprintf(msg, sizeof(msg), "Preset (%d/%d): %s",
                        ((g_presetMatchIdx - 1) % matchCount) + 1, matchCount, kVehLookPresets[pick].label);
                    PostToast(msg);
                }
                else PostToast("Not in a vehicle");
                break;

            case Cmd::VehBulletproofWin:
                if (veh.valid())
                {
                    if (VEHICLE::IS_RECIPE_AVAILABLE_FOR_VEHICLE(veh, 0xB8F23806u))
                    {
                        VEHICLE::ADD_VEHICLE_RECIPE(veh, 0xB8F23806u);
                        PostToast("Bulletproof windows installed");
                    }
                    else PostToast("Bulletproof windows unavailable on this vehicle");
                }
                else PostToast("Not in a vehicle");
                break;

            case Cmd::VehBlackoutTint:
                if (veh.valid())
                {
                    if (VEHICLE::IS_RECIPE_AVAILABLE_FOR_VEHICLE(veh, 0xA4BAA01Bu))
                    {
                        VEHICLE::ADD_VEHICLE_RECIPE(veh, 0xA4BAA01Bu);
                        PostToast("Blackout window tint applied");
                    }
                    else PostToast("Window tint unavailable on this vehicle");
                }
                else PostToast("Not in a vehicle");
                break;

            case Cmd::VehBoost:
                if (veh.valid()) VEHICLE::SET_VEHICLE_FORWARD_SPEED(veh, s.vehBoostSpd);
                else PostToast("Not in a vehicle");
                break;

            case Cmd::VehSuperDash:
                if (veh.valid())
                {
                    const Vec3 fwd = ENTITY::GET_ENTITY_FORWARD_VECTOR(veh);
                    ENTITY::SET_ENTITY_VELOCITY(veh, { fwd.x * 85.0f, fwd.y * 85.0f, 3.0f });
                    PostToast("Vehicle super dash!");
                }
                else PostToast("Not in a vehicle");
                break;

            case Cmd::VehSkyLaunch:
                if (veh.valid())
                {
                    ENTITY::SET_ENTITY_VELOCITY(veh, { 0.0f, 0.0f, 65.0f });
                    PostToast("Vehicle sky launch!");
                }
                else PostToast("Not in a vehicle");
                break;

            case Cmd::VehSpin360:
                if (veh.valid()) { ENTITY::SET_ENTITY_ANGULAR_VELOCITY(veh, { 0.0f, 0.0f, 14.0f }); PostToast("360 spin!"); }
                else PostToast("Not in a vehicle");
                break;

            case Cmd::VehBarrelRoll:
                if (veh.valid())
                {
                    const Vec3 fwd = ENTITY::GET_ENTITY_FORWARD_VECTOR(veh);
                    ENTITY::SET_ENTITY_ANGULAR_VELOCITY(veh, { fwd.x * 12.0f, fwd.y * 12.0f, fwd.z * 12.0f });
                    PostToast("Barrel roll!");
                }
                else PostToast("Not in a vehicle");
                break;

            case Cmd::VehUTurn180:
                if (veh.valid())
                {
                    float h = ENTITY::GET_ENTITY_HEADING(veh) + 3.14159265f;
                    while (h >= 6.2831853f) h -= 6.2831853f;
                    ENTITY::SET_ENTITY_HEADING(veh, h);
                    PostToast("180 U-Turn!");
                }
                else PostToast("Not in a vehicle");
                break;

            case Cmd::VehFlipUpright:
                if (veh.valid())
                {
                    const Vec3 fwd = ENTITY::GET_ENTITY_FORWARD_VECTOR(veh);
                    const float yaw = std::atan2(-fwd.x, fwd.y);
                    ENTITY::SET_ENTITY_VELOCITY(veh, { 0.0f, 0.0f, 4.5f });
                    ENTITY::SET_ENTITY_ROTATION(veh, { 0.0f, 0.0f, yaw }, 2, true);
                    ENTITY::SET_ENTITY_ANGULAR_VELOCITY(veh, { 0.0f, 0.0f, 0.0f });
                    PostToast("Vehicle flipped upright");
                }
                else PostToast("Not in a vehicle");
                break;

            case Cmd::VehHop:
                if (veh.valid())
                {
                    Vec3 v = ENTITY::GET_ENTITY_SPEED_VECTOR(veh, false);
                    v.z += 11.0f;
                    ENTITY::SET_ENTITY_VELOCITY(veh, v);
                }
                else PostToast("Not in a vehicle");
                break;

            case Cmd::VehStop:
                if (veh.valid())
                {
                    ENTITY::SET_ENTITY_VELOCITY(veh, { 0.0f, 0.0f, 0.0f });
                    ENTITY::SET_ENTITY_ANGULAR_VELOCITY(veh, { 0.0f, 0.0f, 0.0f });
                    PostToast("Vehicle stopped");
                }
                else PostToast("Not in a vehicle");
                break;

            case Cmd::VehUnlock:
                if (veh.valid())
                {
                    VEHICLE::SET_VEHICLE_DOORS_LOCKED(veh, 1);
                    VEHICLE::SET_VEHICLE_NEEDS_HOTWIRE(veh, false);
                    PostToast("Vehicle unlocked & hotwire cleared");
                }
                else PostToast("Not in a vehicle");
                break;

            case Cmd::VehEngineOn:
                if (veh.valid()) { VEHICLE::SET_VEHICLE_ENGINE_ON(veh, true, true, false); PostToast("Engine started"); }
                else PostToast("Not in a vehicle");
                break;

            case Cmd::VehEngineOff:
                if (veh.valid()) { VEHICLE::SET_VEHICLE_ENGINE_ON(veh, false, true, true); PostToast("Engine stopped"); }
                else PostToast("Not in a vehicle");
                break;

            case Cmd::VehCycleSeat:
                if (ped.valid() && veh.valid())
                {
                    int curSeat = -2;
                    for (int st = -1; st <= 3; ++st)
                    {
                        if (VEHICLE::GET_PED_IN_VEHICLE_SEAT(veh, st) == ped) { curSeat = st; break; }
                    }
                    for (int step = 1; step <= 5; ++step)
                    {
                        const int nextSeat = ((curSeat + 1 + step) % 5) - 1;
                        if (VEHICLE::IS_VEHICLE_SEAT_FREE(veh, nextSeat))
                        {
                            PED::SET_PED_INTO_VEHICLE(ped, veh, nextSeat);
                            PostToast(nextSeat == -1 ? "Swapped to driver seat" : "Swapped passenger seat");
                            break;
                        }
                    }
                }
                else PostToast("Not in a vehicle");
                break;

            case Cmd::VehEnterSeat:
                if (ped.valid() && veh.valid())
                {
                    const int seat = std::clamp(s.vehSeatIdx, 0, 3) - 1;
                    if (VEHICLE::IS_VEHICLE_SEAT_FREE(veh, seat))
                    {
                        PED::SET_PED_INTO_VEHICLE(ped, veh, seat);
                        PostToast("Moved to selected seat");
                    }
                    else PostToast("Selected seat is occupied or unavailable");
                }
                else PostToast("Not in a vehicle");
                break;

            case Cmd::VehToggleExtra:
                if (veh.valid())
                {
                    const int exId = std::clamp(s.vehExtraIdx, 1, 12);
                    VEHICLE::SET_VEHICLE_EXTRA(veh, exId - 1, s.vehExtraDisable);
                    char msg[64];
                    std::snprintf(msg, sizeof(msg), "Vehicle Extra #%d %s", exId, s.vehExtraDisable ? "disabled" : "enabled");
                    PostToast(msg);
                }
                else PostToast("Not in a vehicle");
                break;

            case Cmd::VehDoorsOpen:
                if (veh.valid()) { for (int i = 0; i < 6; ++i) VEHICLE::SET_VEHICLE_DOOR_OPEN(veh, i, false, false); PostToast("Opened all doors"); }
                else PostToast("Not in a vehicle");
                break;

            case Cmd::VehDoorsClose:
                if (veh.valid()) { VEHICLE::SET_VEHICLE_DOORS_SHUT(veh, false); PostToast("Closed all doors"); }
                else PostToast("Not in a vehicle");
                break;

            case Cmd::VehDoorsPop:
                if (veh.valid()) { for (int i = 0; i < 6; ++i) VEHICLE::SET_VEHICLE_DOOR_BROKEN(veh, i, false); PostToast("Popped all doors off"); }
                else PostToast("Not in a vehicle");
                break;

            case Cmd::VehAlarmTrigger:
                if (veh.valid()) { VEHICLE::SET_VEHICLE_ALARM(veh, true); VEHICLE::START_VEHICLE_ALARM(veh); PostToast("Vehicle alarm triggered"); }
                else PostToast("Not in a vehicle");
                break;

            case Cmd::VehBurstTyres:
                if (veh.valid()) { for (int i = 0; i < 6; ++i) VEHICLE::SET_VEHICLE_TYRE_BURST(veh, i, true, 1000.0f); PostToast("All tyres burst"); }
                else PostToast("Not in a vehicle");
                break;

            case Cmd::VehHeliBladesFull:
                if (veh.valid()) { VEHICLE::SET_HELI_BLADES_FULL_SPEED(veh); PostToast("Rotor / prop blades at full speed"); }
                else PostToast("Not in an aircraft");
                break;

            case Cmd::VehToggleGear:
                if (veh.valid())
                {
                    const int st = VEHICLE::GET_LANDING_GEAR_STATE(veh);
                    const bool isRetracted = (st == 1 || st == 3);
                    VEHICLE::CONTROL_LANDING_GEAR(veh, isRetracted ? 2 : 1);
                    PostToast(isRetracted ? "Deploying landing gear" : "Retracting landing gear");
                }
                else PostToast("Not in an aircraft");
                break;

            case Cmd::VehWindowsDown:
                if (veh.valid()) VEHICLE::ROLL_DOWN_WINDOWS(veh);
                break;

            case Cmd::VehWindowsUp:
                if (veh.valid()) for (int i = 0; i < 6; ++i) VEHICLE::ROLL_UP_WINDOW(veh, i);
                break;

            case Cmd::VehSmashWindows:
                if (veh.valid()) for (int i = 0; i < 8; ++i) VEHICLE::SMASH_VEHICLE_WINDOW(veh, i);
                else PostToast("Not in a vehicle");
                break;

            case Cmd::VehWarpLast:
                if (ped.valid())
                {
                    Vehicle last = VEHICLE::GET_LAST_DRIVEN_VEHICLE();
                    if (!last.valid() || !ENTITY::DOES_ENTITY_EXIST(last)) last = PLAYER::GET_PLAYERS_LAST_VEHICLE();
                    if (last.valid() && ENTITY::DOES_ENTITY_EXIST(last))
                    {
                        PED::SET_PED_INTO_VEHICLE(ped, last, -1);
                        if (g_applied.noclip) g_noclipPos = ENTITY::GET_ENTITY_COORDS(last);
                        PostToast("Warped into last vehicle");
                    }
                    else PostToast("No last driven vehicle");
                }
                break;

            case Cmd::TrainLeaveStation:
                if (veh.valid() && VEHICLE::IS_THIS_MODEL_A_TRAIN(ENTITY::GET_ENTITY_MODEL(veh)))
                {
                    VEHICLE::TRAIN_LEAVE_STATION(veh);
                    PostToast("Train departing station");
                }
                else PostToast("Not in a train");
                break;

            case Cmd::SetClockNow:
                g_pinnedClockH = std::clamp(s.clockHour, 0, 23);
                g_pinnedClockM = std::clamp(s.clockMin, 0, 59);
                g_pinnedClockS = 0;
                CLOCK::SET_CLOCK_TIME(g_pinnedClockH, g_pinnedClockM, 0);
                PostToast("Clock updated");
                break;

            case Cmd::ApplyTimePreset:
            {
                const auto& tp = kTimePresets[std::clamp(s.timePresetIdx, 0, kTimePresetCount - 1)];
                g_pinnedClockH = tp.hour;
                g_pinnedClockM = tp.min;
                g_pinnedClockS = 0;
                CLOCK::SET_CLOCK_TIME(tp.hour, tp.min, 0);
                s.clockHour = tp.hour;
                s.clockMin  = tp.min;
                {
                    std::lock_guard<std::mutex> lock(g_stateMutex);
                    g_state.clockHour = tp.hour;
                    g_state.clockMin  = tp.min;
                }
                char msg[64];
                std::snprintf(msg, sizeof(msg), "Time set: %s", tp.label);
                PostToast(msg);
                break;
            }

            case Cmd::ApplyDatePreset:
            {
                const auto& dp = kDatePresets[std::clamp(s.datePresetIdx, 0, kDatePresetCount - 1)];
                CLOCK::SET_CLOCK_DATE(dp.day, dp.month, dp.year);
                char msg[64];
                std::snprintf(msg, sizeof(msg), "Date set: %s", dp.label);
                PostToast(msg);
                break;
            }

            case Cmd::HourForward:
            {
                const int nh = ((s.freezeClock ? g_pinnedClockH : CLOCK::GET_CLOCK_HOURS()) + 1) % 24;
                const int nm = s.freezeClock ? g_pinnedClockM : CLOCK::GET_CLOCK_MINUTES();
                g_pinnedClockH = nh;
                g_pinnedClockM = nm;
                s.clockHour = nh;
                s.clockMin  = nm;
                {
                    std::lock_guard<std::mutex> lock(g_stateMutex);
                    g_state.clockHour = nh;
                    g_state.clockMin  = nm;
                }
                CLOCK::SET_CLOCK_TIME(nh, nm, 0);
                char msg[48];
                std::snprintf(msg, sizeof(msg), "Clock: %02d:%02d", nh, nm);
                PostToast(msg);
                break;
            }

            case Cmd::HourBack:
            {
                const int nh = ((s.freezeClock ? g_pinnedClockH : CLOCK::GET_CLOCK_HOURS()) + 23) % 24;
                const int nm = s.freezeClock ? g_pinnedClockM : CLOCK::GET_CLOCK_MINUTES();
                g_pinnedClockH = nh;
                g_pinnedClockM = nm;
                s.clockHour = nh;
                s.clockMin  = nm;
                {
                    std::lock_guard<std::mutex> lock(g_stateMutex);
                    g_state.clockHour = nh;
                    g_state.clockMin  = nm;
                }
                CLOCK::SET_CLOCK_TIME(nh, nm, 0);
                char msg[48];
                std::snprintf(msg, sizeof(msg), "Clock: %02d:%02d", nh, nm);
                PostToast(msg);
                break;
            }

            case Cmd::ApplyWeather:
            {
                const Hash wh = joaat(kWeathers[std::clamp(s.weatherIdx, 0, kWeatherCount - 1)].id);
                WEATHER::CLEAR_OVERRIDE_WEATHER();
                WEATHER::CLEAR_WEATHER_TYPE_PERSIST();
                WEATHER::SET_WEATHER_TRANSITION(wh, wh, 1.0f, s.weatherLock);
                PostToast("Weather applied");
                break;
            }

            case Cmd::NextWeather:
            {
                const int nextIdx = (s.weatherIdx + 1) % kWeatherCount;
                {
                    std::lock_guard<std::mutex> lock(g_stateMutex);
                    g_state.weatherIdx = nextIdx;
                }
                const Hash wh = joaat(kWeathers[nextIdx].id);
                WEATHER::CLEAR_OVERRIDE_WEATHER();
                WEATHER::CLEAR_WEATHER_TYPE_PERSIST();
                WEATHER::SET_WEATHER_TRANSITION(wh, wh, 1.0f, s.weatherLock);
                char msg[64];
                std::snprintf(msg, sizeof(msg), "Weather: %s", kWeathers[nextIdx].label);
                PostToast(msg);
                break;
            }

            case Cmd::ClearWeather:
                WEATHER::SET_WEATHER_LOCK(false);
                WEATHER::CLEAR_OVERRIDE_WEATHER();
                WEATHER::CLEAR_WEATHER_TYPE_PERSIST();
                s.weatherLock = false;
                g_applied.weatherLock = false;
                g_clearWeatherLockReq.store(true, std::memory_order_release);
                {
                    std::lock_guard<std::mutex> lock(g_stateMutex);
                    g_state.weatherLock = false;
                }
                PostToast("Weather override cleared");
                break;

            case Cmd::ForceLightning:
                WEATHER::FORCE_LIGHTNING_FLASH();
                PostToast("Triggered lightning flash");
                break;

            case Cmd::DryRoadsNow:
                WEATHER::DRY_ROADS_AND_PUDDLES_NOW();
                if (s.roadWetness >= 0.0f || g_applied.roadWetness >= 0.0f)
                {
                    WEATHER::RESET_ROAD_WETNESS();
                    s.roadWetness = -0.1f;
                    g_applied.roadWetness = -0.1f;
                    std::lock_guard<std::mutex> lock(g_stateMutex);
                    g_state.roadWetness = -0.1f;
                }
                if (s.puddleLevel >= 0.0f || g_applied.puddleLevel >= 0.0f)
                {
                    WEATHER::RESET_PUDDLES();
                    s.puddleLevel = -0.1f;
                    g_applied.puddleLevel = -0.1f;
                    std::lock_guard<std::mutex> lock(g_stateMutex);
                    g_state.puddleLevel = -0.1f;
                }
                PostToast("Roads & puddles dried instantly");
                break;

            case Cmd::RadioTuneStation:
            {
                EnsureStationsScanned();
                uint32_t stHash = 0;
                char stName[48] = {};
                {
                    std::lock_guard<std::mutex> lock(g_stateMutex);
                    if (!g_liveStations.empty())
                    {
                        const int idx = std::clamp(s.stationIdx, 0, static_cast<int>(g_liveStations.size()) - 1);
                        stHash = g_liveStations[idx].hash;
                        std::snprintf(stName, sizeof(stName), "%s", g_liveStations[idx].label);
                    }
                }
                if (stHash != 0u)
                {
                    AUDIO::SET_RADIO_ON(true);
                    bool ok = AUDIO::TUNE_PLAYER_RADIO(stHash, 1u);
                    if (s.mobileRadio && ped.valid())
                    {
                        AUDIO::TURN_ENTITY_RADIO_ON(ped, true);
                        ok = AUDIO::TUNE_ENTITY_RADIO(ped, stHash, 1u) || ok;
                    }
                    else if (veh.valid())
                    {
                        AUDIO::TURN_ENTITY_RADIO_ON(veh, true);
                        ok = AUDIO::TUNE_ENTITY_RADIO(veh, stHash, 1u) || ok;
                    }
                    if (!ok && !veh.valid() && !s.mobileRadio)
                    {
                        PostToast("Enable Mobile Radio or enter a vehicle to tune");
                    }
                    else
                    {
                        char msg[96];
                        std::snprintf(msg, sizeof(msg), "Tuned: %s", stName);
                        PostToast(msg);
                    }
                }
                else PostToast("No radio stations available");
                break;
            }

            case Cmd::RadioOn:  AUDIO::SET_RADIO_ON(true);  PostToast("Radio enabled");  break;
            case Cmd::RadioOff: AUDIO::SET_RADIO_OFF(true); PostToast("Radio disabled"); break;

            case Cmd::RadioVehOn:
                if (veh.valid())
                {
                    const bool ok = AUDIO::TURN_ENTITY_RADIO_ON(veh, true);
                    PostToast(ok ? "Vehicle radio turned on" : "Vehicle has no radio receiver");
                }
                else PostToast("Not in a vehicle");
                break;

            case Cmd::RadioVehOff:
                if (veh.valid()) { AUDIO::TURN_ENTITY_RADIO_OFF(veh, true); PostToast("Vehicle radio turned off"); }
                else PostToast("Not in a vehicle");
                break;

            case Cmd::RadioSkip:
            {
                const Hash st = AUDIO::GET_PLAYER_RADIO_STATION();
                if (st)
                {
                    const float rem = AUDIO::GET_TRACK_REMAINING(st);
                    const float adv = (std::isfinite(rem) && rem > 0.2f && rem < 1200.0f) ? (rem + 0.75f) : 30.0f;
                    if (!AUDIO::ADVANCE_STATION(st, adv))
                    {
                        AUDIO::UNFREEZE_STATION(st);
                        if (!AUDIO::ADVANCE_STATION(st, adv))
                            AUDIO::SKIP_RADIO_FORWARD();
                    }
                    PostToast("Skipped to next track");
                }
                else
                {
                    AUDIO::SKIP_RADIO_FORWARD();
                }
                break;
            }

            case Cmd::RadioFastFwd:
            {
                const Hash st = AUDIO::GET_PLAYER_RADIO_STATION();
                if (st)
                {
                    bool ok = AUDIO::ADVANCE_STATION(st, 30.0f);
                    if (!ok)
                    {
                        AUDIO::UNFREEZE_STATION(st);
                        ok = AUDIO::ADVANCE_STATION(st, 30.0f);
                    }
                    PostToast(ok ? "Fast-forwarded +30s" : "Station cannot be seeked right now");
                }
                else PostToast("No active radio station");
                break;
            }

            case Cmd::RadioFreeze:
            {
                const Hash st = AUDIO::GET_PLAYER_RADIO_STATION();
                if (st)
                {
                    AUDIO::FREEZE_RADIO_STATION(st);
                    if (std::find(g_frozenStations.begin(), g_frozenStations.end(), st) == g_frozenStations.end())
                        g_frozenStations.push_back(st);
                    PostToast("Station playlist frozen");
                }
                else PostToast("No active radio station");
                break;
            }

            case Cmd::RadioUnfreeze:
            {
                const Hash st = AUDIO::GET_PLAYER_RADIO_STATION();
                if (st)
                {
                    AUDIO::UNFREEZE_STATION(st);
                    g_frozenStations.erase(std::remove(g_frozenStations.begin(), g_frozenStations.end(), st), g_frozenStations.end());
                    PostToast("Station playlist unfrozen");
                }
                else PostToast("No active radio station");
                break;
            }

            case Cmd::MusicStop:
                if (g_pendingMusicHash != 0)
                {
                    AUDIO::CANCEL_MUSIC_EVENT(g_pendingMusicHash);
                    g_pendingMusicHash  = 0;
                    g_pendingMusicLabel = nullptr;
                    g_pendingMusicTicks = 0;
                }
                AUDIO::TRIGGER_MUSIC_EVENT_WITH_HASH(0x40862D5Cu);
                PostToast("Dynamic music stop triggered");
                break;

            case Cmd::ApplyBodyStrength:
                if (ped.valid() && !WORLD::GET_IS_LOADING_SCREEN_ACTIVE())
                {
                    PED::SET_ATTRIBUTE_BASE_RANK(ped, 19, std::clamp(s.bodyStrength, 0, 100));
                    PostToast("Strength stat updated (save-persistent)");
                }
                break;

            case Cmd::KnockOffProps:
                if (ped.valid())
                {
                    PED::KNOCK_OFF_PED_PROP(ped, true, true, true, true);
                    PostToast("Hat, glasses and helmet removed");
                }
                break;

            case Cmd::BailOutVehicle:
                if (ped.valid() && veh.valid())
                {
                    PED::_WARP_PED_OUT_OF_VEHICLE(ped);
                    PostToast("Ejected cleanly from vehicle");
                }
                else
                {
                    PostToast("Not currently in a vehicle");
                }
                break;

            case Cmd::EvadeActiveLaw:
                if (ped.valid())
                {
                    const int incId = PLAYER::_GET_PLAYER_LAW_INCIDENT_ID(ped, 0, false);
                    if (incId >= 0) PLAYER::DELETE_INCIDENT(incId);
                    PLAYER::_CLEAR_WANTED_REGION_COOLDOWN(ped, 0);
                    PLAYER::_CLEAR_WANTED_WITNESS_TRACKERS(ped);
                    PLAYER::CLEAR_PLAYER_WANTED_LEVEL(ped);
                    PLAYER::CLEAR_APPEARANCE_AND_WEAPON_HEAT(ped, 0);
                    PostToast("Law incident, witnesses and heat cleared");
                }
                break;

            case Cmd::StripEnemiesAmmo:
                if (ped.valid() && shviIsWorldPoolReady())
                {
                    const Vec3 myPos = ENTITY::GET_ENTITY_COORDS(ped);
                    const ShviGuid* raw = nullptr;
                    const int32_t n = (std::min)(g_framePools.GetPeds(raw), 128);
                    int cnt = 0;
                    for (int32_t i = 0; i < n; ++i)
                    {
                        const Ped p{ raw[i].lo, raw[i].hi };
                        if (!p.valid() || p == ped || IsBodyguard(p) || ENTITY::IS_ENTITY_DEAD(p)) continue;
                        const Vec3 pp = ENTITY::GET_ENTITY_COORDS(p);
                        const float dx = pp.x - myPos.x, dy = pp.y - myPos.y, dz = pp.z - myPos.z;
                        if (dx * dx + dy * dy + dz * dz <= 6400.0f) { WEAPON::REMOVE_ALL_PED_AMMO(p); ++cnt; }
                    }
                    char msg[64];
                    std::snprintf(msg, sizeof(msg), "Emptied ammo from %d nearby NPCs", cnt);
                    PostToast(msg);
                }
                break;

            case Cmd::VehRoofLower:
                if (veh.valid()) { VEHICLE::LOWER_CONVERTIBLE_ROOF(veh, false); PostToast("Lowering convertible roof"); }
                else PostToast("Enter a vehicle first");
                break;

            case Cmd::VehRoofRaise:
                if (veh.valid()) { VEHICLE::RAISE_CONVERTIBLE_ROOF(veh, false); PostToast("Raising convertible roof"); }
                else PostToast("Enter a vehicle first");
                break;

            case Cmd::VehDetachTrailer:
                if (veh.valid()) { VEHICLE::DETACH_VEHICLE_FROM_TRAILER(veh); PostToast("Trailer detached"); }
                else PostToast("Enter a vehicle first");
                break;

            case Cmd::VehRandomizeTraffic:
                if (ped.valid() && shviIsWorldPoolReady())
                {
                    if (static_cast<int>(g_w10Tick) - g_lastRandTrafficTick < 120)
                    {
                        PostToast("Wait a moment before restyling traffic again");
                        break;
                    }
                    g_lastRandTrafficTick = static_cast<int>(g_w10Tick);
                    const Vec3 myPos = ENTITY::GET_ENTITY_COORDS(ped);
                    const ShviGuid* raw = nullptr;
                    const int32_t n = (std::min)(g_framePools.GetVehs(raw), 96);
                    int cnt = 0;
                    for (int32_t i = 0; i < n && cnt < 12; ++i)
                    {
                        const Vehicle cv{ raw[i].lo, raw[i].hi };
                        if (!IsSafeChaosVehicle(cv, veh)) continue;
                        const Vec3 vp = ENTITY::GET_ENTITY_COORDS(cv);
                        const float dx = vp.x - myPos.x, dy = vp.y - myPos.y, dz = vp.z - myPos.z;
                        if (dx * dx + dy * dy + dz * dz > 6400.0f) continue;
                        const uint64_t m64 = ENTITY::GET_ENTITY_MODEL(cv);
                        int matchCount = 0;
                        Hash picked = 0;
                        for (int k = 0; k < kVehLookPresetCount; ++k)
                        {
                            if (kVehLookPresets[k].modelHash == m64)
                            {
                                ++matchCount;
                                if ((static_cast<uint32_t>(i + g_w10Tick) % static_cast<uint32_t>(matchCount)) == 0u)
                                    picked = kVehLookPresets[k].presetHash;
                            }
                        }
                        if (picked != 0)
                        {
                            VEHICLE::SET_VEHICLE_PRESET(cv, picked);
                            ++cnt;
                        }
                        else
                        {
                            const auto& pm = kVehModPresets[(static_cast<uint32_t>(i + g_w10Tick)) % static_cast<uint32_t>(kVehModPresetCount)];
                            if (VEHICLE::IS_RECIPE_AVAILABLE_FOR_VEHICLE(cv, pm.hash))
                            {
                                VEHICLE::ADD_VEHICLE_RECIPE(cv, pm.hash);
                                ++cnt;
                            }
                        }
                    }
                    char msg[64];
                    std::snprintf(msg, sizeof(msg), "Restyled %d nearby vehicles", cnt);
                    PostToast(msg);
                }
                break;

            case Cmd::BoatResetBuoyancy:
                if (veh.valid()) { VEHICLE::_RESET_WATERCRAFT_BUOYANCY(veh); PostToast("Watercraft buoyancy reset"); }
                else PostToast("Enter a boat first");
                break;

            case Cmd::TrainWhistle:
                if (veh.valid()) { VEHICLE::_TRIGGER_TRAIN_WHISTLE(veh, 0x839504CBu, false, false); PostToast("Train whistle triggered"); }
                else PostToast("Board a train first");
                break;

            case Cmd::WorldEmpPulse:
                if (ped.valid() && shviIsWorldPoolReady())
                {
                    const Vec3 myPos = ENTITY::GET_ENTITY_COORDS(ped);
                    WEATHER::FORCE_LIGHTNING_FLASH_AT_COORDS(myPos);
                    const ShviGuid* rawV = nullptr;
                    const int32_t nv = (std::min)(g_framePools.GetVehs(rawV), 96);
                    int vCnt = 0;
                    for (int32_t i = 0; i < nv; ++i)
                    {
                        const Vehicle cv{ rawV[i].lo, rawV[i].hi };
                        if (!cv.valid() || cv == veh || !ENTITY::DOES_ENTITY_EXIST(cv)) continue;
                        const Vec3 vp = ENTITY::GET_ENTITY_COORDS(cv);
                        const float dx = vp.x - myPos.x, dy = vp.y - myPos.y, dz = vp.z - myPos.z;
                        if (dx * dx + dy * dy + dz * dz > 6400.0f) continue;
                        VEHICLE::SET_VEHICLE_ENGINE_ON(cv, false, true, true);
                        VEHICLE::SET_VEHICLE_LIGHTS(cv, 1);
                        VEHICLE::SET_VEHICLE_SIREN(cv, false);
                        AUDIO::TURN_ENTITY_RADIO_OFF(cv, true);
                        ++vCnt;
                    }
                    const ShviGuid* rawO = nullptr;
                    const int32_t no = (std::min)(g_framePools.GetObjs(rawO), 256);
                    for (int32_t i = 0; i < no; ++i)
                    {
                        const Entity o{ rawO[i].lo, rawO[i].hi };
                        if (!o.valid() || !ENTITY::DOES_ENTITY_EXIST(o)) continue;
                        const Vec3 op = ENTITY::GET_ENTITY_COORDS(o);
                        const float dx = op.x - myPos.x, dy = op.y - myPos.y, dz = op.z - myPos.z;
                        if (dx * dx + dy * dy + dz * dz <= 6400.0f) ENTITY::_SET_ENTITY_LIGHTS_DISABLED(o, true);
                    }
                    char msg[64];
                    std::snprintf(msg, sizeof(msg), "EMP pulse disabled %d vehicles & local lights", vCnt);
                    PostToast(msg);
                }
                break;

            case Cmd::WorldResetLoot:
                if (ped.valid() && shviIsWorldPoolReady())
                {
                    const Vec3 myPos = ENTITY::GET_ENTITY_COORDS(ped);
                    const ShviGuid* raw = nullptr;
                    const int32_t n = (std::min)(g_framePools.GetObjs(raw), 256);
                    int cnt = 0;
                    for (int32_t i = 0; i < n; ++i)
                    {
                        const Entity o{ raw[i].lo, raw[i].hi };
                        if (!o.valid() || !ENTITY::DOES_ENTITY_EXIST(o)) continue;
                        const Vec3 op = ENTITY::GET_ENTITY_COORDS(o);
                        const float dx = op.x - myPos.x, dy = op.y - myPos.y, dz = op.z - myPos.z;
                        if (dx * dx + dy * dy + dz * dz <= 3600.0f && ENTITY::IS_ENTITY_FULLY_LOOTED(o))
                        {
                            ENTITY::_SET_ENTITY_FULLY_LOOTED(o, false);
                            ++cnt;
                        }
                    }
                    char msg[64];
                    std::snprintf(msg, sizeof(msg), "Reset %d looted containers nearby", cnt);
                    PostToast(msg);
                }
                break;

            case Cmd::WorldShatterProps:
                if (ped.valid() && shviIsWorldPoolReady())
                {
                    const Vec3 myPos = ENTITY::GET_ENTITY_COORDS(ped);
                    const ShviGuid* raw = nullptr;
                    const int32_t n = (std::min)(g_framePools.GetObjs(raw), 256);
                    int cnt = 0;
                    for (int32_t i = 0; i < n; ++i)
                    {
                        const Object o{ raw[i].lo, raw[i].hi };
                        if (!o.valid() || !ENTITY::DOES_ENTITY_EXIST(o) || ENTITY::IS_ENTITY_A_MISSION_ENTITY(o)) continue;
                        const Vec3 op = ENTITY::GET_ENTITY_COORDS(o);
                        const float dx = op.x - myPos.x, dy = op.y - myPos.y, dz = op.z - myPos.z;
                        if (dx * dx + dy * dy + dz * dz <= 1600.0f)
                        {
                            ENTITY::BREAK_ALL_OBJECT_FRAGMENT_BONES(o);
                            ++cnt;
                        }
                    }
                    char msg[64];
                    std::snprintf(msg, sizeof(msg), "Shattered %d breakable props nearby", cnt);
                    PostToast(msg);
                }
                break;

            case Cmd::WorldRepairProps:
                if (ped.valid() && shviIsWorldPoolReady())
                {
                    const Vec3 myPos = ENTITY::GET_ENTITY_COORDS(ped);
                    const ShviGuid* raw = nullptr;
                    const int32_t n = (std::min)(g_framePools.GetObjs(raw), 256);
                    int cnt = 0;
                    for (int32_t i = 0; i < n; ++i)
                    {
                        const Object o{ raw[i].lo, raw[i].hi };
                        if (!o.valid() || !ENTITY::DOES_ENTITY_EXIST(o)) continue;
                        const Vec3 op = ENTITY::GET_ENTITY_COORDS(o);
                        const float dx = op.x - myPos.x, dy = op.y - myPos.y, dz = op.z - myPos.z;
                        if (dx * dx + dy * dy + dz * dz <= 2500.0f)
                        {
                            ENTITY::FIX_OBJECT_FRAGMENT(o);
                            ++cnt;
                        }
                    }
                    char msg[64];
                    std::snprintf(msg, sizeof(msg), "Repaired %d broken props nearby", cnt);
                    PostToast(msg);
                }
                break;

            case Cmd::WorldSkyDropCrowd:
                if (ped.valid() && shviIsWorldPoolReady())
                {
                    const Vec3 myPos = ENTITY::GET_ENTITY_COORDS(ped);
                    const ShviGuid* raw = nullptr;
                    const int32_t n = (std::min)(g_framePools.GetPeds(raw), 128);
                    int cnt = 0;
                    for (int32_t i = 0; i < n && cnt < 20; ++i)
                    {
                        const Ped p{ raw[i].lo, raw[i].hi };
                        if (!IsSafeChaosPed(p, ped) || !PED::IS_PED_HUMAN(p)) continue;
                        const Vec3 pp = ENTITY::GET_ENTITY_COORDS(p);
                        const float dx = pp.x - myPos.x, dy = pp.y - myPos.y, dz = pp.z - myPos.z;
                        if (dx * dx + dy * dy + dz * dz > 2500.0f) continue;
                        ENTITY::SET_ENTITY_COORDS_NO_OFFSET(p, { pp.x, pp.y, pp.z + 120.0f }, false, false, false);
                        PED::TASK_PARACHUTE(p);
                        PED::FORCE_PED_TO_OPEN_PARACHUTE(p);
                        ++cnt;
                    }
                    char msg[64];
                    std::snprintf(msg, sizeof(msg), "Sky-dropped %d nearby NPCs with parachutes", cnt);
                    PostToast(msg);
                }
                break;

            case Cmd::WorldTriggerCarAlarms:
                if (ped.valid() && shviIsWorldPoolReady())
                {
                    const Vec3 myPos = ENTITY::GET_ENTITY_COORDS(ped);
                    const ShviGuid* raw = nullptr;
                    const int32_t n = (std::min)(g_framePools.GetVehs(raw), 96);
                    int cnt = 0;
                    for (int32_t i = 0; i < n; ++i)
                    {
                        const Vehicle cv{ raw[i].lo, raw[i].hi };
                        if (!cv.valid() || cv == veh || !ENTITY::DOES_ENTITY_EXIST(cv)) continue;
                        const Vec3 vp = ENTITY::GET_ENTITY_COORDS(cv);
                        const float dx = vp.x - myPos.x, dy = vp.y - myPos.y, dz = vp.z - myPos.z;
                        if (dx * dx + dy * dy + dz * dz <= 6400.0f)
                        {
                            VEHICLE::SET_VEHICLE_ALARM(cv, true);
                            VEHICLE::START_VEHICLE_ALARM(cv);
                            ++cnt;
                        }
                    }
                    char msg[64];
                    std::snprintf(msg, sizeof(msg), "Triggered alarms on %d nearby vehicles", cnt);
                    PostToast(msg);
                }
                break;

            case Cmd::WorldFillPeds:
                WORLD::INSTANTLY_FILL_PED_POPULATION();
                PostToast("Pedestrian population refilled");
                break;

            case Cmd::WorldFillTraffic:
                WORLD::INSTANTLY_FILL_VEHICLE_POPULATION();
                PostToast("Vehicle traffic population refilled");
                break;

            case Cmd::WorldDeleteTrains:
                WORLD::DELETE_ALL_TRAINS();
                PostToast("Cleared active trains");
                break;

            case Cmd::RandomWeather:
                WEATHER::CLEAR_OVERRIDE_WEATHER();
                WEATHER::CLEAR_WEATHER_TYPE_PERSIST();
                WEATHER::SET_RANDOM_WEATHER_TYPE(true);
                PostToast("Rolled random Leonida weather");
                break;

            case Cmd::RadioBroadcastAll:
                if (ped.valid() && shviIsWorldPoolReady())
                {
                    uint32_t stHash = AUDIO::GET_PLAYER_RADIO_STATION();
                    if (!stHash)
                    {
                        std::lock_guard<std::mutex> lock(g_stateMutex);
                        if (!g_liveStations.empty())
                            stHash = g_liveStations[std::clamp(s.stationIdx, 0, static_cast<int>(g_liveStations.size()) - 1)].hash;
                        else
                            stHash = kKnownStations[std::clamp(s.stationIdx, 0, kKnownStationCount - 1)].hash;
                    }
                    const Vec3 myPos = ENTITY::GET_ENTITY_COORDS(ped);
                    if (std::isfinite(myPos.x))
                    {
                        const ShviGuid* raw = nullptr;
                        const int32_t n = (std::min)(g_framePools.GetVehs(raw), 96);
                        int cnt = 0;
                        for (int32_t i = 0; i < n; ++i)
                        {
                            const Vehicle cv{ raw[i].lo, raw[i].hi };
                            if (!cv.valid() || cv == veh || !ENTITY::DOES_ENTITY_EXIST(cv)) continue;
                            const Vec3 vp = ENTITY::GET_ENTITY_COORDS(cv);
                            if (!std::isfinite(vp.x)) continue;
                            const float dx = vp.x - myPos.x, dy = vp.y - myPos.y, dz = vp.z - myPos.z;
                            if (dx * dx + dy * dy + dz * dz <= 6400.0f)
                            {
                                AUDIO::TURN_ENTITY_RADIO_ON(cv, true);
                                AUDIO::TUNE_ENTITY_RADIO(cv, stHash, 1u);
                                AUDIO::SET_ENTITY_RADIO_GAIN(cv, 1.0f, true);
                                ++cnt;
                            }
                        }
                        char msg[64];
                        std::snprintf(msg, sizeof(msg), "Broadcast station to %d nearby vehicles", cnt);
                        PostToast(msg);
                    }
                }
                break;

            case Cmd::RadioMuteTraffic:
                if (ped.valid() && shviIsWorldPoolReady())
                {
                    const Vec3 myPos = ENTITY::GET_ENTITY_COORDS(ped);
                    const ShviGuid* raw = nullptr;
                    const int32_t n = (std::min)(g_framePools.GetVehs(raw), 96);
                    int cnt = 0;
                    for (int32_t i = 0; i < n; ++i)
                    {
                        const Vehicle cv{ raw[i].lo, raw[i].hi };
                        if (!cv.valid() || cv == veh || !ENTITY::DOES_ENTITY_EXIST(cv)) continue;
                        const Vec3 vp = ENTITY::GET_ENTITY_COORDS(cv);
                        if (!std::isfinite(vp.x)) continue;
                        const float dx = vp.x - myPos.x, dy = vp.y - myPos.y, dz = vp.z - myPos.z;
                        if (dx * dx + dy * dy + dz * dz <= 6400.0f)
                        {
                            AUDIO::TURN_ENTITY_RADIO_OFF(cv, true);
                            ++cnt;
                        }
                    }
                    char msg[64];
                    std::snprintf(msg, sizeof(msg), "Muted radios on %d nearby vehicles", cnt);
                    PostToast(msg);
                }
                break;

            case Cmd::RadioRestartTrack:
            {
                const Hash st = AUDIO::GET_PLAYER_RADIO_STATION();
                if (st)
                {
                    bool ok = AUDIO::SEEK_RADIO_STATION_TRACK(st, 0.0f);
                    if (!ok)
                    {
                        AUDIO::UNFREEZE_STATION(st);
                        ok = AUDIO::SEEK_RADIO_STATION_TRACK(st, 0.0f);
                    }
                    PostToast(ok ? "Track restarted from 0:00" : "Station cannot be restarted right now");
                }
                else PostToast("No active radio station");
                break;
            }

            case Cmd::RadioRewind30s:
            {
                const Hash st = AUDIO::GET_PLAYER_RADIO_STATION();
                if (st)
                {
                    const float el = AUDIO::GET_TRACK_ELAPSED(st);
                    const float tgt = (std::isfinite(el) && el > 30.0f) ? (el - 30.0f) : 0.0f;
                    bool ok = AUDIO::SEEK_RADIO_STATION_TRACK(st, tgt);
                    if (!ok)
                    {
                        AUDIO::UNFREEZE_STATION(st);
                        ok = AUDIO::SEEK_RADIO_STATION_TRACK(st, tgt);
                    }
                    PostToast(ok ? "Rewound track by 30 seconds" : "Station cannot be rewound right now");
                }
                else
                {
                    PostToast("No active radio station");
                }
                break;
            }

            case Cmd::RadioUnlockAll:
            {
                for (int i = 0; i < kKnownStationCount; ++i) AUDIO::UNLOCK_RADIO_STATION(kKnownStations[i].hash);
                for (const auto& ls : g_liveStations) AUDIO::UNLOCK_RADIO_STATION(ls.hash);
                g_stationsScanned = false;
                PostToast("Unlocked all radio stations");
                break;
            }

            case Cmd::RadioSilenceNpcs:
                if (ped.valid() && shviIsWorldPoolReady())
                {
                    const Vec3 myPos = ENTITY::GET_ENTITY_COORDS(ped);
                    const ShviGuid* raw = nullptr;
                    const int32_t n = (std::min)(g_framePools.GetPeds(raw), 128);
                    int cnt = 0;
                    for (int32_t i = 0; i < n; ++i)
                    {
                        const Ped p{ raw[i].lo, raw[i].hi };
                        if (!p.valid() || p == ped || !ENTITY::DOES_ENTITY_EXIST(p)) continue;
                        const Vec3 pp = ENTITY::GET_ENTITY_COORDS(p);
                        const float dx = pp.x - myPos.x, dy = pp.y - myPos.y, dz = pp.z - myPos.z;
                        if (dx * dx + dy * dy + dz * dz <= 2500.0f)
                        {
                            AUDIO::STOP_CURRENT_PLAYING_SPEECH(p, 0);
                            AUDIO::STOP_CURRENT_PLAYING_AMBIENT_SPEECH(p, 0);
                            ++cnt;
                        }
                    }
                    char msg[64];
                    std::snprintf(msg, sizeof(msg), "Silenced %d nearby NPCs", cnt);
                    PostToast(msg);
                }
                break;

            case Cmd::HeliRappelNow:
                if (ped.valid() && veh.valid())
                {
                    const uint64_t mdl = ENTITY::GET_ENTITY_MODEL(veh);
                    if (!mdl || !VEHICLE::IS_THIS_MODEL_A_HELI(mdl))
                    {
                        PostToast("Rappel only works from a helicopter");
                    }
                    else if (VEHICLE::GET_PED_IN_VEHICLE_SEAT(veh, -1) == ped)
                    {
                        PostToast("Swap to a rear passenger seat to rappel");
                    }
                    else
                    {
                        PED::TASK_RAPPEL_FROM_HELI(ped, 10.0f);
                        PostToast("Rappelling from helicopter");
                    }
                }
                else PostToast("Board a helicopter as a passenger first");
                break;

            case Cmd::VehDeepRepair:
                if (veh.valid())
                {
                    VEHICLE::_SET_VEHICLE_FIXED_2(veh, true);
                    VEHICLE::REMOVE_DECALS_FROM_VEHICLE(veh);
                    VEHICLE::SET_VEHICLE_BODY_HEALTH(veh, 1.0f);
                    VEHICLE::SET_VEHICLE_ENGINE_HEALTH(veh, 1.0f);
                    VEHICLE::SET_VEHICLE_DIRT_LEVEL(veh, 0.0f);
                    VEHICLE::_SET_VEHICLE_SHADER_DIRT_LEVEL(veh, 0.0f);
                    VEHICLE::SET_VEHICLE_MUD_LEVEL(veh, 0.0f);
                    for (int i = 0; i < 8; ++i) VEHICLE::SET_VEHICLE_TYRE_FIXED(veh, i);
                    VEHICLE::SET_VEHICLE_WHEELS_FIXED(veh);
                    PostToast("Deep-repaired vehicle & attached trailers");
                }
                else PostToast("Not in a vehicle");
                break;

            case Cmd::VehResetWheels:
                if (veh.valid())
                {
                    VEHICLE::RESET_VEHICLE_WHEELS(veh, true);
                    VEHICLE::SET_VEHICLE_WHEELS_FIXED(veh);
                    PostToast("Wheels & suspension reset");
                }
                else PostToast("Not in a vehicle");
                break;

            case Cmd::VehStripGlass:
                if (veh.valid())
                {
                    for (int i = 0; i < 8; ++i) VEHICLE::REMOVE_VEHICLE_WINDOW(veh, i);
                    PostToast("Stripped all vehicle glass panels");
                }
                else PostToast("Not in a vehicle");
                break;

            case Cmd::WorldCowerWave:
                if (ped.valid() && shviIsWorldPoolReady())
                {
                    const Vec3 myPos = ENTITY::GET_ENTITY_COORDS(ped);
                    if (std::isfinite(myPos.x))
                    {
                        const ShviGuid* raw = nullptr;
                        const int32_t n = (std::min)(g_framePools.GetPeds(raw), 128);
                        int cnt = 0;
                        for (int32_t i = 0; i < n && cnt < 24; ++i)
                        {
                            const Ped p{ raw[i].lo, raw[i].hi };
                            if (!IsSafeChaosPed(p, ped) || PED::IS_PED_IN_ANY_VEHICLE(p)) continue;
                            const Vec3 pp = ENTITY::GET_ENTITY_COORDS(p);
                            if (!std::isfinite(pp.x)) continue;
                            const float dx = pp.x - myPos.x, dy = pp.y - myPos.y, dz = pp.z - myPos.z;
                            if (dx * dx + dy * dy + dz * dz <= 2025.0f)
                            {
                                PED::TASK_COWER(p, 12000, ped, 0);
                                ++cnt;
                            }
                        }
                        char msg[64];
                        std::snprintf(msg, sizeof(msg), "Cower wave hit %d nearby NPCs", cnt);
                        PostToast(msg);
                    }
                }
                else PostToast("World pools unavailable");
                break;

            case Cmd::WorldSleepWave:
                if (ped.valid() && shviIsWorldPoolReady())
                {
                    const Vec3 myPos = ENTITY::GET_ENTITY_COORDS(ped);
                    if (std::isfinite(myPos.x))
                    {
                        const ShviGuid* raw = nullptr;
                        const int32_t n = (std::min)(g_framePools.GetPeds(raw), 128);
                        int cnt = 0;
                        for (int32_t i = 0; i < n && cnt < 24; ++i)
                        {
                            const Ped p{ raw[i].lo, raw[i].hi };
                            if (!IsSafeChaosPed(p, ped) || PED::IS_PED_IN_ANY_VEHICLE(p)) continue;
                            const Vec3 pp = ENTITY::GET_ENTITY_COORDS(p);
                            if (!std::isfinite(pp.x)) continue;
                            const float dx = pp.x - myPos.x, dy = pp.y - myPos.y, dz = pp.z - myPos.z;
                            if (dx * dx + dy * dy + dz * dz <= 2025.0f)
                            {
                                PED::TASK_KNOCKED_OUT(p, 15000, false);
                                ++cnt;
                            }
                        }
                        char msg[64];
                        std::snprintf(msg, sizeof(msg), "Knocked out %d nearby NPCs", cnt);
                        PostToast(msg);
                    }
                }
                else PostToast("World pools unavailable");
                break;

            case Cmd::WorldEjectRiders:
                if (ped.valid() && shviIsWorldPoolReady())
                {
                    const Vec3 myPos = ENTITY::GET_ENTITY_COORDS(ped);
                    if (std::isfinite(myPos.x))
                    {
                        const ShviGuid* raw = nullptr;
                        const int32_t n = (std::min)(g_framePools.GetPeds(raw), 128);
                        int cnt = 0;
                        for (int32_t i = 0; i < n && cnt < 24; ++i)
                        {
                            const Ped p{ raw[i].lo, raw[i].hi };
                            if (!IsSafeChaosPed(p, ped) || !PED::IS_PED_IN_ANY_VEHICLE(p)) continue;
                            const Vec3 pp = ENTITY::GET_ENTITY_COORDS(p);
                            if (!std::isfinite(pp.x)) continue;
                            const float dx = pp.x - myPos.x, dy = pp.y - myPos.y, dz = pp.z - myPos.z;
                            if (dx * dx + dy * dy + dz * dz <= 3600.0f)
                            {
                                PED::KNOCK_PED_OFF_VEHICLE(p);
                                ++cnt;
                            }
                        }
                        char msg[64];
                        std::snprintf(msg, sizeof(msg), "Ejected %d nearby drivers & riders", cnt);
                        PostToast(msg);
                    }
                }
                else PostToast("World pools unavailable");
                break;

            case Cmd::WorldRoadRageSquad:
                if (ped.valid() && shviIsWorldPoolReady())
                {
                    const Vec3 myPos = ENTITY::GET_ENTITY_COORDS(ped);
                    if (std::isfinite(myPos.x))
                    {
                        Entity tgt{};
                        PLAYER::GET_ENTITY_PLAYER_IS_FREE_AIMING_AT(0, &tgt);
                        if (!tgt.valid() || tgt == ped || tgt == veh) tgt = mover;
                        const ShviGuid* raw = nullptr;
                        const int32_t n = (std::min)(g_framePools.GetVehs(raw), 96);
                        int cnt = 0;
                        for (int32_t i = 0; i < n && cnt < 8; ++i)
                        {
                            const Vehicle cv{ raw[i].lo, raw[i].hi };
                            if (!IsSafeChaosVehicle(cv, veh) || cv == tgt) continue;
                            const Vec3 vp = ENTITY::GET_ENTITY_COORDS(cv);
                            if (!std::isfinite(vp.x)) continue;
                            const float dx = vp.x - myPos.x, dy = vp.y - myPos.y, dz = vp.z - myPos.z;
                            if (dx * dx + dy * dy + dz * dz > 6400.0f) continue;
                            const Ped drv = VEHICLE::GET_PED_IN_VEHICLE_SEAT(cv, -1);
                            if (drv.valid() && drv != ped && !ENTITY::IS_ENTITY_DEAD(drv))
                            {
                                PED::SET_DRIVER_AGGRESSIVENESS(drv, 1.0f);
                                PED::TASK_VEHICLE_CHASE(drv, tgt, 0);
                                ++cnt;
                            }
                        }
                        char msg[64];
                        std::snprintf(msg, sizeof(msg), "%d drivers locked into road-rage chase", cnt);
                        PostToast(msg);
                    }
                }
                else PostToast("World pools unavailable");
                break;

            case Cmd::WorldCitizensArrest:
                if (ped.valid() && shviIsWorldPoolReady())
                {
                    const Vec3 myPos = ENTITY::GET_ENTITY_COORDS(ped);
                    if (std::isfinite(myPos.x))
                    {
                        const ShviGuid* raw = nullptr;
                        const int32_t n = (std::min)(g_framePools.GetPeds(raw), 128);
                        std::vector<Ped> near;
                        near.reserve(16);
                        for (int32_t i = 0; i < n && near.size() < 16; ++i)
                        {
                            const Ped p{ raw[i].lo, raw[i].hi };
                            if (!IsSafeChaosPed(p, ped) || PED::IS_PED_IN_ANY_VEHICLE(p)) continue;
                            const Vec3 pp = ENTITY::GET_ENTITY_COORDS(p);
                            if (!std::isfinite(pp.x)) continue;
                            const float dx = pp.x - myPos.x, dy = pp.y - myPos.y, dz = pp.z - myPos.z;
                            if (dx * dx + dy * dy + dz * dz <= 2025.0f) near.push_back(p);
                        }
                        int pairs = 0;
                        for (size_t i = 0; i + 1 < near.size(); i += 2)
                        {
                            PED::TASK_ARREST_PED(near[i], near[i + 1]);
                            ++pairs;
                        }
                        char msg[64];
                        std::snprintf(msg, sizeof(msg), "Triggered %d citizen's arrest pairs", pairs);
                        PostToast(msg);
                    }
                }
                else PostToast("World pools unavailable");
                break;

            case Cmd::WorldCrowdHopWave:
                if (ped.valid() && shviIsWorldPoolReady())
                {
                    const Vec3 myPos = ENTITY::GET_ENTITY_COORDS(ped);
                    if (std::isfinite(myPos.x))
                    {
                        const ShviGuid* raw = nullptr;
                        const int32_t n = (std::min)(g_framePools.GetPeds(raw), 128);
                        int cnt = 0;
                        for (int32_t i = 0; i < n && cnt < 24; ++i)
                        {
                            const Ped p{ raw[i].lo, raw[i].hi };
                            if (!IsSafeChaosPed(p, ped) || PED::IS_PED_IN_ANY_VEHICLE(p)) continue;
                            const Vec3 pp = ENTITY::GET_ENTITY_COORDS(p);
                            if (!std::isfinite(pp.x)) continue;
                            const float dx = pp.x - myPos.x, dy = pp.y - myPos.y, dz = pp.z - myPos.z;
                            if (dx * dx + dy * dy + dz * dz <= 2025.0f)
                            {
                                PED::TASK_JUMP(p);
                                ++cnt;
                            }
                        }
                        char msg[64];
                        std::snprintf(msg, sizeof(msg), "Made %d nearby NPCs jump", cnt);
                        PostToast(msg);
                    }
                }
                else PostToast("World pools unavailable");
                break;

            case Cmd::WorldWildlifeCharge:
                if (ped.valid() && shviIsWorldPoolReady())
                {
                    const Vec3 myPos = ENTITY::GET_ENTITY_COORDS(ped);
                    if (std::isfinite(myPos.x))
                    {
                        Entity aimed{};
                        PLAYER::GET_ENTITY_PLAYER_IS_FREE_AIMING_AT(0, &aimed);
                        Ped target = (aimed.valid() && ENTITY::IS_ENTITY_A_PED(aimed) && aimed != ped) ? aimed : Ped{};
                        const ShviGuid* raw = nullptr;
                        const int32_t n = (std::min)(g_framePools.GetPeds(raw), 192);
                        if (!target.valid())
                        {
                            float bestD2 = 3600.0f;
                            for (int32_t i = 0; i < n; ++i)
                            {
                                const Ped c{ raw[i].lo, raw[i].hi };
                                if (!IsSafeChaosPed(c, ped)) continue;
                                const Vec3 cp = ENTITY::GET_ENTITY_COORDS(c);
                                if (!std::isfinite(cp.x)) continue;
                                const float dx = cp.x - myPos.x, dy = cp.y - myPos.y, dz = cp.z - myPos.z;
                                const float d2 = dx * dx + dy * dy + dz * dz;
                                if (d2 < bestD2) { bestD2 = d2; target = c; }
                            }
                        }
                        if (!target.valid()) target = ped;
                        int cnt = 0;
                        for (int32_t i = 0; i < n && cnt < 16; ++i)
                        {
                            const Ped a{ raw[i].lo, raw[i].hi };
                            if (!a.valid() || a == ped || a == target || ENTITY::IS_ENTITY_DEAD(a) || PED::IS_PED_HUMAN(a)) continue;
                            const Vec3 ap = ENTITY::GET_ENTITY_COORDS(a);
                            if (!std::isfinite(ap.x)) continue;
                            const float dx = ap.x - myPos.x, dy = ap.y - myPos.y, dz = ap.z - myPos.z;
                            if (dx * dx + dy * dy + dz * dz <= 6400.0f)
                            {
                                PED::TASK_COMBAT_ANIMAL_CHARGE_PED(a, target);
                                ++cnt;
                            }
                        }
                        char msg[64];
                        std::snprintf(msg, sizeof(msg), "Ordered %d nearby animals to charge", cnt);
                        PostToast(msg);
                    }
                }
                else PostToast("World pools unavailable");
                break;

            case Cmd::WorldUnanchorProps:
                if (ped.valid() && shviIsWorldPoolReady())
                {
                    const Vec3 myPos = ENTITY::GET_ENTITY_COORDS(ped);
                    if (std::isfinite(myPos.x))
                    {
                        const ShviGuid* raw = nullptr;
                        const int32_t n = (std::min)(g_framePools.GetObjs(raw), 256);
                        int cnt = 0;
                        for (int32_t i = 0; i < n && cnt < 48; ++i)
                        {
                            const Object o{ raw[i].lo, raw[i].hi };
                            if (!o.valid() || ENTITY::IS_ENTITY_A_MISSION_ENTITY(o)) continue;
                            const Vec3 op = ENTITY::GET_ENTITY_COORDS(o);
                            if (!std::isfinite(op.x)) continue;
                            const float dx = op.x - myPos.x, dy = op.y - myPos.y, dz = op.z - myPos.z;
                            if (dx * dx + dy * dy + dz * dz <= 1600.0f)
                            {
                                ENTITY::SET_ENTITY_DYNAMIC(o, true);
                                WORLD::ACTIVATE_PHYSICS(o);
                                ++cnt;
                            }
                        }
                        char msg[64];
                        std::snprintf(msg, sizeof(msg), "Unanchored %d nearby props for physics", cnt);
                        PostToast(msg);
                    }
                }
                else PostToast("World pools unavailable");
                break;

            case Cmd::WorldKillSpinner:
                GRAPHICS::BUSYSPINNER_OFF();
                PostToast("Cleared stuck loading spinner");
                break;

            case Cmd::WorldUnlockMinimap:
                MAP::UNLOCK_MINIMAP_ANGLE();
                PostToast("Minimap angle unlocked");
                break;

            case Cmd::WorldKillCamAimed:
                if (ped.valid())
                {
                    Entity aimed{};
                    if (!PLAYER::GET_ENTITY_PLAYER_IS_FREE_AIMING_AT(0, &aimed) || !aimed.valid())
                    {
                        ShotHit hit{};
                        if (ResolveShotPureNative(ped, veh, hit) && hit.ent.valid())
                            aimed = hit.ent;
                    }
                    if (aimed.valid() && ENTITY::DOES_ENTITY_EXIST(aimed) && ENTITY::IS_ENTITY_A_PED(aimed) && aimed != ped)
                    {
                        CAMERA::_REACTIVATE_PED_HEADSHOT_EXECUTE_SLOWCAM(aimed, true, true);
                        PostToast("Triggered slow-mo kill cam on target");
                    }
                    else PostToast("Aim at a pedestrian to trigger kill cam");
                }
                break;

            case Cmd::BlendWeatherSlow:
            {
                const auto& w = kWeathers[std::clamp(s.weatherIdx, 0, kWeatherCount - 1)];
                if (s.weatherLock || g_applied.weatherLock)
                {
                    WEATHER::SET_WEATHER_LOCK(false);
                    s.weatherLock = false;
                    g_applied.weatherLock = false;
                    g_clearWeatherLockReq.store(true, std::memory_order_release);
                    std::lock_guard<std::mutex> lock(g_stateMutex);
                    g_state.weatherLock = false;
                }
                WEATHER::CLEAR_OVERRIDE_WEATHER();
                WEATHER::CLEAR_WEATHER_TYPE_PERSIST();
                WEATHER::SET_WEATHER_TYPE(joaat(w.id), false, true, true, 10.0f, false, false);
                char msg[80];
                std::snprintf(msg, sizeof(msg), "Blending smoothly to %s (10s)", w.label);
                PostToast(msg);
                break;
            }

            case Cmd::RadioSkipDialogue:
                AUDIO::_STOP_ALL_SCRIPTED_CONVERSATIONS(false, true, false);
                PostToast("Skipped active scripted dialogue");
                break;

            case Cmd::RadioPlayMusicCue:
            {
                const auto& cue = kMusicCues[std::clamp(s.musicCueIdx, 0, kMusicCueCount - 1)];
                if (g_pendingMusicHash != 0 && g_pendingMusicHash != cue.hash)
                {
                    AUDIO::CANCEL_MUSIC_EVENT(g_pendingMusicHash);
                    g_pendingMusicHash  = 0;
                    g_pendingMusicLabel = nullptr;
                    g_pendingMusicTicks = 0;
                }
                if (AUDIO::PREPARE_MUSIC_EVENT(cue.hash))
                {
                    const bool ok = AUDIO::TRIGGER_MUSIC_EVENT_WITH_HASH(cue.hash);
                    char msg[88];
                    std::snprintf(msg, sizeof(msg), ok ? "Triggered music cue: %s" : "Music cue unavailable in this area: %s", cue.label);
                    PostToast(msg);
                }
                else
                {
                    g_pendingMusicHash  = cue.hash;
                    g_pendingMusicLabel = cue.label;
                    g_pendingMusicTicks = 0;
                }
                break;
            }

            case Cmd::PartnerBring:
                if (STREAMING::IS_PLAYER_SWITCH_IN_PROGRESS()) { PostToast("Wait for character switch to finish"); break; }
                if (ped.valid())
                {
                    const Ped partner = PLAYER::VI_GET_SECONDARY_PLAYER_PED();
                    if (partner.valid() && partner != ped && ENTITY::DOES_ENTITY_EXIST(partner))
                    {
                        if (veh.valid())
                        {
                            PED::TASK_WARP_PED_INTO_VEHICLE(partner, veh, -2);
                            PostToast("Partner warped into your vehicle");
                        }
                        else
                        {
                            const Vec3 dst = ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(ped, { 1.6f, 1.6f, 0.2f });
                            ENTITY::SET_ENTITY_COORDS_NO_OFFSET(partner, dst, true, false, false);
                            PostToast("Brought partner to your position");
                        }
                    }
                    else PostToast("Secondary partner not currently spawned");
                }
                break;

            case Cmd::PartnerTeleportTo:
                if (STREAMING::IS_PLAYER_SWITCH_IN_PROGRESS()) { PostToast("Wait for character switch to finish"); break; }
                if (mover.valid())
                {
                    const Ped partner = PLAYER::VI_GET_SECONDARY_PLAYER_PED();
                    if (partner.valid() && partner != ped && ENTITY::DOES_ENTITY_EXIST(partner))
                    {
                        const Vec3 pp = ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(partner, { 0.0f, -2.0f, 0.4f });
                        ENTITY::SET_ENTITY_COORDS(mover, pp);
                        if (g_applied.noclip) g_noclipPos = pp;
                        PostToast("Teleported to partner");
                    }
                    else PostToast("Secondary partner not currently spawned");
                }
                break;

            case Cmd::PartnerHealClean:
            {
                const Ped partner = PLAYER::VI_GET_SECONDARY_PLAYER_PED();
                if (partner.valid() && partner != ped && ENTITY::DOES_ENTITY_EXIST(partner))
                {
                    PED::REVIVE_INJURED_PED(partner);
                    const int mx = ENTITY::GET_ENTITY_MAX_HEALTH(partner);
                    ENTITY::SET_ENTITY_HEALTH(partner, mx > 0 ? mx : 200);
                    for (int sl = 0; sl < 6; ++sl)
                    {
                        const float amx = PED::GET_PED_MAX_ARMOUR_IN_SLOT(partner, sl);
                        if (amx > 0.0f) PED::SET_PED_ARMOUR_IN_SLOT_EX(partner, amx, sl, false);
                    }
                    PED::CLEAR_PED_BLOOD_DAMAGE(partner);
                    PED::CLEAR_PED_ENV_DIRT(partner);
                    PED::CLEAR_PED_WETNESS(partner);
                    PostToast("Partner healed, revived, and cleaned");
                }
                else PostToast("Secondary partner not currently spawned");
                break;
            }

            case Cmd::PartnerArmAll:
            {
                const Ped partner = PLAYER::VI_GET_SECONDARY_PLAYER_PED();
                if (partner.valid() && partner != ped && ENTITY::DOES_ENTITY_EXIST(partner))
                {
                    const auto& kit = kLoadouts[std::clamp(s.loadoutIdx, 0, kLoadoutCount - 1)];
                    WEAPON::GIVE_WEAPON_COLLECTION_TO_PED(partner, kit.hash);
                    PostToast("Armed partner with selected loadout");
                }
                else PostToast("Secondary partner not currently spawned");
                break;
            }

            case Cmd::PartnerIssueOrder:
                if (STREAMING::IS_PLAYER_SWITCH_IN_PROGRESS()) { PostToast("Wait for character switch to finish"); break; }
                if (ped.valid())
                {
                    const Ped partner = PLAYER::VI_GET_SECONDARY_PLAYER_PED();
                    if (partner.valid() && partner != ped && ENTITY::DOES_ENTITY_EXIST(partner))
                    {
                        const int ord = std::clamp(s.partnerOrderIdx, 0, 5);
                        if (ord == 0 && !veh.valid()) { PostToast("Enter a vehicle first"); break; }
                        PED::CLEAR_PED_TASKS(partner, false);
                        switch (ord)
                        {
                        case 0:
                            PED::TASK_ENTER_VEHICLE(partner, veh, 10000, -2, 2.0f, 1);
                            break;
                        case 1:
                            PED::TASK_COMBAT_HATED_TARGETS(partner, ENTITY::GET_ENTITY_COORDS(ped), 75.0f);
                            break;
                        case 2:
                            if (PED::IS_PED_IN_ANY_VEHICLE(partner))
                                PED::TASK_LEAVE_VEHICLE(partner, PED::GET_VEHICLE_PED_IS_USING(partner), 0);
                            break;
                        case 3:
                            PED::TASK_FOLLOW_TO_OFFSET_OF_ENTITY(partner, ped, { -1.5f, -2.0f, 0.0f }, 2.2f, -1, 1.8f, true, 0);
                            break;
                        case 4:
                            PED::TASK_STAND_STILL(partner, -1);
                            break;
                        default:
                            PED::CLEAR_PED_TASKS_IMMEDIATELY(partner);
                            break;
                        }
                        char msg[80];
                        std::snprintf(msg, sizeof(msg), "Partner order: %s", kPartnerOrderNames[std::clamp(s.partnerOrderIdx, 0, 5)]);
                        PostToast(msg);
                    }
                    else PostToast("Secondary partner not currently spawned");
                }
                break;

            case Cmd::ArmourRefillNow:
                if (ped.valid())
                {
                    int filled = 0;
                    for (int sl = 0; sl < 6; ++sl)
                    {
                        const float mx = PED::GET_PED_MAX_ARMOUR_IN_SLOT(ped, sl);
                        if (mx > 0.0f) { PED::SET_PED_ARMOUR_IN_SLOT_EX(ped, mx, sl, false); ++filled; }
                    }
                    PostToast(filled > 0 ? "Refilled all worn body armour slots" : "No worn armour plates equipped (use Defense Tier)");
                }
                break;

            case Cmd::ArmourShatterEnemies:
                if (ped.valid() && shviIsWorldPoolReady())
                {
                    const Vec3 mp = ENTITY::GET_ENTITY_COORDS(ped);
                    const ShviGuid* rawP = nullptr;
                    const int32_t np = (std::min)(g_framePools.GetPeds(rawP), 160);
                    int cnt = 0;
                    for (int32_t i = 0; i < np; ++i)
                    {
                        const Ped p{ rawP[i].lo, rawP[i].hi };
                        if (!IsSafeChaosPed(p, ped)) continue;
                        const Vec3 pp = ENTITY::GET_ENTITY_COORDS(p);
                        const float dx = pp.x - mp.x, dy = pp.y - mp.y, dz = pp.z - mp.z;
                        if (dx * dx + dy * dy + dz * dz > 6400.0f) continue;
                        for (int sl = 0; sl < 6; ++sl)
                        {
                            if (PED::GET_PED_ARMOUR_IN_SLOT(p, sl) > 0.0f)
                            {
                                PED::SET_PED_ARMOUR_IN_SLOT_EX(p, 0.0f, sl, true);
                                ++cnt;
                            }
                        }
                    }
                    char msg[72];
                    std::snprintf(msg, sizeof(msg), "Shattered %d enemy armour plates", cnt);
                    PostToast(msg);
                }
                break;

            case Cmd::SpecialAbilityFill:
                if (ped.valid())
                {
                    for (int b = 0; b < 3; ++b) PLAYER::VI_FILL_PLAYER_SPECIAL_ABILITY_PART(ped, 0, b);
                    PostToast("Special Ability filled (all 3 bars)");
                }
                break;

            case Cmd::SpecialAbilityReset:
                if (ped.valid())
                {
                    PLAYER::VI_RESET_PLAYER_SPECIAL_ABILITY(ped, 0);
                    PostToast("Special Ability reset");
                }
                break;

            case Cmd::RetrieveDroppedHat:
                if (ped.valid())
                {
                    const Entity hat = PED::_GET_PED_LAST_DROPPED_HAT(ped);
                    if (hat.valid() && ENTITY::DOES_ENTITY_EXIST(hat))
                    {
                        const Vec3 dst = ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(ped, { 0.0f, 1.0f, 0.2f });
                        ENTITY::SET_ENTITY_COORDS_NO_OFFSET(hat, dst, true, false, false);
                        PostToast("Retrieved last dropped hat");
                    }
                    else PostToast("No dropped hat found");
                }
                break;

            case Cmd::DropAmbientProp:
                if (ped.valid())
                {
                    PED::DROP_AMBIENT_PROP(ped);
                    PostToast("Dropped held ambient prop");
                }
                break;

            case Cmd::SetGpsToPreset:
            {
                Vec3 lp{};
                const char* lbl = nullptr;
                GetSelectedPresetLoc(s, lp, lbl);
                MAP::_SET_NEW_WAYPOINT(lp.x, lp.y, lp.z, 0);
                char msg[96];
                std::snprintf(msg, sizeof(msg), "GPS route set to %s", lbl ? lbl : "Location");
                PostToast(msg);
                break;
            }

            case Cmd::ClearGpsWaypoint:
                MAP::SET_WAYPOINT_OFF();
                PostToast("GPS waypoint cleared");
                break;

            case Cmd::SnapRoadsideCurb:
                if (mover.valid())
                {
                    const Vec3 cur = ENTITY::GET_ENTITY_COORDS(mover);
                    alignas(16) float out4[4] = {};
                    if (WORLD::GET_POSITION_BY_SIDE_OF_ROAD(cur, -1, out4) && std::isfinite(out4[0]))
                    {
                        const Vec3 dst{ out4[0], out4[1], out4[2] + 0.8f };
                        ENTITY::SET_ENTITY_COORDS(mover, dst);
                        if (g_applied.noclip) g_noclipPos = dst;
                        PostToast("Snapped to nearest roadside curb");
                    }
                    else PostToast("No nearby road curb found");
                }
                break;

            case Cmd::PauseMapFocusPreset:
            {
                Vec3 lp{};
                const char* lbl = nullptr;
                GetSelectedPresetLoc(s, lp, lbl);
                MAP::_SET_PAUSEMAP_COORDS_WITH_RADIUS(lp, 350.0f, false);
                char msg[96];
                std::snprintf(msg, sizeof(msg), "Pause map focused on %s", lbl ? lbl : "Location");
                PostToast(msg);
                break;
            }

            case Cmd::PauseMapResetFocus:
                MAP::_CLEAR_PAUSEMAP_COORDS();
                PostToast("Pause map focus reset");
                break;

            case Cmd::MassDisarmHostiles:
                if (ped.valid() && shviIsWorldPoolReady())
                {
                    const Vec3 mp = ENTITY::GET_ENTITY_COORDS(ped);
                    const ShviGuid* rawP = nullptr;
                    const int32_t np = (std::min)(g_framePools.GetPeds(rawP), 160);
                    int cnt = 0;
                    for (int32_t i = 0; i < np; ++i)
                    {
                        const Ped p{ rawP[i].lo, rawP[i].hi };
                        if (!IsSafeChaosPed(p, ped)) continue;
                        const Vec3 pp = ENTITY::GET_ENTITY_COORDS(p);
                        const float dx = pp.x - mp.x, dy = pp.y - mp.y, dz = pp.z - mp.z;
                        if (dx * dx + dy * dy + dz * dz > 6400.0f) continue;
                        WEAPON::SET_ALLOW_ANY_WEAPON_DROP(p, true);
                        Hash w = 0;
                        if (WEAPON::GET_CURRENT_PED_WEAPON(p, &w) && w != 0)
                            WEAPON::SET_PED_DROPS_INVENTORY_WEAPON(p, w);
                        WEAPON::MAKE_PED_DROP_WEAPON(p);
                        ++cnt;
                    }
                    char msg[72];
                    std::snprintf(msg, sizeof(msg), "Disarmed %d nearby pedestrians", cnt);
                    PostToast(msg);
                }
                break;

            case Cmd::VehInstantRescue:
                if (veh.valid())
                {
                    const Vec3 vp = ENTITY::GET_ENTITY_COORDS(veh);
                    alignas(16) float out4[4] = {};
                    if (WORLD::GET_POSITION_BY_SIDE_OF_ROAD(vp, -1, out4) && std::isfinite(out4[0]))
                    {
                        const Vec3 dst{ out4[0], out4[1], out4[2] + 1.0f };
                        ENTITY::SET_ENTITY_COORDS_NO_OFFSET(veh, dst, true, false, false);
                        if (g_applied.noclip) g_noclipPos = dst;
                    }
                    const Vec3 fwd = ENTITY::GET_ENTITY_FORWARD_VECTOR(veh);
                    const float hdg = std::atan2(-fwd.x, fwd.y);
                    ENTITY::SET_ENTITY_ROTATION(veh, { 0.0f, 0.0f, hdg }, 2, true);
                    ENTITY::SET_ENTITY_VELOCITY(veh, { 0.0f, 0.0f, 0.0f });
                    ENTITY::SET_ENTITY_ANGULAR_VELOCITY(veh, { 0.0f, 0.0f, 0.0f });
                    VEHICLE::SET_VEHICLE_FIXED(veh);
                    VEHICLE::_SET_VEHICLE_FIXED_2(veh, true);
                    for (int i = 0; i < 8; ++i) VEHICLE::SET_VEHICLE_TYRE_FIXED(veh, i);
                    VEHICLE::SET_VEHICLE_WHEELS_FIXED(veh);
                    VEHICLE::SET_VEHICLE_ENGINE_HEALTH(veh, 1.0f);
                    VEHICLE::SET_VEHICLE_BODY_HEALTH(veh, 1.0f);
                    VEHICLE::SET_VEHICLE_ENGINE_ON(veh, true, true, false);
                    PostToast("Vehicle rescued onto road and repaired");
                }
                else PostToast("Enter a vehicle first");
                break;

            case Cmd::VehUnlockCopRadio:
                if (veh.valid())
                {
                    VEHICLE::SET_VEH_HAS_NORMAL_RADIO(veh);
                    PostToast("Civilian FM radio unlocked on this vehicle");
                }
                else PostToast("Enter an emergency vehicle first");
                break;

            case Cmd::VehCargobobRopeToggle:
                if (veh.valid())
                {
                    if (!g_cargobobRopeOut)
                    {
                        VEHICLE::CREATE_PICK_UP_ROPE_FOR_CARGOBOB(veh);
                        VEHICLE::SET_PICKUP_ROPE_LENGTH_FOR_CARGOBOB(veh, 8.0f, 8.0f, true);
                        g_cargobobRopeOut = true;
                        PostToast("Cargobob winch rope deployed");
                    }
                    else
                    {
                        VEHICLE::REMOVE_PICK_UP_ROPE_FOR_CARGOBOB(veh);
                        g_cargobobRopeOut = false;
                        PostToast("Cargobob winch rope retracted");
                    }
                }
                else PostToast("Enter a Cargobob first");
                break;

            case Cmd::VehCargobobDropCargo:
                if (veh.valid())
                {
                    const Entity cargo = VEHICLE::GET_ENTITY_ATTACHED_TO_CARGOBOB(veh);
                    if (cargo.valid() && ENTITY::DOES_ENTITY_EXIST(cargo))
                    {
                        VEHICLE::DETACH_ENTITY_FROM_CARGOBOB(veh, cargo);
                        PostToast("Dropped slung Cargobob cargo");
                    }
                    else PostToast("No slung cargo detected");
                }
                break;

            case Cmd::VehTowHookNearest:
                if (veh.valid() && shviIsWorldPoolReady())
                {
                    const Vec3 vp = ENTITY::GET_ENTITY_COORDS(veh);
                    const ShviGuid* rawV = nullptr;
                    const int32_t nv = (std::min)(g_framePools.GetVehs(rawV), 128);
                    Vehicle best{};
                    float bestD2 = 400.0f;
                    for (int32_t i = 0; i < nv; ++i)
                    {
                        const Vehicle cv{ rawV[i].lo, rawV[i].hi };
                        if (!IsSafeChaosVehicle(cv, veh)) continue;
                        const Vec3 cp = ENTITY::GET_ENTITY_COORDS(cv);
                        const float dx = cp.x - vp.x, dy = cp.y - vp.y, dz = cp.z - vp.z;
                        const float d2 = dx * dx + dy * dy + dz * dz;
                        if (d2 < bestD2) { bestD2 = d2; best = cv; }
                    }
                    if (best.valid())
                    {
                        const int myClass = VEHICLE::GET_VEHICLE_CLASS(veh);
                        const int tgtClass = VEHICLE::GET_VEHICLE_CLASS(best);
                        if (tgtClass == 11)
                        {
                            VEHICLE::ATTACH_VEHICLE_TO_TRAILER(veh, best, 1.5f);
                            PostToast("Hitched nearest trailer");
                        }
                        else if (myClass == 11 || myClass == 20)
                        {
                            VEHICLE::_ATTACH_VEHICLE_TO_TOW_WINCH(veh, best);
                            PostToast("Winched nearest vehicle onto tow truck");
                        }
                        else
                        {
                            VEHICLE::ATTACH_VEHICLE_TO_TRAILER(veh, best, 1.5f);
                            PostToast("Attempted trailer hitch on nearest vehicle");
                        }
                    }
                    else PostToast("No vehicle or trailer within 20 m");
                }
                else PostToast("Enter a tow truck or cab first");
                break;

            case Cmd::VehTowReleaseAll:
                if (veh.valid())
                {
                    const Entity towed = VEHICLE::GET_ENTITY_ATTACHED_TO_TOW_TRUCK(veh);
                    if (towed.valid() && ENTITY::DOES_ENTITY_EXIST(towed))
                        VEHICLE::DETACH_VEHICLE_FROM_TOW_TRUCK(veh, towed);
                    VEHICLE::DETACH_VEHICLE_FROM_ANY_TOW_TRUCK(veh);
                    VEHICLE::DETACH_VEHICLE_FROM_TRAILER(veh);
                    PostToast("Released towed vehicle / trailer");
                }
                break;

            case Cmd::VehTriggerStunt:
                if (ped.valid() && veh.valid())
                {
                    const int idx = std::clamp(s.vehStuntIdx, 0, 5);
                    PED::TASK_VEHICLE_TEMP_ACTION(ped, veh, kVehStuntActions[idx], 1800);
                    char msg[80];
                    std::snprintf(msg, sizeof(msg), "Vehicle stunt: %s", kVehStuntNames[idx]);
                    PostToast(msg);
                }
                else PostToast("Drive a vehicle to trigger stunts");
                break;

            case Cmd::VehDetonateAimed:
                if (ped.valid())
                {
                    Entity aimed{};
                    if (!PLAYER::GET_ENTITY_PLAYER_IS_FREE_AIMING_AT(0, &aimed) || !aimed.valid())
                    {
                        ShotHit hit{};
                        if (ResolveShotPureNative(ped, veh, hit) && hit.ent.valid())
                            aimed = hit.ent;
                    }
                    if (aimed.valid() && ENTITY::DOES_ENTITY_EXIST(aimed) && ENTITY::IS_ENTITY_A_VEHICLE(aimed))
                    {
                        VEHICLE::EXPLODE_VEHICLE(aimed, true, false);
                        PostToast("Detonated aimed vehicle");
                    }
                    else PostToast("Aim at a vehicle first");
                }
                break;

            case Cmd::WorldCalmPanic:
            {
                {
                    std::lock_guard<std::mutex> sl(g_stateMutex);
                    g_state.npcRiot = false;
                    g_state.gangWars = false;
                    g_state.worldZeroG = false;
                    g_state.worldFreeze = false;
                    g_state.npcDance = false;
                    g_state.tornadoVortex = false;
                    g_state.repelField = false;
                    g_state.meteorShower = false;
                    g_state.zeusStormAura = false;
                    g_state.pedGravityOrbit = false;
                    g_state.vehicleMagnet = false;
                    g_state.drunkCity = false;
                    g_state.blanksAura = false;
                    g_state.trafficChaosMode = 0;
                    g_state.quicksandTraffic = false;
                    g_state.piedPiperCrowd = false;
                    g_state.stareDownAura = false;
                    g_state.avianMode = 0;
                    g_state.allPedsFlee = false;
                    s.npcRiot = false;
                    s.gangWars = false;
                    s.worldZeroG = false;
                    s.worldFreeze = false;
                    s.npcDance = false;
                    s.tornadoVortex = false;
                    s.repelField = false;
                    s.meteorShower = false;
                    s.zeusStormAura = false;
                    s.pedGravityOrbit = false;
                    s.vehicleMagnet = false;
                    s.drunkCity = false;
                    s.blanksAura = false;
                    s.trafficChaosMode = 0;
                    s.quicksandTraffic = false;
                    s.piedPiperCrowd = false;
                    s.stareDownAura = false;
                    s.avianMode = 0;
                    s.allPedsFlee = false;
                }
                if (g_applied.npcRiot) StopNpcRiot();
                if (g_applied.gangWars) StopGangWars();
                if (g_applied.worldZeroG) StopWorldZeroG();
                if (g_applied.worldFreeze) StopWorldFreeze();
                if (g_applied.npcDance) StopNpcDance();
                if (g_applied.blanksAura) StopBlanksAura();
                if (g_applied.drunkCity) StopDrunkCity();
                if (g_applied.pedGravityOrbit) StopPedGravityOrbit();
                if (g_applied.vehicleMagnet) StopVehicleMagnet();
                if (!g_swerveVehs.empty()) StopSwerveTraffic();
                if (g_applied.quicksandTraffic || !g_quicksandVehs.empty()) StopQuicksandTraffic();
                if (ped.valid())
                {
                    PLAYER::CLEAR_PLAYER_WANTED_LEVEL(ped);
                    WORLD::STOP_FIRE_IN_RANGE(ENTITY::GET_ENTITY_COORDS(ped), 50.0f);
                }
                PostToast("World calmed: all chaos modes stopped & wanted cleared");
                break;
            }

            case Cmd::WorldSonicGlassShatter:
                if (ped.valid() && shviIsWorldPoolReady())
                {
                    const Vec3 mp = ENTITY::GET_ENTITY_COORDS(ped);
                    const ShviGuid* rawV = nullptr;
                    const int32_t nv = (std::min)(g_framePools.GetVehs(rawV), 96);
                    int cnt = 0;
                    for (int32_t i = 0; i < nv; ++i)
                    {
                        const Vehicle cv{ rawV[i].lo, rawV[i].hi };
                        if (!cv.valid() || cv == veh || !ENTITY::DOES_ENTITY_EXIST(cv)) continue;
                        const Vec3 cp = ENTITY::GET_ENTITY_COORDS(cv);
                        const float dx = cp.x - mp.x, dy = cp.y - mp.y, dz = cp.z - mp.z;
                        if (dx * dx + dy * dy + dz * dz > 2500.0f) continue;
                        ENTITY::BREAK_ENTITY_GLASS(cv, cp, 5.0f, { 0.0f, 0.0f, 12.0f }, 0, true);
                        ++cnt;
                    }
                    char msg[72];
                    std::snprintf(msg, sizeof(msg), "Sonic glass wave hit %d vehicles", cnt);
                    PostToast(msg);
                }
                break;

            case Cmd::WorldEraseAimedObstacle:
                if (ped.valid())
                {
                    Entity aimed{};
                    if (!PLAYER::GET_ENTITY_PLAYER_IS_FREE_AIMING_AT(0, &aimed) || !aimed.valid())
                    {
                        ShotHit hit{};
                        if (ResolveShotPureNative(ped, veh, hit) && hit.ent.valid())
                            aimed = hit.ent;
                    }
                    if (aimed.valid() && ENTITY::DOES_ENTITY_EXIST(aimed) && !ENTITY::IS_ENTITY_A_PED(aimed) && !ENTITY::IS_ENTITY_A_VEHICLE(aimed))
                    {
                        const Vec3 ep = ENTITY::GET_ENTITY_COORDS(aimed);
                        const uint64_t mdl = ENTITY::GET_ENTITY_MODEL(aimed);
                        if (mdl != 0ull && std::isfinite(ep.x))
                        {
                            WORLD::CREATE_MODEL_HIDE(ep, 4.0f, mdl, true, 0);
                            if (g_hiddenObstacles.size() < 64)
                                g_hiddenObstacles.push_back({ ep, 4.0f, mdl });
                            PostToast("Erased aimed obstacle / door");
                        }
                    }
                    else PostToast("Aim at a door or world prop first");
                }
                break;

            case Cmd::WorldRestoreObstacles:
            {
                const size_t n = g_hiddenObstacles.size();
                RestoreAllHiddenObstacles();
                char msg[72];
                std::snprintf(msg, sizeof(msg), "Restored %zu erased world obstacles", n);
                PostToast(msg);
                break;
            }

            case Cmd::WorldMassHandcuff:
            case Cmd::WorldMassUncuff:
                if (ped.valid() && shviIsWorldPoolReady())
                {
                    const bool cuff = (cmd == Cmd::WorldMassHandcuff);
                    const Vec3 mp = ENTITY::GET_ENTITY_COORDS(ped);
                    const ShviGuid* rawP = nullptr;
                    const int32_t np = (std::min)(g_framePools.GetPeds(rawP), 160);
                    int cnt = 0;
                    for (int32_t i = 0; i < np; ++i)
                    {
                        const Ped p{ rawP[i].lo, rawP[i].hi };
                        if (!IsSafeChaosPed(p, ped)) continue;
                        const Vec3 pp = ENTITY::GET_ENTITY_COORDS(p);
                        const float dx = pp.x - mp.x, dy = pp.y - mp.y, dz = pp.z - mp.z;
                        if (dx * dx + dy * dy + dz * dz > 3600.0f) continue;
                        if (cuff) PED::_CUFF_PED(p);
                        else      PED::UNCUFF_PED(p);
                        ++cnt;
                    }
                    char msg[72];
                    std::snprintf(msg, sizeof(msg), "%s %d nearby pedestrians", cuff ? "Handcuffed" : "Uncuffed", cnt);
                    PostToast(msg);
                }
                break;

            case Cmd::WorldIntimidateWave:
                if (ped.valid() && shviIsWorldPoolReady())
                {
                    const Vec3 mp = ENTITY::GET_ENTITY_COORDS(ped);
                    const ShviGuid* rawP = nullptr;
                    const int32_t np = (std::min)(g_framePools.GetPeds(rawP), 160);
                    int cnt = 0;
                    for (int32_t i = 0; i < np; ++i)
                    {
                        const Ped p{ rawP[i].lo, rawP[i].hi };
                        if (!IsSafeChaosPed(p, ped)) continue;
                        const Vec3 pp = ENTITY::GET_ENTITY_COORDS(p);
                        const float dx = pp.x - mp.x, dy = pp.y - mp.y, dz = pp.z - mp.z;
                        if (dx * dx + dy * dy + dz * dz > 3600.0f) continue;
                        PED::_TASK_INTIMIDATED_2(p, ped, 8000, true);
                        ++cnt;
                    }
                    char msg[72];
                    std::snprintf(msg, sizeof(msg), "Intimidated %d nearby pedestrians", cnt);
                    PostToast(msg);
                }
                break;

            case Cmd::WorldTrafficFireDrill:
                if (ped.valid() && shviIsWorldPoolReady())
                {
                    const Vec3 mp = ENTITY::GET_ENTITY_COORDS(ped);
                    const ShviGuid* rawP = nullptr;
                    const int32_t np = (std::min)(g_framePools.GetPeds(rawP), 160);
                    int cnt = 0;
                    for (int32_t i = 0; i < np; ++i)
                    {
                        const Ped p{ rawP[i].lo, rawP[i].hi };
                        if (!IsSafeChaosPed(p, ped) || !PED::IS_PED_IN_ANY_VEHICLE(p)) continue;
                        const Vec3 pp = ENTITY::GET_ENTITY_COORDS(p);
                        const float dx = pp.x - mp.x, dy = pp.y - mp.y, dz = pp.z - mp.z;
                        if (dx * dx + dy * dy + dz * dz > 6400.0f) continue;
                        PED::TASK_LEAVE_ANY_VEHICLE(p, 0, 256);
                        ++cnt;
                    }
                    char msg[72];
                    std::snprintf(msg, sizeof(msg), "Traffic fire-drill: %d drivers bailed out", cnt);
                    PostToast(msg);
                }
                break;

            case Cmd::WorldTriggerCrowdWave:
                if (ped.valid() && shviIsWorldPoolReady())
                {
                    const int widx = std::clamp(s.crowdWaveIdx, 0, 4);
                    const Vec3 mp = ENTITY::GET_ENTITY_COORDS(ped);
                    const ShviGuid* rawP = nullptr;
                    const int32_t np = (std::min)(g_framePools.GetPeds(rawP), 160);
                    int cnt = 0;
                    for (int32_t i = 0; i < np; ++i)
                    {
                        const Ped p{ rawP[i].lo, rawP[i].hi };
                        if (!p.valid() || p == ped || !ENTITY::DOES_ENTITY_EXIST(p) || ENTITY::IS_ENTITY_DEAD(p)) continue;
                        const Vec3 pp = ENTITY::GET_ENTITY_COORDS(p);
                        const float dx = pp.x - mp.x, dy = pp.y - mp.y, dz = pp.z - mp.z;
                        if (dx * dx + dy * dy + dz * dz > 4900.0f) continue;
                        if (widx == 3)
                        {
                            if (!PED::GET_IS_ANIMAL(p)) continue;
                            PED::TASK_BARK(p, ped, true);
                        }
                        else
                        {
                            if (!IsSafeChaosPed(p, ped)) continue;
                            if (widx == 0)      PED::TASK_CLIMB(p);
                            else if (widx == 1) PED::TASK_DUCK(p, 5000);
                            else if (widx == 2) PED::TASK_EVASIVE_ANIM(p, ped, 0);
                            else                PED::TASK_WANDER_STANDARD(p, 10.0f, 10);
                        }
                        ++cnt;
                    }
                    char msg[88];
                    std::snprintf(msg, sizeof(msg), "%s triggered on %d entities", kCrowdWaveNames[widx], cnt);
                    PostToast(msg);
                }
                break;

            case Cmd::AudioScannerPlayer:
                AUDIO::PLAY_POLICE_SCANNER_PLAYER_REPORT();
                PostToast("Triggered police scanner player APB");
                break;

            case Cmd::AudioScannerVehicle:
                if (ped.valid() && veh.valid())
                {
                    const bool ok = AUDIO::PLAY_POLICE_SCANNER_VEHICLE_REPORT(ped, true);
                    PostToast(ok ? "Triggered police scanner vehicle APB" : "Police scanner busy or unavailable");
                }
                else PostToast("Enter a vehicle for a vehicle APB");
                break;

            case Cmd::AudioScannerCoord:
                if (ped.valid())
                {
                    const Vec3 p = ENTITY::GET_ENTITY_COORDS(ped);
                    if (std::isfinite(p.x))
                    {
                        const bool ok = AUDIO::PLAY_POLICE_SCANNER_COORD_REPORT(p);
                        PostToast(ok ? "Triggered police scanner coord dispatch" : "Police scanner busy or unavailable");
                    }
                }
                break;

            case Cmd::AudioScannerChirp:
                AUDIO::PLAY_SCANNER_DISPATCH_CHIRP();
                PostToast("Played dispatch radio chirp");
                break;

            case Cmd::AudioPlaySpeech:
                if (ped.valid())
                {
                    const auto& sp = kSpeechLines[std::clamp(s.speechLineIdx, 0, kSpeechLineCount - 1)];
                    AUDIO::AmbientSpeechParams ap{};
                    ap.speechNameHash = joaat(sp.name);
                    ap.priority = 2;
                    ap.field1C = 4;
                    ap.flags[0] = 2;
                    ap.flags[8] = 2;
                    ap.flags[9] = 1;
                    const bool ok = AUDIO::PLAY_PED_AMBIENT_SPEECH_NATIVE(ped, &ap);
                    char msg[80];
                    std::snprintf(msg, sizeof(msg), ok ? "Played ambient speech: %s" : "Voice bank lacks speech line: %s", sp.label);
                    PostToast(msg);
                }
                break;

            case Cmd::AudioStopSpeech:
                if (ped.valid())
                {
                    AUDIO::STOP_CURRENT_PLAYING_AMBIENT_SPEECH(ped, 0);
                    PostToast("Stopped active ambient speech");
                }
                break;

            case Cmd::HudCloseUiApps:
                HUD::_CLOSE_ALL_UIAPPS();
                PostToast("Closed all open UI / phone apps");
                break;

            case Cmd::HudClearObjective:
                HUD::_UILOG_CLEAR_CACHED_OBJECTIVE();
                PostToast("Cleared objective banner");
                break;

            case Cmd::HudReplayObjective:
                HUD::_UILOG_PRINT_CACHED_OBJECTIVE(0);
                PostToast("Replayed objective banner");
                break;

            case Cmd::HudDismissLoading:
                HUD::SHUTDOWN_LOADING_SCREEN();
                PostToast("Dismissed loading screen");
                break;

            case Cmd::ReloadPlugins:
                shviReloadPlugins();
                break;

            case Cmd::UnloadRuntime:
                shviRequestUnload();
                break;

            default:
                break;
            }
        }

        void ScriptTickOnce()
        {
            g_framePools.Reset();
            const auto tickStart = std::chrono::steady_clock::now();
            struct TickTimerGuard
            {
                std::chrono::steady_clock::time_point t0;
                ~TickTimerGuard()
                {
                    const auto dtUs = std::chrono::duration_cast<std::chrono::microseconds>(
                        std::chrono::steady_clock::now() - t0).count();
                    const float curMs = static_cast<float>(dtUs) * 0.001f;
                    const float prev  = g_lastTickMs.load(std::memory_order_relaxed);
                    g_lastTickMs.store(prev > 0.0f ? (prev * 0.85f + curMs * 0.15f) : curMs, std::memory_order_relaxed);
                }
            } tickTimer{ tickStart };

            State s{};
            static std::vector<Cmd> s_cmdsScratch;
            s_cmdsScratch.clear();
            const bool menuOpen = g_menuOpen.load(std::memory_order_acquire);
            if (g_wasMenuOpen && !menuOpen)
                g_noclipDebounce = 15;
            g_wasMenuOpen = menuOpen;
            if (g_noclipDebounce > 0) --g_noclipDebounce;

            {
                std::lock_guard<std::mutex> lock(g_stateMutex);
                s = g_state;
                s_cmdsScratch.swap(g_cmdQueue);
            }

            const bool wantLock = menuOpen && s.lockControls;
            if (wantLock)
            {
                shviDisableAllControls(80u);
                PLAYER::DISABLE_PLAYER_FIRING();
                g_controlsWereLocked = true;
            }
            else if (g_controlsWereLocked)
            {
                if (!menuOpen && s.lockControls)
                    shviDisableAllControls(100u);
                else
                    shviClearAllControlLocks();
                g_controlsWereLocked = false;
            }

            if (menuOpen && s.liveGameSprite)
            {
                const int tab = std::clamp(g_activeTabAtomic.load(std::memory_order_relaxed), 0, kTabCount - 1);
                const NodSprite& spr = kTabs[tab].icon;
                if (!g_txdRequested)
                {
                    TXD::REQUEST_STREAMED_TXD(spr.txdHash, true);
                    g_txdRequested = true;
                }
                if (TXD::HAS_STREAMED_TXD_LOADED(spr.txdHash) && TXD::IS_TEXTURE_IN_DICT(spr.txdHash, spr.spriteHash))
                {
                    const float aspect = GRAPHICS::GET_ASPECT_RATIO();
                    const float h = 0.042f;
                    const float w = (aspect > 0.1f) ? (h / aspect) : 0.024f;
                    GRAPHICS::SET_SCRIPT_GFX_DRAW_ORDER(4);
                    GRAPHICS::DRAW_SPRITE_UV(spr.txdHash, spr.spriteHash, 0.955f, 0.055f, w, h, 0.0f, 130, 100, 255, 240);
                }
            }

            if (g_presetCd > 0) --g_presetCd;
            if (g_hornBoostCd > 0) --g_hornBoostCd;
            if (g_vehRocketCd > 0) --g_vehRocketCd;

            const bool needRestore =
                (s.godMode != g_applied.godMode) || (s.damageProofs != g_applied.damageProofs) ||
                (s.infStamina != g_applied.infStamina) || (std::fabs(s.stamRechMult - g_applied.stamRechMult) > 0.05f) ||
                (s.noRagdoll != g_applied.noRagdoll) || (s.noCritHits != g_applied.noCritHits) ||
                (s.elementImmune != g_applied.elementImmune) || (s.antiGrab != g_applied.antiGrab) ||
                (s.blastImmunity != g_applied.blastImmunity) || (s.explosiveMelee != g_applied.explosiveMelee) ||
                (s.mutePainAudio != g_applied.mutePainAudio) || (s.noSeatShuffle != g_applied.noSeatShuffle) ||
                (s.playerInvis != g_applied.playerInvis) || (s.playerGhost != g_applied.playerGhost) ||
                (s.playerNoCol != g_applied.playerNoCol) || (s.everyoneIgnore != g_applied.everyoneIgnore) ||
                (s.silentSteps != g_applied.silentSteps) || (std::fabs(s.regenMult - g_applied.regenMult) > 0.05f) ||
                (std::fabs(s.playerTimeScale - g_applied.playerTimeScale) > 0.02f) ||
                (s.ragdollCtrl != g_applied.ragdollCtrl) || (s.drunkWalk != g_applied.drunkWalk) ||
                (s.injuredWalk != g_applied.injuredWalk) || (s.actionStance != g_applied.actionStance) ||
                (s.hideWeapon != g_applied.hideWeapon) ||
                (s.neverWanted != g_applied.neverWanted) || (s.maxWantedCap != g_applied.maxWantedCap) ||
                (s.policeOff != g_applied.policeOff) ||
                (s.noReports != g_applied.noReports) || (std::fabs(s.wantedDiff - g_applied.wantedDiff) > 0.01f) ||
                (s.friendlyGangs != g_applied.friendlyGangs) || (s.factionIdx != g_applied.factionIdx) ||
                (s.gangWars != g_applied.gangWars) || (s.stormtrooperAi != g_applied.stormtrooperAi) ||
                (s.freezePlayer != g_applied.freezePlayer) || (s.zeroGravity != g_applied.zeroGravity) ||
                (s.noclip != g_applied.noclip) || (s.gravityGun != g_applied.gravityGun) ||
                (s.adsBulletTime != g_applied.adsBulletTime) || g_applied.bulletActive ||
                (s.targetModeIdx != g_applied.targetModeIdx) ||
                (s.vehGod != g_applied.vehGod) || (s.vehBulletTyres != g_applied.vehBulletTyres) ||
                (s.vehNoFires != g_applied.vehNoFires) || (s.vehNoExplode != g_applied.vehNoExplode) ||
                (s.vehAutopilot != g_applied.vehAutopilot) ||
                (s.vehCruise != g_applied.vehCruise) || (s.vehSeatbelt != g_applied.vehSeatbelt) ||
                (s.vehNoGrav != g_applied.vehNoGrav) || (s.vehInvis != g_applied.vehInvis) ||
                (s.vehGhost != g_applied.vehGhost) || (s.vehBurnout != g_applied.vehBurnout) ||
                (s.vehHandbrake != g_applied.vehHandbrake) || (s.vehAntiLockon != g_applied.vehAntiLockon) ||
                (s.vehNoDegrade != g_applied.vehNoDegrade) || (s.vehKeepEngOn != g_applied.vehKeepEngOn) ||
                (s.vehSirenNoDrv != g_applied.vehSirenNoDrv) || (s.vehNoStallSnd != g_applied.vehNoStallSnd) ||
                (s.boatAnchor != g_applied.boatAnchor) || (s.vehSiren != g_applied.vehSiren) ||
                (s.vehMuteSiren != g_applied.vehMuteSiren) || (s.vehHazards != g_applied.vehHazards) ||
                (s.vehIntLight != g_applied.vehIntLight) || (s.vehLightMode != g_applied.vehLightMode) ||
                (s.boatNoSink != g_applied.boatNoSink) || (s.hoodView != g_applied.hoodView) ||
                (s.trainStops != g_applied.trainStops) || (s.trainDestruct != g_applied.trainDestruct) ||
                (s.nightVision != g_applied.nightVision) || (s.focusFx != g_applied.focusFx) ||
                (s.filterIdx != g_applied.filterIdx) || (std::fabs(s.filterStr - g_applied.filterStr) > 0.01f) ||
                (s.worldFxIdx != g_applied.worldFxIdx) || (s.camShakeIdx != g_applied.camShakeIdx) ||
                ((s.espNativeGlow || s.playerLight) != g_applied.espNativeGlow) || (s.firstPerson != g_applied.firstPerson) ||
                (s.followCamDist != g_applied.followCamDist) ||
                (s.randomCops != g_applied.randomCops) || (s.randomTrains != g_applied.randomTrains) ||
                (s.randomBoats != g_applied.randomBoats) || (s.farBlackout != g_applied.farBlackout) ||
                (s.npcRiot != g_applied.npcRiot) || (s.worldZeroG != g_applied.worldZeroG) ||
                (s.worldFreeze != g_applied.worldFreeze) || (s.npcDance != g_applied.npcDance) ||
                (s.freezeClock != g_applied.freezeClock) || (s.clockSpeedIdx != g_applied.clockSpeedIdx) ||
                (s.weatherLock != g_applied.weatherLock) || (s.calmWaterZone != g_applied.calmWaterZone) ||
                (s.mobileRadio != g_applied.mobileRadio) ||
                (s.gravityMode != g_applied.gravityMode) || (s.oceanBeaufort != g_applied.oceanBeaufort) ||
                (std::fabs(s.timeScale - g_applied.timeScale) > 0.01f) ||
                (std::fabs(s.aiMeleeMult - g_applied.aiMeleeMult) > 0.05f) ||
                (std::fabs(s.vehPowerMult - g_applied.vehPowerMult) > 0.01f) ||
                (std::fabs(s.vehTopSpeedPct - g_applied.vehTopSpeedPct) > 0.5f) ||
                (std::fabs(s.vehGrip - g_applied.vehGrip) > 0.01f) ||
                (std::fabs(s.vehDirt - g_applied.vehDirt) > 0.01f) ||
                (std::fabs(s.vehMud - g_applied.vehMud) > 0.01f) ||
                (std::fabs(s.windSpeed - g_applied.windSpeed) > 0.01f) ||
                (std::fabs(s.rainOverride - g_applied.rainOverride) > 0.01f) ||
                (std::fabs(s.roadWetness - g_applied.roadWetness) > 0.01f) ||
                (std::fabs(s.puddleLevel - g_applied.puddleLevel) > 0.01f) ||
                (std::fabs(s.seaLevel - g_applied.seaLevel) > 0.05f) ||
                (std::fabs(s.waveCalm - g_applied.waveCalm) > 0.01f) ||
                (g_applied.densityCapBoost && (std::max)({ s.vehDensity, s.parkedVehDensity, s.trafficVehDensity }) <= 1.01f) ||
                (s.pedHeightCm != g_applied.pedHeightCm) || (s.maxHealthBonus != g_applied.maxHealthBonus) ||
                (std::fabs(s.pedMoveRate - g_applied.pedMoveRate) > 0.01f) ||
                (std::fabs(s.aiDmgTakenMult - g_applied.aiDmgTakenMult) > 0.05f) ||
                (s.infTrailVision != g_applied.infTrailVision) || (std::fabs(s.pedEmissive - g_applied.pedEmissive) > 0.05f) ||
                (s.noWeaponDecals != g_applied.noWeaponDecals) || (s.disableLawResp != g_applied.disableLawResp) ||
                (s.noReload != g_applied.noReload) || (s.infAmmoAll != g_applied.infAmmoAll) ||
                (std::fabs(s.wpnDmgMult - g_applied.wpnDmgMult) > 0.05f) ||
                (std::fabs(s.accFloorMult - g_applied.accFloorMult) > 0.05f) || (s.blanksAura != g_applied.blanksAura) ||
                (std::fabs(s.vehWet - g_applied.vehWet) > 0.01f) || (std::fabs(s.vehWear - g_applied.vehWear) > 0.01f) ||
                (std::fabs(s.vehLightGlow - g_applied.vehLightGlow) > 0.1f) || (s.vehLightColor != g_applied.vehLightColor) ||
                (s.vehLowered != g_applied.vehLowered) || (s.vehWheelie != g_applied.vehWheelie) ||
                (s.vehGhostSiren != g_applied.vehGhostSiren) || (s.vehRamSmash != g_applied.vehRamSmash) ||
                (s.vehSlipstream != g_applied.vehSlipstream) || (s.vehNoBreakDoors != g_applied.vehNoBreakDoors) ||
                (std::fabs(s.boatStability - g_applied.boatStability) > 0.02f) || (s.boatLandProbeOff != g_applied.boatLandProbeOff) ||
                (s.trafficLightMode != g_applied.trafficLightMode) || (s.streetlightMode != g_applied.streetlightMode) ||
                (s.trafficChaosMode != g_applied.trafficChaosMode) || (s.vehicleMagnet != g_applied.vehicleMagnet) ||
                (s.pedGravityOrbit != g_applied.pedGravityOrbit) || (s.drunkCity != g_applied.drunkCity) ||
                (s.mutePoliceScanner != g_applied.mutePoliceScanner) || (std::fabs(s.vehRadioGain - g_applied.vehRadioGain) > 0.05f) ||
                (s.bulletproofInVeh != g_applied.bulletproofInVeh) || (s.ironJaw != g_applied.ironJaw) ||
                (s.skydiveBail != g_applied.skydiveBail) || (s.interiorSprint != g_applied.interiorSprint) ||
                (s.autoSprint != g_applied.autoSprint) || (s.silentKills != g_applied.silentKills) ||
                (s.offDutyCops != g_applied.offDutyCops) || (s.noEnemyMelee != g_applied.noEnemyMelee) ||
                (s.bowlingBall != g_applied.bowlingBall) || (s.politeCarjack != g_applied.politeCarjack) ||
                (s.oneTapHeadshots != g_applied.oneTapHeadshots) || (s.headshotLockon != g_applied.headshotLockon) ||
                (s.throughCoverLock != g_applied.throughCoverLock) || (s.vehTintColor != g_applied.vehTintColor) ||
                (s.flamingTires != g_applied.flamingTires) || (s.vehDriftMode != g_applied.vehDriftMode) ||
                (s.vehDriftGear != g_applied.vehDriftGear) || (s.vehBrakeLock != g_applied.vehBrakeLock) ||
                (s.heliFlightAssist != g_applied.heliFlightAssist) || (s.boatAnchorDrive != g_applied.boatAnchorDrive) ||
                (s.vehAntiClimb != g_applied.vehAntiClimb) || (s.ghostHighway != g_applied.ghostHighway) ||
                (s.quicksandTraffic != g_applied.quicksandTraffic) || (s.foliageClearer != g_applied.foliageClearer) ||
                (s.trafficLodBoost != g_applied.trafficLodBoost) || (s.fpsBoostPreset != g_applied.fpsBoostPreset) ||
                (s.muteNearbyPeds != g_applied.muteNearbyPeds) ||
                (s.infBreath != g_applied.infBreath) || (s.vehDanceDoors != g_applied.vehDanceDoors) ||
                (s.partnerGod != g_applied.partnerGod) || (s.partnerInfAmmo != g_applied.partnerInfAmmo) ||
                (s.partnerOverdrive != g_applied.partnerOverdrive) || (s.defenseTier != g_applied.defenseTier) ||
                (s.upperBodyOnly != g_applied.upperBodyOnly) || (s.infWaterTime != g_applied.infWaterTime) ||
                (s.noDownedWrithing != g_applied.noDownedWrithing) || (s.autoWalk != g_applied.autoWalk) ||
                (s.capsuleMode != g_applied.capsuleMode) || (s.stiffNoIk != g_applied.stiffNoIk) ||
                (s.spotlessShield != g_applied.spotlessShield) || (s.keepEngOnExitPcf != g_applied.keepEngOnExitPcf) ||
                (s.wildlifeTruce != g_applied.wildlifeTruce) || (s.agileVehBail != g_applied.agileVehBail) ||
                (s.ignoreAutoDoors != g_applied.ignoreAutoDoors) || (s.lockInteriorRoom != g_applied.lockInteriorRoom) ||
                (s.pauseMapZoomLock != g_applied.pauseMapZoomLock) || (std::fabs(s.bulletVfxScale - g_applied.bulletVfxScale) > 0.05f) ||
                (std::fabs(s.vehAirDragMult - g_applied.vehAirDragMult) > 0.05f) ||
                (s.vehElsStage != g_applied.vehElsStage) || (s.vehTaxiSign != g_applied.vehTaxiSign) ||
                (s.vehForceHd != g_applied.vehForceHd) || (s.vehUntargetable != g_applied.vehUntargetable) ||
                (s.boatForceAnchor != g_applied.boatForceAnchor) || (s.hardCamDist != g_applied.hardCamDist) ||
                (s.navmeshBubble != g_applied.navmeshBubble) || (s.policeSanctuary != g_applied.policeSanctuary) ||
                (s.publicEnemyNo1 != g_applied.publicEnemyNo1) || (s.buoyantRagdolls != g_applied.buoyantRagdolls) ||
                (s.noPedCarDodge != g_applied.noPedCarDodge) || (s.bgAggroDecoy != g_applied.bgAggroDecoy) ||
                (s.muteScriptSpeech != g_applied.muteScriptSpeech) || (s.persistCarConv != g_applied.persistCarConv) ||
                (s.vehHornEnabled != g_applied.vehHornEnabled) || (s.minimapZoomOver != g_applied.minimapZoomOver) ||
                (s.hideAltimeter != g_applied.hideAltimeter) || (s.hideInfoCards != g_applied.hideInfoCards) ||
                (s.movieSubtitles != g_applied.movieSubtitles);

            if (!menuOpen && s_cmdsScratch.empty() && !HasAnyActiveLoop(s) && !needRestore)
                return;

            const bool loading = WORLD::GET_IS_LOADING_SCREEN_ACTIVE();
            const Ped ped = PLAYER::GET_PLAYER_PED(0);
            const Vehicle veh = (ped.valid() && PED::IS_PED_IN_ANY_VEHICLE(ped)) ? PED::GET_VEHICLE_PED_IS_USING(ped) : Vehicle{};
            const bool w12NewPed = (ped.valid() && ped != g_applied.lastPed);
            const bool w12NewVeh = (veh.valid() && veh != g_applied.lastVeh);
            if (w12NewVeh && g_applied.lastVeh.valid())
                RestoreOrphanVehicle(g_applied.lastVeh);
            if (!veh.valid())
                g_lastHotwireVeh = Vehicle{};

            if (g_hdAreaTicks > 0)
            {
                if (--g_hdAreaTicks == 0)
                    WORLD::CLEAR_HD_AREA();
            }
            if (g_pendingGroundWarp && !loading && ped.valid())
            {
                const Entity mover = veh.valid() ? Entity{ veh.lo, veh.hi } : Entity{ ped.lo, ped.hi };
                WORLD::REQUEST_COLLISION_AT_COORD({ g_pendingWarpXy.x, g_pendingWarpXy.y, 120.0f });
                float gz = 0.0f;
                const int st = WORLD::GET_GROUND_Z_FOR_3D_COORD({ g_pendingWarpXy.x, g_pendingWarpXy.y, 900.0f }, 1, &gz);
                if (st == 2 && std::isfinite(gz) && gz > -200.0f && gz < 2000.0f)
                {
                    const Vec3 dst{ g_pendingWarpXy.x, g_pendingWarpXy.y, gz + (veh.valid() ? 1.1f : 0.9f) };
                    ENTITY::SET_ENTITY_COORDS_NO_OFFSET(mover, dst, true, false, false);
                    ENTITY::SET_ENTITY_VELOCITY(mover, { 0.0f, 0.0f, 0.0f });
                    if (veh.valid()) VEHICLE::SET_VEHICLE_ON_GROUND_PROPERLY(veh);
                    if (g_applied.noclip) g_noclipPos = dst;
                    g_pendingGroundWarp = false;
                }
                else if (--g_pendingWarpTicks <= 0)
                {
                    g_pendingGroundWarp = false;
                }
            }

            if ((menuOpen || s.showMiniHud || s.showTopCompass || s.showTacticalRadar || s.showAimInspector) && ped.valid() && !loading)
            {
                const int activeTab = g_activeTabAtomic.load(std::memory_order_relaxed);
                if (menuOpen && activeTab == 12) EnsureStationsScanned();
                const bool refreshSlow = ((g_teleTick++ & 7u) == 0u) || !g_teleSlow.valid;
                Telemetry t = g_teleSlow;
                t.pos         = ENTITY::GET_ENTITY_COORDS(ped);
                t.heading     = ENTITY::GET_ENTITY_HEADING(ped) * 57.2957795f;
                t.speed       = ENTITY::GET_ENTITY_SPEED(veh.valid() ? veh : ped);
                t.hp          = ENTITY::GET_ENTITY_HEALTH(ped);
                t.maxHp       = ENTITY::GET_ENTITY_MAX_HEALTH(ped);
                t.armour      = PED::GET_PED_ARMOUR(ped);
                t.stamina     = PED::GET_PED_STAMINA(ped);
                t.maxStamina  = PED::GET_PED_MAX_STAMINA(ped);
                const float ft = WORLD::GET_FRAME_TIME();
                t.fps         = (ft > 0.0005f && ft < 1.0f) ? (1.0f / ft) : 0.0f;
                t.inVeh       = veh.valid();
                if (refreshSlow)
                {
                    const int invId = INVENTORY::GET_INVENTORY_ID_FROM_PED(ped);
                    if (INVENTORY::IS_INVENTORY_ID_VALID(invId))
                        t.pocketCash = INVENTORY::GET_ITEM_COUNT_WITH_ITEMID(invId, 0x7C407083u, false);
                    t.wanted      = PLAYER::GET_PLAYER_WANTED_LEVEL(ped);
                    t.wantedScore = PLAYER::GET_WANTED_SCORE(ped);
                    t.witnesses   = PLAYER::ARE_WITNESSES_ACTIVE(ped);
                    t.lastSeenLaw = PLAYER::GET_TIME_SINCE_LAST_SEEN_BY_LAW(ped, 0, 0);
                    t.gpsFound    = MAP::GET_GPS_BLIP_ROUTE_FOUND();
                    t.gpsLen      = t.gpsFound ? MAP::GET_GPS_BLIP_ROUTE_LENGTH() : 0;
                    t.hour        = CLOCK::GET_CLOCK_HOURS();
                    t.minute      = CLOCK::GET_CLOCK_MINUTES();
                    if (t.inVeh)
                    {
                        t.vehEngHp   = VEHICLE::GET_VEHICLE_ENGINE_HEALTH(veh);
                        t.vehBodyHp  = VEHICLE::GET_VEHICLE_BODY_HEALTH(veh);
                        t.vehEngOn   = VEHICLE::GET_IS_VEHICLE_ENGINE_RUNNING(veh);
                        t.vehPass    = VEHICLE::GET_VEHICLE_NUMBER_OF_PASSENGERS(veh);
                        t.vehMaxPass = VEHICLE::GET_VEHICLE_MAX_NUMBER_OF_PASSENGERS(veh);
                    }
                    if (menuOpen && activeTab == 12)
                    {
                        t.radioActive  = AUDIO::IS_RADIO_ACTIVE(false);
                        t.radioStation = AUDIO::GET_PLAYER_RADIO_STATION();
                        if (t.radioStation)
                        {
                            t.radioTrack    = AUDIO::GET_RADIO_TRACK_LABEL_HASH(t.radioStation);
                            t.radioElapsed  = AUDIO::GET_TRACK_ELAPSED(t.radioStation);
                            t.radioDuration = AUDIO::GET_TRACK_DURATION(t.radioStation);
                        }
                        else
                        {
                            t.radioTrack    = 0;
                            t.radioElapsed  = 0.0f;
                            t.radioDuration = 0.0f;
                        }
                        t.musicPlaying = AUDIO::AUDIO_IS_MUSIC_PLAYING();
                    }
                    if (menuOpen && activeTab == 13)
                    {
                        t.streamReqs = STREAMING::GET_NUMBER_OF_STREAMING_REQUESTS();
                        t.poolPeds   = static_cast<int>(shviGetPoolLiveCount(3u));
                        t.poolVehs   = static_cast<int>(shviGetPoolLiveCount(2u));
                        t.poolObjs   = static_cast<int>(shviGetPoolLiveCount(4u));
                    }
                    t.useMetric   = HUD::SHOULD_USE_METRIC_MEASUREMENTS();
                    t.use24h      = HUD::SHOULD_USE_24_HOUR_CLOCK();
                    t.windSpeed   = WEATHER::GET_WIND_SPEED();
                    t.rainLevel   = WEATHER::GET_RAIN_LEVEL();
                    t.cityDensity = WORLD::GET_CITY_DENSITY();
                    t.onRoad      = WORLD::IS_POINT_ON_ROAD(t.pos);
                    t.interiorId  = INTERIOR::GET_INTERIOR_FROM_ENTITY(ped);
                    t.roomKey     = t.interiorId != 0 ? INTERIOR::GET_ROOM_KEY_FROM_ENTITY(ped) : 0u;
                }
                t.aimValid = false;
                if (s.showAimInspector)
                {
                    Entity aimed{};
                    if (PLAYER::GET_ENTITY_PLAYER_IS_FREE_AIMING_AT(0, &aimed) && aimed.valid() && ENTITY::DOES_ENTITY_EXIST(aimed))
                    {
                        t.aimValid = true;
                        t.aimModel = ENTITY::GET_ENTITY_MODEL(aimed);
                        t.aimType  = ENTITY::IS_ENTITY_A_PED(aimed) ? 1 : (ENTITY::IS_ENTITY_A_VEHICLE(aimed) ? 2 : 3);
                        t.aimHp    = ENTITY::GET_ENTITY_HEALTH(aimed);
                        t.aimMaxHp = ENTITY::GET_ENTITY_MAX_HEALTH(aimed);
                        t.aimSpeed = ENTITY::GET_ENTITY_SPEED(aimed);
                        const Vec3 ap = ENTITY::GET_ENTITY_COORDS(aimed);
                        const float dx = ap.x - t.pos.x, dy = ap.y - t.pos.y, dz = ap.z - t.pos.z;
                        t.aimDist = std::sqrt(dx * dx + dy * dy + dz * dz);
                    }
                }
                t.valid    = true;
                g_teleSlow = t;
                std::lock_guard<std::mutex> lock(g_stateMutex);
                g_tele = t;
            }

            for (Cmd c : s_cmdsScratch)
                ExecuteOneShot(c, s, ped, veh);

            TickAnimAndFaceStreams(ped, veh);
            TickPhotoSnapshot();

            if (ped.valid())
            {
                const bool newPed = (ped != g_applied.lastPed);
                if (s.godMode || g_applied.godMode)
                {
                    ENTITY::SET_ENTITY_INVINCIBLE(ped, s.godMode);
                    PLAYER::SET_PLAYER_INVINCIBLE(ped, s.godMode);
                    ENTITY::SET_ENTITY_CAN_BE_DAMAGED(ped, !s.godMode);
                    g_applied.godMode = s.godMode;
                }
                if (s.autoHeal && !s.godMode && !ENTITY::IS_ENTITY_DEAD(ped))
                {
                    if (++g_autoHealTicks >= 24)
                    {
                        g_autoHealTicks = 0;
                        const int maxHp = ENTITY::GET_ENTITY_MAX_HEALTH(ped);
                        if (maxHp > 0 && ENTITY::GET_ENTITY_HEALTH(ped) < maxHp)
                            ENTITY::SET_ENTITY_HEALTH(ped, maxHp);
                    }
                }
                if (s.damageProofs != g_applied.damageProofs || (s.damageProofs && newPed))
                {
                    ENTITY::SET_ENTITY_PROOFS(ped, s.damageProofs ? 0xFF : 0, false);
                    g_applied.damageProofs = s.damageProofs;
                }
                if (s.infStamina != g_applied.infStamina || (s.infStamina && newPed))
                {
                    PED::SET_PED_CONFIG_FLAG(ped, 540, s.infStamina);
                    PED::SET_STAMINA_DEPLETION_MULTIPLIER(ped, s.infStamina ? 0.0f : 1.0f);
                    g_applied.infStamina = s.infStamina;
                }
                if (std::fabs(s.stamRechMult - g_applied.stamRechMult) > 0.05f || (std::fabs(s.stamRechMult - 1.0f) > 0.05f && newPed))
                {
                    PED::SET_STAMINA_RECHARGE_MULTIPLIER(ped, s.stamRechMult);
                    g_applied.stamRechMult = s.stamRechMult;
                }
                if (s.infStamina)
                    PED::SET_PED_STAMINA_FULL_FRACTION(ped, 1.0f);
                if (s.infBreath)
                {
                    PED::SET_PED_MAX_TIME_UNDERWATER(ped, 99999.0f);
                    PLAYER::SET_PLAYER_UNDERWATER_BREATH_PERCENT(0, 100.0f);
                    g_applied.infBreath = true;
                }
                else if (g_applied.infBreath)
                {
                    PED::SET_PED_MAX_TIME_UNDERWATER(ped, -1.0f);
                    g_applied.infBreath = false;
                }
                if (s.noSeatShuffle != g_applied.noSeatShuffle || (s.noSeatShuffle && newPed))
                {
                    PED::SET_PED_CONFIG_FLAG(ped, 51, s.noSeatShuffle);
                    g_applied.noSeatShuffle = s.noSeatShuffle;
                }
                if (s.blockPhone)
                {
                    PAD::DISABLE_CONTROL_ACTION(0, 0x4CF871D0u);
                    PAD::DISABLE_CONTROL_ACTION(0, 0x59E9DC49u);
                    PAD::DISABLE_CONTROL_ACTION(0, 0x360F061Bu);
                }
                if (std::fabs(s.playerTimeScale - g_applied.playerTimeScale) > 0.02f)
                {
                    if (std::fabs(s.playerTimeScale - 1.0f) <= 0.02f) PLAYER::RESET_PLAYER_TIME_SCALE_OVERRIDE(0);
                    else PLAYER::SET_PLAYER_TIME_SCALE_OVERRIDE(0, s.playerTimeScale);
                    g_applied.playerTimeScale = s.playerTimeScale;
                }
                if (s.factionIdx != g_applied.factionIdx || (s.factionIdx != 0 && newPed))
                {
                    const int fIdx = std::clamp(s.factionIdx, 0, kFactionCount - 1);
                    PED::SET_PED_RELATIONSHIP_GROUP_HASH(ped, kFactions[fIdx].hash);
                    g_applied.factionIdx = fIdx;
                }
                if (s.antiArrest && PLAYER::IS_PLAYER_BEING_ARRESTED(ped, false))
                    PLAYER::RESET_PLAYER_ARREST_STATE(ped);
                if (s.targetModeIdx != g_applied.targetModeIdx)
                {
                    if (s.targetModeIdx > 0) PLAYER::SET_PLAYER_TARGETING_MODE(s.targetModeIdx - 1, false);
                    g_applied.targetModeIdx = s.targetModeIdx;
                }

                if (s.noRagdoll != g_applied.noRagdoll || (s.noRagdoll && newPed))
                {
                    PED::SET_PED_CAN_RAGDOLL(ped, !s.noRagdoll);
                    if (s.noRagdoll) PED::SET_PED_RAGDOLL_BLOCKING_FLAGS(ped, 0x1FF7FFu);
                    else             PED::CLEAR_PED_RAGDOLL_BLOCKING_FLAGS(ped, 0x1FF7FFu);
                    g_applied.noRagdoll = s.noRagdoll;
                }
                if (s.noCritHits != g_applied.noCritHits || (s.noCritHits && newPed))
                {
                    PED::SET_PED_CONFIG_FLAG(ped, 209, s.noCritHits);
                    PED::_SET_PED_HEADSHOT_DAMAGE_MULTIPLIER(ped, s.noCritHits ? 0.0f : 1.0f);
                    g_applied.noCritHits = s.noCritHits;
                }
                if (s.elementImmune != g_applied.elementImmune || (s.elementImmune && newPed))
                {
                    PED::SET_PED_CONFIG_FLAG(ped, 211, !s.elementImmune);
                    PED::SET_PED_CONFIG_FLAG(ped, 213, !s.elementImmune);
                    PED::SET_PED_CONFIG_FLAG(ped, 206, s.elementImmune);
                    g_applied.elementImmune = s.elementImmune;
                    RecomputePlayerDefenseTable(s, ped);
                }
                if (s.elementImmune && ENTITY::IS_ENTITY_ON_FIRE(ped))
                    ENTITY::STOP_ENTITY_FIRE(ped);
                if (s.antiGrab != g_applied.antiGrab || (s.antiGrab && newPed))
                {
                    PED::SET_PED_CONFIG_FLAG(ped, 105, s.antiGrab);
                    PED::SET_PED_CONFIG_FLAG(ped, 3, s.antiGrab);
                    PED::SET_PED_CONFIG_FLAG(ped, 242, s.antiGrab);
                    g_applied.antiGrab = s.antiGrab;
                }
                const bool wantBlastProt = s.blastImmunity || s.explosiveMelee;
                const bool hadBlastProt  = g_applied.blastImmunity || g_applied.explosiveMelee;
                if (wantBlastProt != hadBlastProt || (wantBlastProt && newPed))
                {
                    PED::SET_PED_CONFIG_FLAG(ped, 59, wantBlastProt);
                    RecomputePlayerDefenseTable(s, ped);
                }
                g_applied.blastImmunity  = s.blastImmunity;
                g_applied.explosiveMelee = s.explosiveMelee;
                if (s.playerInvis != g_applied.playerInvis || (s.playerInvis && newPed))
                {
                    ENTITY::SET_ENTITY_VISIBLE(ped, !s.playerInvis);
                    g_applied.playerInvis = s.playerInvis;
                }
                if (s.playerGhost != g_applied.playerGhost || (s.playerGhost && newPed))
                {
                    if (s.playerGhost) ENTITY::SET_ENTITY_ALPHA(ped, 110, false);
                    else               ENTITY::RESET_ENTITY_ALPHA(ped);
                    g_applied.playerGhost = s.playerGhost;
                }
                if (s.playerNoCol != g_applied.playerNoCol || (s.playerNoCol && newPed))
                {
                    ENTITY::SET_ENTITY_COMPLETELY_DISABLE_COLLISION(ped, !s.playerNoCol, true);
                    g_applied.playerNoCol = s.playerNoCol;
                }
                if (s.everyoneIgnore != g_applied.everyoneIgnore || (s.everyoneIgnore && newPed))
                {
                    PLAYER::SET_EVERYONE_IGNORE_PLAYER(ped, s.everyoneIgnore);
                    g_applied.everyoneIgnore = s.everyoneIgnore;
                }
                if (s.silentSteps != g_applied.silentSteps || (s.silentSteps && newPed))
                {
                    PED::SET_PED_CONFIG_FLAG(ped, 61, !s.silentSteps);
                    g_applied.silentSteps = s.silentSteps;
                }
                if (std::fabs(s.regenMult - g_applied.regenMult) > 0.05f || (std::fabs(s.regenMult - 1.0f) > 0.05f && newPed))
                {
                    PLAYER::SET_PLAYER_HEALTH_RECHARGE_MULTIPLIER(0, s.regenMult);
                    g_applied.regenMult = s.regenMult;
                }
                if (s.ragdollCtrl && !veh.valid() && !menuOpen && PED::IS_PED_RAGDOLL(ped))
                {
                    const float mx = PAD::GET_CONTROL_UNBOUND_NORMAL(0, 0x4D8FB4C1u);
                    const float my = -PAD::GET_CONTROL_UNBOUND_NORMAL(0, 0xFDA83190u);
                    if (std::fabs(mx) > 0.2f || std::fabs(my) > 0.2f)
                    {
                        const Vec3 rot = CAMERA::GET_GAMEPLAY_CAM_ROT(2);
                        const float cy = std::cos(rot.z), sy = std::sin(rot.z);
                        const Vec3 dir{ (-sy * my + cy * mx), (cy * my + sy * mx), 0.0f };
                        ENTITY::APPLY_FORCE_TO_ENTITY(ped, 1, { dir.x * 16.0f, dir.y * 16.0f, 1.8f }, { 0.0f, 0.0f, 0.0f }, 0, false, false, true, true, true);
                    }
                    g_applied.ragdollCtrl = true;
                }
                else
                {
                    g_applied.ragdollCtrl = s.ragdollCtrl;
                }
                if (s.drunkWalk != g_applied.drunkWalk || (s.drunkWalk && newPed))
                {
                    PED::SET_PED_DRUNKNESS(ped, s.drunkWalk ? 1 : 0, s.drunkWalk ? 1.0f : 0.0f);
                    g_applied.drunkWalk = s.drunkWalk;
                }
                if (s.injuredWalk != g_applied.injuredWalk || (s.injuredWalk && newPed))
                {
                    PED::FAKE_SET_PED_LOCO_INJURED(ped, s.injuredWalk, s.injuredWalk ? 1.0f : 0.0f);
                    g_applied.injuredWalk = s.injuredWalk;
                }
                if (s.actionStance != g_applied.actionStance || (s.actionStance && newPed))
                {
                    PED::SET_PED_USING_ACTION_MODE(ped, s.actionStance, -1);
                    g_applied.actionStance = s.actionStance;
                }
                if (s.hideWeapon != g_applied.hideWeapon || (s.hideWeapon && (newPed || (g_w10Tick & 7u) == 0u)))
                {
                    WEAPON::SET_PED_CURRENT_WEAPON_VISIBLE(ped, !s.hideWeapon);
                    g_applied.hideWeapon = s.hideWeapon;
                }
                if (std::fabs(s.wantedDiff - g_applied.wantedDiff) > 0.01f)
                {
                    if (s.wantedDiff < 0.0f) PLAYER::RESET_WANTED_LEVEL_DIFFICULTY(ped);
                    else                     PLAYER::SET_WANTED_LEVEL_DIFFICULTY(ped, s.wantedDiff);
                    g_applied.wantedDiff = s.wantedDiff;
                }
                if (s.superJumpMult > 1.01f && !veh.valid() && !s.noclip)
                {
                    Vec3 v = ENTITY::GET_ENTITY_SPEED_VECTOR(ped, false);
                    if (v.z > 1.8f && !g_jumpBoosted)
                    {
                        v.z = std::sqrt(2.0f * 9.81f * 1.35f * s.superJumpMult);
                        ENTITY::SET_ENTITY_VELOCITY(ped, v);
                        g_jumpBoosted = true;
                    }
                    else if (v.z <= 0.4f && v.z >= -0.4f)
                    {
                        g_jumpBoosted = false;
                    }
                    else if (v.z < -12.0f)
                    {
                        v.z = -12.0f;
                        ENTITY::SET_ENTITY_VELOCITY(ped, v);
                    }
                }
                else
                {
                    g_jumpBoosted = false;
                }
                if (s.superPunch && !veh.valid())
                {
                    if (g_punchCd > 0) --g_punchCd;
                    else if (PED::IS_PED_PERFORMING_MELEE_ACTION(ped))
                    {
                        const Ped tgt = PED::GET_MELEE_TARGET_FOR_PED(ped);
                        if (tgt.valid() && tgt != ped)
                        {
                            const Vec3 mp = ENTITY::GET_ENTITY_COORDS(ped);
                            const Vec3 tp = ENTITY::GET_ENTITY_COORDS(tgt);
                            float dx = tp.x - mp.x, dy = tp.y - mp.y;
                            const float len = std::sqrt(dx * dx + dy * dy);
                            if (len > 0.05f && len < 4.5f)
                            {
                                dx /= len; dy /= len;
                                WakePedRagdollForVelocity(tgt, 5.0f);
                                ENTITY::APPLY_FORCE_TO_ENTITY(tgt, 3, { dx * 28.0f, dy * 28.0f, 12.0f }, { 0.0f, 0.0f, 0.0f }, 0, false, false, true, false, false);
                                g_punchCd = 16;
                            }
                        }
                    }
                }
                if (s.noclip)
                {
                    const Entity mover = veh.valid() ? veh : ped;
                    if (!g_applied.noclip || mover != g_noclipMover)
                    {
                        if (g_noclipMover.valid() && g_noclipMover != mover && ENTITY::DOES_ENTITY_EXIST(g_noclipMover))
                        {
                            ENTITY::FREEZE_ENTITY_POSITION(g_noclipMover, false);
                            ENTITY::SET_ENTITY_HAS_GRAVITY(g_noclipMover, true);
                        }
                        g_noclipPos   = ENTITY::GET_ENTITY_COORDS(mover);
                        g_noclipMover = mover;
                        ENTITY::FREEZE_ENTITY_POSITION(mover, true);
                        ENTITY::SET_ENTITY_HAS_GRAVITY(mover, false);
                        ENTITY::SET_ENTITY_VELOCITY(mover, { 0.0f, 0.0f, 0.0f });
                        g_applied.noclip = true;
                    }

                    PAD::DISABLE_CONTROL_ACTION(0, 0x9959A6F0u);
                    PAD::DISABLE_CONTROL_ACTION(0, 0xCEE12B50u);
                    PAD::DISABLE_CONTROL_ACTION(0, 0xD9D0E1C0u);
                    PAD::DISABLE_CONTROL_ACTION(0, 0xDB096B85u);
                    PAD::DISABLE_CONTROL_ACTION(0, 0x07CE1E61u);
                    PAD::DISABLE_CONTROL_ACTION(0, 0xF84FA74Fu);
                    PAD::DISABLE_CONTROL_ACTION(0, 0xE30CD707u);
                    PAD::DISABLE_CONTROL_ACTION(0, 0xD1887B3Fu);
                    PLAYER::DISABLE_PLAYER_FIRING();

                    bool moved = false;
                    if (!menuOpen && g_noclipDebounce == 0)
                    {
                        const Vec3 rot = CAMERA::GET_GAMEPLAY_CAM_ROT(2);
                        const float cp = std::cos(rot.x), sp = std::sin(rot.x);
                        const float cy = std::cos(rot.z), sy = std::sin(rot.z);
                        const Vec3 fwd{ -sy * cp, cy * cp, sp };
                        const Vec3 right{ cy, sy, 0.0f };

                        float moveX = PAD::GET_CONTROL_UNBOUND_NORMAL(0, 0x4D8FB4C1u);
                        float moveY = -PAD::GET_CONTROL_UNBOUND_NORMAL(0, 0xFDA83190u);
                        if (veh.valid())
                        {
                            const float vx = PAD::GET_CONTROL_UNBOUND_NORMAL(0, 0xF1E2852Cu);
                            const float vy = -PAD::GET_CONTROL_UNBOUND_NORMAL(0, 0x8A81C00Cu);
                            if (std::fabs(vx) > std::fabs(moveX)) moveX = vx;
                            if (std::fabs(vy) > std::fabs(moveY)) moveY = vy;
                        }
                        if (std::fabs(moveX) < 0.15f) moveX = 0.0f;
                        if (std::fabs(moveY) < 0.15f) moveY = 0.0f;

                        const float upRaw = (std::max)(
                            PAD::GET_CONTROL_UNBOUND_NORMAL(0, 0xD9D0E1C0u),
                            PAD::GET_CONTROL_UNBOUND_NORMAL(0, 0x6FED71BCu));
                        const float dnRaw = (std::max)(
                            PAD::GET_CONTROL_UNBOUND_NORMAL(0, 0xDB096B85u),
                            PAD::GET_CONTROL_UNBOUND_NORMAL(0, 0x51104035u));
                        const float moveZ = (upRaw > 0.25f ? upRaw : 0.0f) - (dnRaw > 0.25f ? dnRaw : 0.0f);
                        const bool  mFast = PAD::GET_CONTROL_UNBOUND_NORMAL(0, 0x8FFC75D6u) > 0.35f;

                        if (moveX != 0.0f || moveY != 0.0f || moveZ != 0.0f)
                        {
                            const float dt  = std::clamp(WORLD::GET_FRAME_TIME(), 0.001f, 0.05f);
                            const float spd = s.noclipSpeed * (mFast ? 3.0f : 1.0f) * dt;
                            g_noclipPos.x = std::clamp(g_noclipPos.x + (fwd.x * moveY + right.x * moveX) * spd, -30000.0f, 30000.0f);
                            g_noclipPos.y = std::clamp(g_noclipPos.y + (fwd.y * moveY + right.y * moveX) * spd, -30000.0f, 30000.0f);
                            g_noclipPos.z = std::clamp(g_noclipPos.z + (fwd.z * moveY + moveZ * 0.85f) * spd, -500.0f, 30000.0f);
                            moved = true;
                        }
                    }

                    if (!std::isfinite(g_noclipPos.x) || !std::isfinite(g_noclipPos.y) || !std::isfinite(g_noclipPos.z))
                        g_noclipPos = ENTITY::GET_ENTITY_COORDS(mover);

                    if (!moved)
                    {
                        const Vec3 cur = ENTITY::GET_ENTITY_COORDS(mover);
                        const float dx = cur.x - g_noclipPos.x, dy = cur.y - g_noclipPos.y, dz = cur.z - g_noclipPos.z;
                        if (dx * dx + dy * dy + dz * dz > 0.0016f)
                            moved = true;
                    }
                    if (moved)
                    {
                        ENTITY::SET_ENTITY_COORDS_NO_OFFSET(mover, g_noclipPos, true, false, false);
                        ENTITY::SET_ENTITY_VELOCITY(mover, { 0.0f, 0.0f, 0.0f });
                        STREAMING::SET_FOCUS_POS_AND_VEL(g_noclipPos, { 0.0f, 0.0f, 0.0f });
                    }
                }
                else if (g_applied.noclip)
                {
                    if (g_noclipMover.valid() && ENTITY::DOES_ENTITY_EXIST(g_noclipMover))
                    {
                        const bool isVehMover = ENTITY::IS_ENTITY_A_VEHICLE(g_noclipMover);
                        if (s.smartNoclipSnap)
                        {
                            const Vec3 cur = ENTITY::GET_ENTITY_COORDS(g_noclipMover);
                            WORLD::REQUEST_COLLISION_AT_COORD(cur);
                            float gz = cur.z;
                            float wz = -9999.0f;
                            const bool hasW = QueryWaterSurface(cur, wz);
                            const int st = WORLD::GET_GROUND_Z_FOR_3D_COORD({ cur.x, cur.y, cur.z + 2.0f }, 1, &gz);
                            if (st == 2 && std::isfinite(gz) && gz > -150.0f && gz <= cur.z + 2.5f)
                            {
                                const float snapZ = (hasW && wz > gz) ? (wz + 1.0f) : (gz + 1.0f);
                                ENTITY::SET_ENTITY_COORDS_NO_OFFSET(g_noclipMover, { cur.x, cur.y, snapZ }, true, false, false);
                            }
                        }
                        ENTITY::FREEZE_ENTITY_POSITION(g_noclipMover, s.freezePlayer);
                        ENTITY::SET_ENTITY_HAS_GRAVITY(g_noclipMover, isVehMover ? !s.vehNoGrav : !s.zeroGravity);
                    }
                    STREAMING::CLEAR_FOCUS();
                    g_noclipMover = Entity{};
                    g_applied.noclip = false;
                }
                if (s.mutePainAudio != g_applied.mutePainAudio || (s.mutePainAudio && ped != g_applied.lastPed))
                {
                    PED::DISABLE_PED_PAIN_AUDIO(ped, s.mutePainAudio);
                    g_applied.mutePainAudio = s.mutePainAudio;
                }
                if (s.freezePlayer)
                {
                    const Entity target = veh.valid() ? veh : ped;
                    if (!g_applied.freezePlayer || target != g_freezeMover)
                    {
                        if (g_freezeMover.valid() && g_freezeMover != target && ENTITY::DOES_ENTITY_EXIST(g_freezeMover))
                            ENTITY::FREEZE_ENTITY_POSITION(g_freezeMover, false);
                        ENTITY::FREEZE_ENTITY_POSITION(target, true);
                        ENTITY::SET_ENTITY_VELOCITY(target, { 0.0f, 0.0f, 0.0f });
                        g_freezeMover = target;
                        g_applied.freezePlayer = true;
                    }
                }
                else if (g_applied.freezePlayer)
                {
                    if (g_freezeMover.valid() && ENTITY::DOES_ENTITY_EXIST(g_freezeMover) && !(s.noclip && g_freezeMover == g_noclipMover))
                        ENTITY::FREEZE_ENTITY_POSITION(g_freezeMover, false);
                    g_freezeMover = Entity{};
                    g_applied.freezePlayer = false;
                }
                if (s.zeroGravity != g_applied.zeroGravity || (s.zeroGravity && (newPed || (g_w10Tick & 15u) == 0u)))
                {
                    if (!(s.noclip && g_noclipMover == ped && !s.zeroGravity))
                        ENTITY::SET_ENTITY_HAS_GRAVITY(ped, !s.zeroGravity);
                    g_applied.zeroGravity = s.zeroGravity;
                }
                TickSuperRun(s, menuOpen, ped, veh);
                TickMeleeAutoBlock(s.meleeAutoBlock, menuOpen, ped, veh);
                if (s.walkOnWater && !veh.valid())
                {
                    const Vec3 p = ENTITY::GET_ENTITY_COORDS(ped);
                    float wz = 0.0f;
                    if (QueryWaterSurface(p, wz) && p.z < wz + 1.05f)
                    {
                        Vec3 v = ENTITY::GET_ENTITY_SPEED_VECTOR(ped, false);
                        if (v.z < 0.0f) { v.z = 0.0f; ENTITY::SET_ENTITY_VELOCITY(ped, v); }
                        if (p.z < wz + 0.92f)
                            ENTITY::SET_ENTITY_COORDS_NO_OFFSET(ped, { p.x, p.y, wz + 0.98f }, true, false, false);
                    }
                }
                if (std::fabs(s.swimBoost - 1.0f) > 0.01f && !veh.valid() &&
                    (PED::IS_PED_SWIMMING(ped) || PED::IS_PED_SWIMMING_UNDER_WATER(ped)))
                {
                    Vec3 v = ENTITY::GET_ENTITY_SPEED_VECTOR(ped, false);
                    const float horiz = std::sqrt(v.x * v.x + v.y * v.y);
                    const float targetCap = 3.6f * s.swimBoost;
                    if (horiz > 0.35f && horiz < targetCap)
                    {
                        const float k = (std::min)(s.swimBoost, targetCap / horiz);
                        v.x *= k;
                        v.y *= k;
                        ENTITY::SET_ENTITY_VELOCITY(ped, v);
                    }
                }
                if (s.vehSeatbelt != g_applied.vehSeatbelt || (s.vehSeatbelt && ped != g_applied.lastPed))
                {
                    PED::SET_PED_CAN_BE_KNOCKED_OFF_VEHICLE(ped, s.vehSeatbelt ? 2 : 1);
                    PED::SET_PED_CONFIG_FLAG(ped, 1107, s.vehSeatbelt);
                    g_applied.vehSeatbelt = s.vehSeatbelt;
                }
                if (s.mobileRadio != g_applied.mobileRadio || (s.mobileRadio && newPed))
                {
                    if (g_mobilePed.valid() && g_mobilePed != ped && ENTITY::DOES_ENTITY_EXIST(g_mobilePed))
                    {
                        AUDIO::TURN_ENTITY_RADIO_OFF(g_mobilePed, true);
                        AUDIO::SET_PED_MOBILE_RADIO(g_mobilePed, false);
                    }
                    AUDIO::SET_PED_MOBILE_RADIO(ped, s.mobileRadio);
                    if (s.mobileRadio)
                    {
                        AUDIO::SET_RADIO_ON(true);
                        AUDIO::TURN_ENTITY_RADIO_ON(ped, true);
                        Hash curSt = AUDIO::GET_PLAYER_RADIO_STATION();
                        if (!curSt)
                        {
                            std::lock_guard<std::mutex> lock(g_stateMutex);
                            if (!g_liveStations.empty())
                                curSt = g_liveStations[std::clamp(s.stationIdx, 0, static_cast<int>(g_liveStations.size()) - 1)].hash;
                            else
                                curSt = kKnownStations[std::clamp(s.stationIdx, 0, kKnownStationCount - 1)].hash;
                        }
                        if (curSt) AUDIO::TUNE_ENTITY_RADIO(ped, curSt, 1u);
                        g_mobilePed = ped;
                    }
                    else
                    {
                        AUDIO::TURN_ENTITY_RADIO_OFF(ped, true);
                        g_mobilePed = Ped{};
                    }
                    g_applied.mobileRadio = s.mobileRadio;
                }
                if (s.neverWanted)
                {
                    if (!g_origMaxWantedValid)
                    {
                        g_origMaxWanted = PLAYER::GET_MAX_WANTED_LEVEL();
                        if (g_origMaxWanted < 1 || g_origMaxWanted > 6) g_origMaxWanted = 5;
                        g_origMaxWantedValid = true;
                    }
                    PLAYER::SET_MAX_WANTED_LEVEL(0);
                    if (PLAYER::GET_PLAYER_WANTED_LEVEL(ped) > 0)
                        PLAYER::CLEAR_PLAYER_WANTED_LEVEL(ped);
                    g_applied.neverWanted = true;
                }
                else if (g_applied.neverWanted || s.maxWantedCap != g_applied.maxWantedCap)
                {
                    if (!g_origMaxWantedValid)
                    {
                        g_origMaxWanted = PLAYER::GET_MAX_WANTED_LEVEL();
                        if (g_origMaxWanted < 1 || g_origMaxWanted > 6) g_origMaxWanted = 5;
                        g_origMaxWantedValid = true;
                    }
                    PLAYER::SET_MAX_WANTED_LEVEL(std::clamp(s.maxWantedCap, 0, 6));
                    g_applied.neverWanted  = false;
                    g_applied.maxWantedCap = s.maxWantedCap;
                }
                if (s.noReload != g_applied.noReload || (s.noReload && newPed))
                {
                    WEAPON::SET_PED_INFINITE_AMMO_CLIP(ped, s.noReload);
                    g_applied.noReload = s.noReload;
                }
                if (s.infAmmoAll != g_applied.infAmmoAll || (s.infAmmoAll && newPed))
                {
                    WEAPON::SET_PED_INFINITE_AMMO_ALL(ped, s.infAmmoAll);
                    g_applied.infAmmoAll = s.infAmmoAll;
                }
                if (s.wpnDmgMult > 1.05f || g_applied.wpnDmgHash != 0)
                {
                    Hash curW = 0;
                    const bool hasW = WEAPON::GET_CURRENT_PED_WEAPON(ped, &curW) && curW != 0;
                    if (g_applied.wpnDmgHash != 0 && (!hasW || curW != g_applied.wpnDmgHash || s.wpnDmgMult <= 1.05f))
                    {
                        WEAPON::SET_PED_WEAPON_DAMAGE_MODIFIER(ped, g_applied.wpnDmgHash, 1.0f);
                        g_applied.wpnDmgHash = 0;
                    }
                    if (s.wpnDmgMult > 1.05f && hasW && (newPed || curW != g_applied.wpnDmgHash || std::fabs(s.wpnDmgMult - g_applied.wpnDmgMult) > 0.05f))
                    {
                        WEAPON::SET_PED_WEAPON_DAMAGE_MODIFIER(ped, curW, s.wpnDmgMult);
                        g_applied.wpnDmgHash = curW;
                    }
                    g_applied.wpnDmgMult = s.wpnDmgMult;
                }
                if (std::fabs(s.accFloorMult - g_applied.accFloorMult) > 0.05f || (std::fabs(s.accFloorMult - 1.0f) > 0.05f && newPed))
                {
                    PLAYER::_SET_PLAYER_LOCAL_ACCURACY_FLOOR_MODIFIER(0, s.accFloorMult);
                    g_applied.accFloorMult = s.accFloorMult;
                }
                if (s.pedHeightCm != g_applied.pedHeightCm || (s.pedHeightCm != 0 && newPed))
                {
                    PED::SET_PED_HEIGHT_CM(ped, s.pedHeightCm == 0 ? 180 : std::clamp(s.pedHeightCm, 100, 260));
                    g_applied.pedHeightCm = s.pedHeightCm;
                }
                if (s.maxHealthBonus != g_applied.maxHealthBonus || (s.maxHealthBonus != 0 && newPed))
                {
                    const int targetMax = (s.maxHealthBonus == 0) ? 200 : std::clamp(s.maxHealthBonus, 100, 2000);
                    PED::SET_PED_MAX_HEALTH(ped, targetMax);
                    if (s.maxHealthBonus > 0 && ENTITY::GET_ENTITY_HEALTH(ped) < targetMax)
                        ENTITY::SET_ENTITY_HEALTH(ped, targetMax);
                    g_applied.maxHealthBonus = s.maxHealthBonus;
                }
                if (std::fabs(s.pedMoveRate - g_applied.pedMoveRate) > 0.01f || (std::fabs(s.pedMoveRate - 1.0f) > 0.01f && newPed))
                {
                    if (std::fabs(s.pedMoveRate - 1.0f) <= 0.01f) PED::RESET_PED_MOVE_RATE_OVERRIDE(ped);
                    else PED::SET_PED_MOVE_RATE_OVERRIDE(ped, std::clamp(s.pedMoveRate, 0.50f, 1.15f));
                    g_applied.pedMoveRate = s.pedMoveRate;
                }
                if (std::fabs(s.aiDmgTakenMult - g_applied.aiDmgTakenMult) > 0.05f || (std::fabs(s.aiDmgTakenMult - 1.0f) > 0.05f && newPed))
                {
                    PLAYER::_SET_AI_PLAYER_DEFENSE_MODIFIER_AGAINST_AI(0, s.aiDmgTakenMult);
                    g_applied.aiDmgTakenMult = s.aiDmgTakenMult;
                }
                if (s.infTrailVision != g_applied.infTrailVision || (s.infTrailVision && newPed))
                {
                    PLAYER::_MODIFY_INFINITE_TRAIL_VISION(ped, 0, s.infTrailVision);
                    g_applied.infTrailVision = s.infTrailVision;
                }
                if (std::fabs(s.pedEmissive - g_applied.pedEmissive) > 0.05f || (s.pedEmissive >= 0.0f && newPed))
                {
                    PED::SET_PED_EMISSIVE_SCALE(ped, s.pedEmissive < 0.0f ? -1.0f : s.pedEmissive);
                    g_applied.pedEmissive = s.pedEmissive;
                }
                if (s.noWeaponDecals != g_applied.noWeaponDecals || (s.noWeaponDecals && newPed))
                {
                    ENTITY::SET_ENTITY_NOWEAPONDECALS(ped, s.noWeaponDecals);
                    g_applied.noWeaponDecals = s.noWeaponDecals;
                }
                if (s.autoParachute && !veh.valid() && !s.noclip)
                {
                    const int pState = PED::GET_PED_PARACHUTE_STATE(ped);
                    if (PED::IS_PED_IN_PARACHUTE_FREE_FALL(ped) || pState == 0)
                    {
                        const float hAbove = ENTITY::GET_ENTITY_HEIGHT_ABOVE_GROUND(ped, false);
                        if (hAbove > 8.0f && hAbove < 55.0f)
                            PED::FORCE_PED_TO_OPEN_PARACHUTE(ped);
                    }
                }
                if (s.bulletproofInVeh != g_applied.bulletproofInVeh || (s.bulletproofInVeh && newPed))
                {
                    PED::SET_PED_CONFIG_FLAG(ped, 216, !s.bulletproofInVeh);
                    g_applied.bulletproofInVeh = s.bulletproofInVeh;
                }
                if (s.ironJaw != g_applied.ironJaw || (s.ironJaw && newPed))
                {
                    PED::SET_PED_CONFIG_FLAG(ped, 26, s.ironJaw);
                    g_applied.ironJaw = s.ironJaw;
                }
                if (s.skydiveBail != g_applied.skydiveBail || (s.skydiveBail && newPed))
                {
                    PED::SET_PED_CONFIG_FLAG(ped, 65, s.skydiveBail);
                    g_applied.skydiveBail = s.skydiveBail;
                }
                if (s.infSpecialAbility && (g_w10Tick & 7u) == 0u)
                {
                    if (PLAYER::VI_GET_PLAYER_SPECIAL_ABILITY_AMOUNT(ped, 0) < 0.95f)
                        PLAYER::VI_CHARGE_SPECIAL_ABILITY(ped, 0, 1.0f, 0, 0);
                }
                if (s.interiorSprint)
                {
                    PED::SET_PED_MAX_MOVE_BLEND_RATIO(ped, 3.0f);
                    g_applied.interiorSprint = true;
                }
                else if (g_applied.interiorSprint)
                {
                    PED::RESET_PED_MAX_MOVE_BLEND_RATIO(ped);
                    g_applied.interiorSprint = false;
                }
                if (s.autoSprint && !veh.valid() && !menuOpen && !s.noclip)
                {
                    const float mx = PAD::GET_CONTROL_UNBOUND_NORMAL(0, 0x4D8FB4C1u);
                    const float my = PAD::GET_CONTROL_UNBOUND_NORMAL(0, 0xFDA83190u);
                    if (mx * mx + my * my > 0.09f)
                    {
                        PED::SET_PED_MIN_MOVE_BLEND_RATIO(ped, 3.0f);
                        g_applied.autoSprint = true;
                    }
                    else if (g_applied.autoSprint)
                    {
                        PED::RESET_PED_MIN_MOVE_BLEND_RATIO(ped);
                        g_applied.autoSprint = false;
                    }
                }
                else if (g_applied.autoSprint)
                {
                    PED::RESET_PED_MIN_MOVE_BLEND_RATIO(ped);
                    g_applied.autoSprint = false;
                }
                if (s.weaponFlashlight)
                {
                    const Object wObj = WEAPON::GET_CURRENT_PED_WEAPON_ENTITY_INDEX(ped, 0);
                    if (wObj.valid() && ENTITY::DOES_ENTITY_EXIST(wObj))
                        WEAPON::SET_CUTSCENES_WEAPON_FLASHLIGHT_ON_THIS_FRAME(wObj, true);
                }
                if (s.specialGunMode > 0)
                    HandleSpecialGun(s, menuOpen, ped, veh);
                TickExplosiveMelee(s.explosiveMelee, ped, veh);
                TickRapidFire(s.rapidFire, ped, veh);

                g_applied.lastPed = ped;
            }

            TickEspChamsAndAim(s, menuOpen, ped, veh);

            if (veh.valid())
            {
                const bool newVeh = (veh != g_applied.lastVeh);
                if (newVeh)
                    g_applied.vehIsTrain = VEHICLE::IS_THIS_MODEL_A_TRAIN(ENTITY::GET_ENTITY_MODEL(veh));
                if (s.vehGod != g_applied.vehGod || (s.vehGod && newVeh))
                {
                    ApplyVehicleGod(veh, s.vehGod);
                    if (!s.vehGod && s.vehBulletTyres)
                        VEHICLE::SET_VEHICLE_TYRES_CAN_BURST(veh, false);
                    g_applied.vehGod = s.vehGod;
                }
                if (s.vehBulletTyres != g_applied.vehBulletTyres || (s.vehBulletTyres && newVeh))
                {
                    if (!s.vehGod) VEHICLE::SET_VEHICLE_TYRES_CAN_BURST(veh, !s.vehBulletTyres);
                    g_applied.vehBulletTyres = s.vehBulletTyres;
                }
                if (s.vehInfFuel && VEHICLE::VEHICLE_HAS_FUEL_TANK(veh))
                    VEHICLE::SET_VEHICLE_FUEL_FRACTION(veh, 1.0f);
                if (s.vehNoFires != g_applied.vehNoFires || (s.vehNoFires && newVeh))
                {
                    VEHICLE::SET_DISABLE_VEHICLE_ENGINE_FIRES(veh, s.vehNoFires);
                    VEHICLE::SET_DISABLE_VEHICLE_PETROL_TANK_DAMAGE(veh, s.vehNoFires);
                    VEHICLE::SET_DISABLE_VEHICLE_PETROL_TANK_FIRES(veh, s.vehNoFires);
                    g_applied.vehNoFires = s.vehNoFires;
                }
                if (s.vehNoExplode != g_applied.vehNoExplode || (s.vehNoExplode && newVeh))
                {
                    VEHICLE::SET_ALLOW_VEHICLE_EXPLODES_ON_CONTACT(veh, !s.vehNoExplode);
                    VEHICLE::SET_VEHICLE_EXPLODES_ON_HIGH_EXPLOSION_DAMAGE(veh, !s.vehNoExplode);
                    g_applied.vehNoExplode = s.vehNoExplode;
                }
                if (s.vehAutoHotwire && veh != g_lastHotwireVeh && VEHICLE::GET_PED_IN_VEHICLE_SEAT(veh, -1) == ped)
                {
                    g_lastHotwireVeh = veh;
                    if (!VEHICLE::GET_IS_VEHICLE_ENGINE_RUNNING(veh))
                    {
                        VEHICLE::SET_VEHICLE_NEEDS_HOTWIRE(veh, false);
                        VEHICLE::SET_VEHICLE_ENGINE_ON(veh, true, true, false);
                    }
                }
                if (s.vehHornBoost && !menuOpen && g_hornBoostCd == 0 && PAD::GET_CONTROL_VALUE(0, joaat("input_veh_horn")) > 150)
                {
                    const Vec3 fwd = ENTITY::GET_ENTITY_FORWARD_VECTOR(veh);
                    const Vec3 cur = ENTITY::GET_ENTITY_SPEED_VECTOR(veh, false);
                    const float vz = std::clamp(cur.z, -15.0f, 15.0f);
                    ENTITY::SET_ENTITY_VELOCITY(veh, { fwd.x * s.vehHornSpd, fwd.y * s.vehHornSpd, vz });
                    g_hornBoostCd = 5;
                }
                if (s.vehRockets && !menuOpen && g_vehRocketCd == 0 && PAD::GET_CONTROL_VALUE(0, joaat("input_veh_horn")) > 150)
                {
                    const Vec3 fwd = ENTITY::GET_ENTITY_FORWARD_VECTOR(veh);
                    const Vec3 vp  = ENTITY::GET_ENTITY_COORDS(veh);
                    WORLD::ADD_OWNED_EXPLOSION(ped, { vp.x + fwd.x * 24.0f, vp.y + fwd.y * 24.0f, vp.z + 0.5f }, 4, 1.0f, true, false, 0.5f);
                    WORLD::ADD_OWNED_EXPLOSION(ped, { vp.x + fwd.x * 46.0f, vp.y + fwd.y * 46.0f, vp.z + 0.5f }, 4, 1.0f, true, false, 0.5f);
                    g_vehRocketCd = 20;
                }
                if (s.vehVelCruise && !menuOpen)
                {
                    const bool braking = PAD::GET_CONTROL_VALUE(0, joaat("input_veh_brake")) > 150 ||
                                         PAD::GET_CONTROL_VALUE(0, 0xD1887B3Fu) > 150 ||
                                         PAD::GET_CONTROL_VALUE(0, 0x428D5F39u) > 150 ||
                                         PAD::GET_CONTROL_VALUE(0, joaat("input_veh_handbrake")) > 150;
                    if (!braking && ++g_velCruiseTicks >= 3)
                    {
                        g_velCruiseTicks = 0;
                        const Vec3 fwd = ENTITY::GET_ENTITY_FORWARD_VECTOR(veh);
                        const Vec3 cur = ENTITY::GET_ENTITY_SPEED_VECTOR(veh, false);
                        const float mps = s.vehVelKmh / 3.6f;
                        ENTITY::SET_ENTITY_VELOCITY(veh, { fwd.x * mps, fwd.y * mps, cur.z });
                    }
                }
                if (g_applied.vehIsTrain)
                {
                    if (s.trainSpeed >= -4.5f)
                    {
                        VEHICLE::SET_TRAIN_SPEED(veh, s.trainSpeed);
                        VEHICLE::SET_TRAIN_CRUISE_SPEED(veh, s.trainSpeed);
                    }
                    if (s.trainStops != g_applied.trainStops || newVeh)
                    {
                        VEHICLE::SET_TRAIN_STOPS_FOR_STATIONS(veh, s.trainStops);
                        g_applied.trainStops = s.trainStops;
                    }
                    if (s.trainDestruct != g_applied.trainDestruct || newVeh)
                    {
                        VEHICLE::SET_TRAIN_DESTRUCTION_ENABLED(veh, s.trainDestruct);
                        g_applied.trainDestruct = s.trainDestruct;
                    }
                }
                if (s.vehAutoFix && ++g_autoFixTicks >= 20)
                {
                    g_autoFixTicks = 0;
                    VEHICLE::SET_VEHICLE_FIXED(veh);
                    VEHICLE::SET_VEHICLE_ENGINE_HEALTH(veh, 1.0f);
                    for (int i = 0; i < 8; ++i) VEHICLE::SET_VEHICLE_TYRE_FIXED(veh, i);
                    VEHICLE::SET_VEHICLE_WHEELS_FIXED(veh);
                    VEHICLE::SET_VEHICLE_DIRT_LEVEL(veh, 0.0f);
                    VEHICLE::_SET_VEHICLE_SHADER_DIRT_LEVEL(veh, 0.0f);
                }
                if (s.vehHydraulics)
                {
                    if (++g_hydroTicks >= 32)
                    {
                        g_hydroTicks = 0;
                        if (VEHICLE::IS_VEHICLE_ON_ALL_WHEELS(veh))
                        {
                            Vec3 v = ENTITY::GET_ENTITY_SPEED_VECTOR(veh, false);
                            v.z += 2.35f;
                            ENTITY::SET_ENTITY_VELOCITY(veh, v);
                        }
                    }
                }
                if (s.vehSpeedLimit > 0.5f)
                {
                    Vec3 v = ENTITY::GET_ENTITY_SPEED_VECTOR(veh, false);
                    const float hs = std::sqrt(v.x * v.x + v.y * v.y);
                    if (hs > s.vehSpeedLimit)
                    {
                        const float k = s.vehSpeedLimit / hs;
                        v.x *= k;
                        v.y *= k;
                        ENTITY::SET_ENTITY_VELOCITY(veh, v);
                    }
                }
                const bool vehIsLand = IsVehicleLandMotorized(veh);
                if (s.vehAutopilot && !g_applied.vehAutopilot)
                {
                    if (!vehIsLand)
                    {
                        std::lock_guard<std::mutex> sl(g_stateMutex);
                        g_state.vehAutopilot = false;
                        g_clearAutopilotReq.store(true, std::memory_order_release);
                        PostToastLocked("Autopilot only works on land vehicles");
                    }
                    else if (!MAP::IS_WAYPOINT_ACTIVE())
                    {
                        std::lock_guard<std::mutex> sl(g_stateMutex);
                        g_state.vehAutopilot = false;
                        g_clearAutopilotReq.store(true, std::memory_order_release);
                        PostToastLocked("Set a map waypoint first for Autopilot");
                    }
                    else if (VEHICLE::GET_PED_IN_VEHICLE_SEAT(veh, -1) != ped)
                    {
                        std::lock_guard<std::mutex> sl(g_stateMutex);
                        g_state.vehAutopilot = false;
                        g_clearAutopilotReq.store(true, std::memory_order_release);
                        PostToastLocked("Autopilot requires driver seat");
                    }
                    else
                    {
                        if (s.vehCruise || g_applied.vehCruise)
                        {
                            s.vehCruise = false;
                            g_applied.vehCruise = false;
                            g_clearCruiseReq.store(true, std::memory_order_release);
                            std::lock_guard<std::mutex> sl(g_stateMutex);
                            g_state.vehCruise = false;
                        }
                        const Vec3 wp = MAP::GET_WAYPOINT_COORDS();
                        PED::TASK_VEHICLE_DRIVE_TO_COORD(ped, veh, { wp.x, wp.y, -500.0f }, s.vehAutoSpeed);
                        g_applied.vehAutopilot = true;
                        PostToast("Autopilot engaged to waypoint");
                    }
                }
                else if (!s.vehAutopilot && g_applied.vehAutopilot)
                {
                    VEHICLE::CLEAR_VEHICLE_TASKS(veh);
                    PED::CLEAR_PED_TASKS(ped, false);
                    g_applied.vehAutopilot = false;
                    PostToast("Autopilot disengaged");
                }
                if (s.vehAutoFlip && vehIsLand)
                {
                    if ((ENTITY::IS_ENTITY_UPSIDEDOWN(veh) || !VEHICLE::IS_VEHICLE_ON_ALL_WHEELS(veh)) && ENTITY::GET_ENTITY_SPEED(veh) < 4.0f)
                    {
                        if (++g_flipTicks >= 35)
                        {
                            const Vec3 fwd = ENTITY::GET_ENTITY_FORWARD_VECTOR(veh);
                            const float yawRad = std::atan2(-fwd.x, fwd.y);
                            ENTITY::SET_ENTITY_ROTATION(veh, { 0.0f, 0.0f, yawRad }, 2, true);
                            ENTITY::SET_ENTITY_ANGULAR_VELOCITY(veh, { 0.0f, 0.0f, 0.0f });
                            g_flipTicks = 0;
                        }
                    }
                    else
                    {
                        g_flipTicks = 0;
                    }
                }
                else
                {
                    g_flipTicks = 0;
                }
                if (s.vehDriveWater && vehIsLand)
                {
                    const Vec3 vp = ENTITY::GET_ENTITY_COORDS(veh);
                    float wz = 0.0f;
                    if (QueryWaterSurface(vp, wz) && vp.z < wz + 0.65f)
                    {
                        Vec3 vv = ENTITY::GET_ENTITY_SPEED_VECTOR(veh, false);
                        if (vv.z < 0.0f) { vv.z = 0.25f; ENTITY::SET_ENTITY_VELOCITY(veh, vv); }
                        if (vp.z < wz + 0.30f)
                            ENTITY::SET_ENTITY_COORDS_NO_OFFSET(veh, { vp.x, vp.y, wz + 0.45f }, true, false, false);
                    }
                }
                if (s.vehNoGrav != g_applied.vehNoGrav || (s.vehNoGrav && newVeh))
                {
                    if (!(s.noclip && g_noclipMover == veh && !s.vehNoGrav))
                        ENTITY::SET_ENTITY_HAS_GRAVITY(veh, !s.vehNoGrav);
                    g_applied.vehNoGrav = s.vehNoGrav;
                }
                if (s.vehSiren != g_applied.vehSiren || (s.vehSiren && newVeh))
                {
                    VEHICLE::SET_VEHICLE_SIREN(veh, s.vehSiren);
                    g_applied.vehSiren = s.vehSiren;
                }
                if (s.vehMuteSiren != g_applied.vehMuteSiren || (s.vehMuteSiren && newVeh))
                {
                    VEHICLE::SET_VEHICLE_HAS_MUTED_SIRENS(veh, s.vehMuteSiren);
                    g_applied.vehMuteSiren = s.vehMuteSiren;
                }
                if (s.vehHazards != g_applied.vehHazards || (s.vehHazards && newVeh))
                {
                    VEHICLE::SET_VEHICLE_INDICATOR_LIGHTS(veh, 0, s.vehHazards);
                    VEHICLE::SET_VEHICLE_INDICATOR_LIGHTS(veh, 1, s.vehHazards);
                    g_applied.vehHazards = s.vehHazards;
                }
                if (s.boatNoSink != g_applied.boatNoSink || (s.boatNoSink && (newVeh || (g_w10Tick & 31u) == 0u)))
                {
                    VEHICLE::SET_BOAT_SINKS_WHEN_WRECKED(veh, !s.boatNoSink);
                    g_applied.boatNoSink = s.boatNoSink;
                }
                if (std::fabs(s.vehPowerMult - g_applied.vehPowerMult) > 0.01f || (std::fabs(s.vehPowerMult - 1.0f) > 0.01f && newVeh))
                {
                    VEHICLE::SET_VEHICLE_CHEAT_POWER_INCREASE(veh, s.vehPowerMult);
                    g_applied.vehPowerMult = s.vehPowerMult;
                }
                if (std::fabs(s.vehGrip - g_applied.vehGrip) > 0.01f || (s.vehGrip >= 0.0f && newVeh))
                {
                    VEHICLE::SET_VEHICLE_FRICTION_OVERRIDE(veh, s.vehGrip);
                    g_applied.vehGrip = s.vehGrip;
                }
                if (s.vehCruise && !g_applied.vehCruise)
                {
                    if (!vehIsLand)
                    {
                        std::lock_guard<std::mutex> sl(g_stateMutex);
                        g_state.vehCruise = false;
                        g_clearCruiseReq.store(true, std::memory_order_release);
                        PostToastLocked("Cruise only works on land vehicles");
                    }
                    else if (VEHICLE::GET_PED_IN_VEHICLE_SEAT(veh, -1) != ped)
                    {
                        std::lock_guard<std::mutex> sl(g_stateMutex);
                        g_state.vehCruise = false;
                        g_clearCruiseReq.store(true, std::memory_order_release);
                        PostToastLocked("Cruise requires driver seat");
                    }
                    else
                    {
                        if (s.vehAutopilot || g_applied.vehAutopilot)
                        {
                            s.vehAutopilot = false;
                            g_applied.vehAutopilot = false;
                            g_clearAutopilotReq.store(true, std::memory_order_release);
                            std::lock_guard<std::mutex> sl(g_stateMutex);
                            g_state.vehAutopilot = false;
                        }
                        PED::TASK_VEHICLE_DRIVE_WANDER(ped, veh, s.vehAutoSpeed, 786603, 0);
                        g_applied.vehCruise = true;
                        PostToast("Free-roam chauffeur cruise engaged");
                    }
                }
                else if (!s.vehCruise && g_applied.vehCruise)
                {
                    VEHICLE::CLEAR_VEHICLE_TASKS(veh);
                    PED::CLEAR_PED_TASKS(ped, false);
                    g_applied.vehCruise = false;
                    PostToast("Cruise disengaged");
                }
                if (s.vehInvis != g_applied.vehInvis || (s.vehInvis && newVeh))
                {
                    ENTITY::SET_ENTITY_VISIBLE(veh, !s.vehInvis);
                    g_applied.vehInvis = s.vehInvis;
                }
                if (s.vehGhost != g_applied.vehGhost || (s.vehGhost && newVeh))
                {
                    if (s.vehGhost) ENTITY::SET_ENTITY_ALPHA(veh, 110, false);
                    else            ENTITY::RESET_ENTITY_ALPHA(veh);
                    g_applied.vehGhost = s.vehGhost;
                }
                if (s.vehBurnout != g_applied.vehBurnout || (s.vehBurnout && newVeh))
                {
                    VEHICLE::SET_VEHICLE_BURNOUT(veh, s.vehBurnout);
                    g_applied.vehBurnout = s.vehBurnout;
                }
                if (!g_applied.vehIsTrain && (s.vehHandbrake != g_applied.vehHandbrake || (s.vehHandbrake && newVeh)))
                {
                    VEHICLE::SET_VEHICLE_HANDBRAKE(veh, s.vehHandbrake);
                    g_applied.vehHandbrake = s.vehHandbrake;
                }
                if (s.vehAntiLockon != g_applied.vehAntiLockon || (s.vehAntiLockon && newVeh))
                {
                    VEHICLE::SET_VEHICLE_ALLOW_HOMING_MISSLE_LOCKON(veh, !s.vehAntiLockon);
                    g_applied.vehAntiLockon = s.vehAntiLockon;
                }
                if (s.vehNoDegrade != g_applied.vehNoDegrade || (s.vehNoDegrade && newVeh))
                {
                    VEHICLE::SET_VEHICLE_ENGINE_CAN_DEGRADE(veh, !s.vehNoDegrade);
                    g_applied.vehNoDegrade = s.vehNoDegrade;
                }
                if (s.vehKeepEngOn != g_applied.vehKeepEngOn || (s.vehKeepEngOn && newVeh))
                {
                    VEHICLE::SET_VEHICLE_KEEP_ENGINE_ON_WHEN_ABANDONED(veh, s.vehKeepEngOn);
                    g_applied.vehKeepEngOn = s.vehKeepEngOn;
                }
                if (s.vehSirenNoDrv != g_applied.vehSirenNoDrv || (s.vehSirenNoDrv && newVeh))
                {
                    AUDIO::SET_SIREN_WITH_NO_DRIVER(veh, s.vehSirenNoDrv);
                    g_applied.vehSirenNoDrv = s.vehSirenNoDrv;
                }
                if (s.vehNoStallSnd != g_applied.vehNoStallSnd || (s.vehNoStallSnd && newVeh))
                {
                    AUDIO::ENABLE_STALL_WARNING_SOUNDS(veh, !s.vehNoStallSnd);
                    g_applied.vehNoStallSnd = s.vehNoStallSnd;
                }
                if (s.boatAnchor != g_applied.boatAnchor || (s.boatAnchor && newVeh))
                {
                    VEHICLE::SET_BOAT_ANCHOR(veh, s.boatAnchor);
                    g_applied.boatAnchor = s.boatAnchor;
                }
                if (s.vehIntLight != g_applied.vehIntLight || (s.vehIntLight && newVeh))
                {
                    VEHICLE::SET_VEHICLE_INTERIORLIGHT(veh, s.vehIntLight);
                    g_applied.vehIntLight = s.vehIntLight;
                }
                if (s.vehLightMode != g_applied.vehLightMode || (s.vehLightMode != 0 && newVeh))
                {
                    if (s.vehLightMode == 0)      { VEHICLE::SET_VEHICLE_LIGHTS(veh, 0); VEHICLE::SET_VEHICLE_FULLBEAM(veh, false); }
                    else if (s.vehLightMode == 1) { VEHICLE::SET_VEHICLE_LIGHTS(veh, 1); VEHICLE::SET_VEHICLE_FULLBEAM(veh, false); }
                    else if (s.vehLightMode == 2) { VEHICLE::SET_VEHICLE_LIGHTS(veh, 2); VEHICLE::SET_VEHICLE_FULLBEAM(veh, false); }
                    else                          { VEHICLE::SET_VEHICLE_LIGHTS(veh, 2); VEHICLE::SET_VEHICLE_FULLBEAM(veh, true); }
                    g_applied.vehLightMode = s.vehLightMode;
                }
                if (std::fabs(s.vehTopSpeedPct - g_applied.vehTopSpeedPct) > 0.5f || (s.vehTopSpeedPct > 0.5f && newVeh))
                {
                    VEHICLE::MODIFY_VEHICLE_TOP_SPEED(veh, s.vehTopSpeedPct);
                    g_applied.vehTopSpeedPct = s.vehTopSpeedPct;
                }
                if (std::fabs(s.vehDirt - g_applied.vehDirt) > 0.01f || (s.vehDirt >= 0.0f && newVeh))
                {
                    const float dv = s.vehDirt < 0.0f ? 0.0f : s.vehDirt;
                    VEHICLE::SET_VEHICLE_DIRT_LEVEL(veh, dv);
                    VEHICLE::_SET_VEHICLE_SHADER_DIRT_LEVEL(veh, dv);
                    g_applied.vehDirt = s.vehDirt;
                }
                if (std::fabs(s.vehMud - g_applied.vehMud) > 0.01f || (s.vehMud >= 0.0f && newVeh))
                {
                    VEHICLE::SET_VEHICLE_MUD_LEVEL(veh, s.vehMud < 0.0f ? 0.0f : s.vehMud);
                    g_applied.vehMud = s.vehMud;
                }
                if (std::fabs(s.vehWet - g_applied.vehWet) > 0.01f || (s.vehWet >= 0.0f && newVeh))
                {
                    VEHICLE::_SET_VEHICLE_WET_LEVEL(veh, s.vehWet < 0.0f ? 0.0f : s.vehWet);
                    g_applied.vehWet = s.vehWet;
                }
                if (std::fabs(s.vehWear - g_applied.vehWear) > 0.01f || (s.vehWear >= 0.0f && newVeh))
                {
                    VEHICLE::_SET_VEHICLE_ENVEFF_WEAR_LEVEL(veh, s.vehWear < 0.0f ? 0.0f : s.vehWear);
                    g_applied.vehWear = s.vehWear;
                }
                if (std::fabs(s.vehLightGlow - g_applied.vehLightGlow) > 0.05f || (std::fabs(s.vehLightGlow - 1.0f) > 0.05f && newVeh))
                {
                    ENTITY::_SET_LIGHTS_INTENSITY_FOR_ENTITY(veh, std::clamp(s.vehLightGlow, 0.0f, 25.0f));
                    g_applied.vehLightGlow = s.vehLightGlow;
                }
                if (s.vehLightColor != 0)
                {
                    if (s.vehLightColor == 1 || s.vehLightColor != g_applied.vehLightColor || newVeh)
                    {
                        int r = 255, g = 255, b = 255;
                        ColorPresetRgb(s.vehLightColor, g_w10Tick, r, g, b);
                        ENTITY::_SET_LIGHTS_COLOR_FOR_ENTITY(veh, r, g, b);
                    }
                    g_applied.vehLightColor = s.vehLightColor;
                }
                else if (g_applied.vehLightColor != 0)
                {
                    ENTITY::_SET_LIGHTS_COLOR_FOR_ENTITY(veh, 255, 255, 255);
                    g_applied.vehLightColor = 0;
                }
                if (s.vehLowered != g_applied.vehLowered || (s.vehLowered && newVeh))
                {
                    VEHICLE::SET_CAN_ADJUST_GROUND_CLEARANCE(veh, s.vehLowered);
                    VEHICLE::_SET_VEHICLE_LOWERED_SUSPENSION(veh, s.vehLowered);
                    g_applied.vehLowered = s.vehLowered;
                }
                if (s.vehWheelie != g_applied.vehWheelie || (s.vehWheelie && newVeh))
                {
                    VEHICLE::SET_WHEELIE_ENABLED(veh, s.vehWheelie);
                    g_applied.vehWheelie = s.vehWheelie;
                }
                if (s.vehGhostSiren != g_applied.vehGhostSiren || (s.vehGhostSiren && newVeh))
                {
                    VEHICLE::SET_VEHICLE_ACT_AS_IF_HAS_SIREN_ON(veh, s.vehGhostSiren);
                    g_applied.vehGhostSiren = s.vehGhostSiren;
                }
                if (s.vehRamSmash != g_applied.vehRamSmash || (s.vehRamSmash && newVeh))
                {
                    VEHICLE::SET_VEHICLE_ACT_AS_IF_HIGH_SPEED_FOR_FRAG_SMASHING(veh, s.vehRamSmash);
                    g_applied.vehRamSmash = s.vehRamSmash;
                }
                if (s.vehNoBreakDoors != g_applied.vehNoBreakDoors || (s.vehNoBreakDoors && newVeh))
                {
                    for (int d = 0; d < 6; ++d) VEHICLE::SET_DOOR_ALLOWED_TO_BE_BROKEN_OFF(veh, d, !s.vehNoBreakDoors);
                    g_applied.vehNoBreakDoors = s.vehNoBreakDoors;
                }
                if (std::fabs(s.boatStability - g_applied.boatStability) > 0.02f || (s.boatStability >= 0.0f && newVeh))
                {
                    VEHICLE::_SET_BOAT_STABILITY_SCALAR(veh, s.boatStability < 0.0f ? 1.0f : std::clamp(s.boatStability, 0.1f, 1.0f));
                    g_applied.boatStability = s.boatStability;
                }
                if (s.boatLandProbeOff != g_applied.boatLandProbeOff || (s.boatLandProbeOff && newVeh))
                {
                    VEHICLE::SET_BOAT_IGNORE_LAND_PROBES(veh, s.boatLandProbeOff);
                    g_applied.boatLandProbeOff = s.boatLandProbeOff;
                }
                if (std::fabs(s.vehRadioGain - g_applied.vehRadioGain) > 0.05f || (std::fabs(s.vehRadioGain - 1.0f) > 0.05f && newVeh))
                {
                    AUDIO::SET_ENTITY_RADIO_GAIN(veh, s.vehRadioGain, true);
                    g_applied.vehRadioGain = s.vehRadioGain;
                }
                if (s.vehSuperBrake && !menuOpen &&
                    (PAD::GET_CONTROL_VALUE(0, joaat("input_veh_brake")) > 180 ||
                     PAD::GET_CONTROL_VALUE(0, 0xD1887B3Fu) > 180 ||
                     PAD::GET_CONTROL_VALUE(0, 0x428D5F39u) > 180 ||
                     PAD::GET_CONTROL_VALUE(0, joaat("input_veh_handbrake")) > 180))
                {
                    if (ENTITY::GET_ENTITY_SPEED(veh) > 1.5f)
                    {
                        VEHICLE::SET_VEHICLE_FORWARD_SPEED(veh, 0.0f);
                        VEHICLE::SET_VEHICLE_BRAKE_LIGHTS(veh, true);
                    }
                }
                if (s.vehTintColor != 0)
                {
                    if (s.vehTintColor == 1 || s.vehTintColor != g_applied.vehTintColor || newVeh)
                    {
                        int r = 255, g = 255, b = 255;
                        ColorPresetRgb(s.vehTintColor, g_w10Tick, r, g, b);
                        VEHICLE::_SET_ENTITY_MATERIAL_TINT_RGB(veh, r, g, b);
                    }
                    g_applied.vehTintColor = s.vehTintColor;
                }
                else if (g_applied.vehTintColor != 0)
                {
                    VEHICLE::_SET_ENTITY_MATERIAL_TINT_RGB(veh, 255, 255, 255);
                    g_applied.vehTintColor = 0;
                }
                if (s.vehDriftMode != g_applied.vehDriftMode || (s.vehDriftMode && newVeh))
                {
                    VEHICLE::_SET_VEHICLE_REDUCE_GRIP(veh, s.vehDriftMode);
                    g_applied.vehDriftMode = s.vehDriftMode;
                }
                if (vehIsLand && (s.vehDriftGear != g_applied.vehDriftGear || (s.vehDriftGear != 0 && newVeh)))
                {
                    if (s.vehDriftGear == 0) VEHICLE::_SET_VEHICLE_GEAR_RANGE(veh, -1, 0);
                    else                     VEHICLE::_SET_VEHICLE_GEAR_RANGE(veh, s.vehDriftGear, s.vehDriftGear);
                    g_applied.vehDriftGear = s.vehDriftGear;
                }
                if (s.vehBrakeLock != g_applied.vehBrakeLock || (s.vehBrakeLock && newVeh))
                {
                    VEHICLE::_SET_VEHICLE_BRAKE_LOCK(veh, s.vehBrakeLock);
                    g_applied.vehBrakeLock = s.vehBrakeLock;
                }
                if (s.heliFlightAssist != g_applied.heliFlightAssist || (!s.heliFlightAssist && newVeh))
                {
                    VEHICLE::_SET_HELI_FLIGHT_ASSIST(veh, s.heliFlightAssist);
                    g_applied.heliFlightAssist = s.heliFlightAssist;
                }
                if (s.boatAnchorDrive != g_applied.boatAnchorDrive || (s.boatAnchorDrive && newVeh))
                {
                    VEHICLE::SET_BOAT_REMAINS_ANCHORED_WHILE_PLAYER_IS_DRIVER(veh, s.boatAnchorDrive, s.boatAnchor || s.boatForceAnchor);
                    g_applied.boatAnchorDrive = s.boatAnchorDrive;
                }
                if (s.vehAntiClimb != g_applied.vehAntiClimb || (s.vehAntiClimb && newVeh))
                {
                    ENTITY::SET_CAN_CLIMB_ON_ENTITY(veh, !s.vehAntiClimb);
                    g_applied.vehAntiClimb = s.vehAntiClimb;
                }
                if (s.vehDanceDoors)
                {
                    if ((g_w10Tick & 1u) == 0u)
                    {
                        const float t = static_cast<float>(g_w10Tick) * 0.12f;
                        for (int d = 0; d < 6; ++d)
                        {
                            const float ang = 0.5f + 0.5f * std::sin(t + static_cast<float>(d) * 1.0472f);
                            VEHICLE::SET_VEHICLE_DOOR_CONTROL(veh, d, 5, ang);
                        }
                    }
                    g_applied.vehDanceDoors = true;
                }
                else if (g_applied.vehDanceDoors)
                {
                    VEHICLE::SET_VEHICLE_DOORS_SHUT(veh, false);
                    g_applied.vehDanceDoors = false;
                }
                g_applied.lastVeh = veh;
            }
            else if (g_applied.lastVeh.valid())
            {
                RestoreOrphanVehicle(g_applied.lastVeh);
            }

            if (g_fowActive && !loading)
            {
                constexpr int kGridN = 305;
                constexpr int kTotal = kGridN * kGridN;
                const auto fowT0 = std::chrono::steady_clock::now();
                for (int b = 0; b < 512 && g_fowIdx < kTotal; ++b, ++g_fowIdx)
                {
                    const int gx = g_fowIdx % kGridN;
                    const int gy = g_fowIdx / kGridN;
                    const Vec3 p{ -16384.0f + gx * 128.0f, -16384.0f + gy * 128.0f, 0.0f };
                    if (!MAP::IS_MINIMAP_FOW_REVEALED(p))
                        MAP::SET_MINIMAP_FOW_REVEAL_COORDINATE(p);
                    if ((b & 31) == 31)
                    {
                        const auto us = std::chrono::duration_cast<std::chrono::microseconds>(
                            std::chrono::steady_clock::now() - fowT0).count();
                        if (us >= 2000) break;
                    }
                }
                if (g_fowIdx >= kTotal)
                {
                    g_fowActive = false;
                    PostToast("Entire Leonida map revealed!");
                }
            }

            if (s.policeOff != g_applied.policeOff)       { WORLD::SET_POLICE_DISPATCH_DISABLED(s.policeOff); g_applied.policeOff = s.policeOff; }
            if (s.noReports)
            {
                WORLD::SUPPRESS_CRIME_REPORTS_THIS_FRAME();
                g_applied.noReports = true;
            }
            else if (g_applied.noReports)
            {
                WORLD::SET_CRIME_REPORTS_DISABLED(false);
                g_applied.noReports = false;
            }
            if (!loading && ped.valid())
            {
                if (s.hoodView && veh.valid())
                {
                    if (!g_applied.hoodView) CAMERA::SET_FIRST_PERSON_VIEW(false);
                    CAMERA::FORCE_HOOD_VIEW(true);
                    CAMERA::SET_HOOD_VIEW(true);
                    g_applied.hoodView = true;
                }
                else if (g_applied.hoodView)
                {
                    CAMERA::CLEAR_HOOD_OVERRIDE();
                    CAMERA::SET_HOOD_VIEW(false);
                    g_applied.hoodView = false;
                }
                if (s.firstPerson != g_applied.firstPerson || (s.firstPerson && (g_w12Tick & 15u) == 0u)) { CAMERA::SET_FIRST_PERSON_VIEW(s.firstPerson); g_applied.firstPerson = s.firstPerson; }
                if (s.followCamDist != g_applied.followCamDist)
                {
                    if (s.followCamDist > 0) CAMERA::SET_FOLLOW_CAM_DISTANCE(s.followCamDist - 1);
                    g_applied.followCamDist = s.followCamDist;
                }
            }
            if (s.nightVision != g_applied.nightVision)   { GRAPHICS::SET_NIGHTVISION(s.nightVision);         g_applied.nightVision = s.nightVision; }
            if (s.focusFx != g_applied.focusFx)
            {
                if (s.focusFx) GRAPHICS::ANIMPOSTFX_PLAY(0xC9B1AD37u, 0);
                else           GRAPHICS::ANIMPOSTFX_STOP(0xC9B1AD37u);
                g_applied.focusFx = s.focusFx;
            }
            if (s.filterIdx != g_applied.filterIdx || std::fabs(s.filterStr - g_applied.filterStr) > 0.01f)
            {
                const int idx = std::clamp(s.filterIdx, 0, kFilterCount - 1);
                if (idx == 0)
                {
                    if (s.smoothFilters) GRAPHICS::SET_TRANSITION_OUT_OF_TIMECYCLE_MODIFIER(0.6f);
                    else                 GRAPHICS::CLEAR_TIMECYCLE_MODIFIER();
                }
                else
                {
                    GRAPHICS::SET_TIMECYCLE_MODIFIER_STRENGTH(s.filterStr);
                    if (s.smoothFilters && idx != g_applied.filterIdx && g_applied.filterIdx != 0)
                        GRAPHICS::SET_TRANSITION_TIMECYCLE_MODIFIER(kFilters[idx].hash, 0.6f);
                    else
                        GRAPHICS::SET_TIMECYCLE_MODIFIER(kFilters[idx].hash);
                    GRAPHICS::SET_TIMECYCLE_MODIFIER_STRENGTH(s.filterStr);
                }
                g_applied.filterIdx = idx;
                g_applied.filterStr = s.filterStr;
            }
            if (s.worldFxIdx != g_applied.worldFxIdx)
            {
                if (g_applied.worldFxIdx > 0 && g_applied.worldFxIdx < kWorldFxCount)
                    GRAPHICS::ANIMPOSTFX_STOP(kWorldFxHashes[g_applied.worldFxIdx]);
                const int idx = std::clamp(s.worldFxIdx, 0, kWorldFxCount - 1);
                if (idx > 0)
                    GRAPHICS::ANIMPOSTFX_PLAY(kWorldFxHashes[idx], 0);
                g_applied.worldFxIdx = idx;
            }
            if (s.camShakeIdx != g_applied.camShakeIdx)
            {
                const int idx = std::clamp(s.camShakeIdx, 0, 3);
                if (idx == 0) CAMERA::STOP_GAMEPLAY_CAM_SHAKING(true);
                else          CAMERA::SHAKE_GAMEPLAY_CAM(0xEC6AA82Du, kShakeAmps[idx]);
                g_applied.camShakeIdx = idx;
            }
            if (s.noCamShake)
            {
                CAMERA::STOP_GAMEPLAY_CAM_SHAKING(true);
                CAMERA::STOP_SCRIPT_CAM_SHAKING(true);
                CAMERA::STOP_CINEMATIC_CAM_SHAKING(true);
            }
            if (s.disableLawResp != g_applied.disableLawResp)
            {
                PLAYER::_SET_LAW_INCIDENT_RESPONSE_DISABLED(s.disableLawResp);
                g_applied.disableLawResp = s.disableLawResp;
            }
            if (s.vehSlipstream != g_applied.vehSlipstream)
            {
                VEHICLE::SET_ENABLE_VEHICLE_SLIPSTREAMING(s.vehSlipstream);
                g_applied.vehSlipstream = s.vehSlipstream;
            }
            if (s.mutePoliceScanner != g_applied.mutePoliceScanner)
            {
                AUDIO::SET_POLICE_SCANNER_ENABLED(!s.mutePoliceScanner);
                if (s.mutePoliceScanner) AUDIO::CANCEL_ALL_POLICE_REPORTS();
                g_applied.mutePoliceScanner = s.mutePoliceScanner;
            }
            if (s.randomCops != g_applied.randomCops)     { WORLD::SET_CREATE_RANDOM_COPS(s.randomCops);      g_applied.randomCops = s.randomCops; }
            if (s.randomTrains != g_applied.randomTrains) { WORLD::SET_RANDOM_TRAINS(s.randomTrains);         g_applied.randomTrains = s.randomTrains; }
            if (s.randomBoats != g_applied.randomBoats)   { WORLD::SET_RANDOM_BOATS(s.randomBoats);           g_applied.randomBoats = s.randomBoats; }
            if (s.farBlackout != g_applied.farBlackout)   { WORLD::SET_FAR_ARTIFICIAL_LIGHTS_DISABLED(s.farBlackout); g_applied.farBlackout = s.farBlackout; }
            if (s.ghostHighway != g_applied.ghostHighway)
            {
                if (s.ghostHighway) WORLD::DISABLE_AMBIENT_ROAD_POPULATION(true, true);
                else                WORLD::ENABLE_AMBIENT_ROAD_POPULATION();
                g_applied.ghostHighway = s.ghostHighway;
            }
            if (s.fpsBoostPreset != g_applied.fpsBoostPreset || (s.fpsBoostPreset > 0 && (g_w12Tick & 31u) == 0u))
            {
                if (g_applied.fpsBoostPreset > 0 && g_applied.fpsBoostPreset < 5 && s.fpsBoostPreset != g_applied.fpsBoostPreset)
                    GRAPHICS::_SET_TIMECYCLE_FADED_MODIFIER(kFpsPresetHashes[g_applied.fpsBoostPreset], 0, 0.0f);
                const int idx = std::clamp(s.fpsBoostPreset, 0, 4);
                if (idx > 0)
                    GRAPHICS::_SET_TIMECYCLE_FADED_MODIFIER(kFpsPresetHashes[idx], 0, 1.0f);
                g_applied.fpsBoostPreset = idx;
            }
            if (s.calmCity)
            {
                WORLD::SUPPRESS_SHOCKING_EVENTS_NEXT_FRAME();
                PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS_FOR_AMBIENT_PEDS_THIS_FRAME(true);
            }
            if (s.allPedsFlee && ped.valid()) PLAYER::SET_ALL_RANDOM_PEDS_FLEE_THIS_FRAME(ped);
            if (std::fabs(s.aiMeleeMult - g_applied.aiMeleeMult) > 0.05f)
            {
                if (std::fabs(s.aiMeleeMult - 1.0f) <= 0.05f) PED::RESET_AI_MELEE_WEAPON_DAMAGE_MODIFIER();
                else PED::SET_AI_MELEE_WEAPON_DAMAGE_MODIFIER(s.aiMeleeMult);
                g_applied.aiMeleeMult = s.aiMeleeMult;
            }

            TickGravityGun(s.gravityGun, menuOpen, ped, veh);
            TickNpcRiot(s.npcRiot, ped);
            TickFriendlyGangs(s.friendlyGangs, ped);
            TickGangWars(s.gangWars, ped);
            TickStormtrooperAi(s.stormtrooperAi, ped);
            TickWorldZeroG(s.worldZeroG, ped, veh);
            TickWorldFreeze(s.worldFreeze, ped, veh);
            TickNpcDance(s.npcDance, ped);
            TickTornadoVortex(s.tornadoVortex, ped, veh);
            TickRepelField(s.repelField, ped, veh);
            TickMeteorShower(s.meteorShower, ped, kExplosionTypes[std::clamp(s.explTypeIdx, 0, kExplosionTypeCount - 1)].tag);
            TickIceCorpses(s.iceCorpses, ped);
            TickWave10World(s, menuOpen, ped, veh);
            TickWave12Features(s, menuOpen, ped, veh, w12NewPed, w12NewVeh);
            if (!g_ragdollQueue.empty()) TickRagdollWaveQueue();

            const bool wantBullet = s.adsBulletTime && !menuOpen && ped.valid() && PLAYER::IS_PLAYER_FREE_AIMING(0);
            g_applied.adsBulletTime = s.adsBulletTime;
            if (wantBullet)
            {
                if (!g_applied.bulletActive)
                {
                    WORLD::SET_TIME_SCALE(0.30f);
                    AUDIO::ACTIVATE_AUDIO_SLOWMO_MODE(0xB419D101u);
                    g_applied.bulletActive = true;
                }
            }
            else if (g_applied.bulletActive)
            {
                WORLD::SET_TIME_SCALE(s.timeScale);
                AUDIO::DEACTIVATE_AUDIO_SLOWMO_MODE(0xB419D101u);
                g_applied.timeScale = s.timeScale;
                g_applied.bulletActive = false;
            }
            else if (std::fabs(s.timeScale - g_applied.timeScale) > 0.01f)
            {
                WORLD::SET_TIME_SCALE(s.timeScale);
                g_applied.timeScale = s.timeScale;
            }
            if (s.gravityMode != g_applied.gravityMode)
            {
                WORLD::SET_GRAVITY_LEVEL(s.gravityMode);
                g_applied.gravityMode = s.gravityMode;
            }
            if (std::fabs(s.pedDensity - 1.0f) > 0.01f)
                WORLD::SET_PED_DENSITY_MULTIPLIER(s.pedDensity);
            if (std::fabs(s.vehDensity - 1.0f) > 0.01f)
                WORLD::SET_VEHICLE_DENSITY_MULTIPLIER(s.vehDensity);
            const float maxVehDens = (std::max)({ s.vehDensity, s.parkedVehDensity, s.trafficVehDensity });
            if (maxVehDens > 1.01f)
            {
                WORLD::SET_PARKED_VEHICLE_DENSITY_CAP(maxVehDens);
                WORLD::SET_AMBIENT_VEHICLE_DENSITY_CAP(maxVehDens);
                g_applied.densityCapBoost = true;
            }
            else if (g_applied.densityCapBoost)
            {
                WORLD::SET_PARKED_VEHICLE_DENSITY_CAP(1.0f);
                WORLD::SET_AMBIENT_VEHICLE_DENSITY_CAP(1.0f);
                g_applied.densityCapBoost = false;
            }

            if (s.freezeClock && !g_applied.freezeClock)
            {
                g_pinnedClockH = CLOCK::GET_CLOCK_HOURS();
                g_pinnedClockM = CLOCK::GET_CLOCK_MINUTES();
                g_pinnedClockS = 0;
                g_applied.freezeClock = true;
            }
            else if (!s.freezeClock && g_applied.freezeClock)
            {
                g_applied.freezeClock = false;
            }
            if (s.freezeClock)
                CLOCK::SET_CLOCK_TIME(g_pinnedClockH, g_pinnedClockM, g_pinnedClockS);
            if (s.syncSysClock && !s.freezeClock)
            {
                if (g_sysClockTicks <= 0)
                {
                    g_sysClockTicks = 15;
                    const std::time_t now = std::time(nullptr);
                    std::tm localTm{};
                    if (localtime_s(&localTm, &now) == 0)
                        CLOCK::SET_CLOCK_TIME(localTm.tm_hour, localTm.tm_min, localTm.tm_sec);
                }
                else
                {
                    --g_sysClockTicks;
                }
            }
            else
            {
                g_sysClockTicks = 0;
            }
            if (s.clockSpeedIdx != g_applied.clockSpeedIdx)
            {
                const int idx = std::clamp(s.clockSpeedIdx, 0, kClockSpeedCount - 1);
                CLOCK::SET_MILLISECONDS_PER_GAME_MINUTE(kClockSpeedMs[idx]);
                g_applied.clockSpeedIdx = idx;
            }

            if (s.weatherLock != g_applied.weatherLock)
            {
                WEATHER::SET_WEATHER_LOCK(s.weatherLock);
                g_applied.weatherLock = s.weatherLock;
            }
            if (std::fabs(s.windSpeed - g_applied.windSpeed) > 0.01f)
            {
                WEATHER::SET_WIND_SPEED(s.windSpeed);
                g_applied.windSpeed = s.windSpeed;
            }
            if (std::fabs(s.rainOverride - g_applied.rainOverride) > 0.01f)
            {
                WEATHER::SET_RAIN(s.rainOverride < 0.0f ? -1.0f : s.rainOverride);
                g_applied.rainOverride = s.rainOverride;
            }
            if (std::fabs(s.roadWetness - g_applied.roadWetness) > 0.01f)
            {
                if (s.roadWetness < 0.0f) WEATHER::RESET_ROAD_WETNESS();
                else                      WEATHER::SET_ROAD_WETNESS(s.roadWetness);
                g_applied.roadWetness = s.roadWetness;
            }
            if (std::fabs(s.puddleLevel - g_applied.puddleLevel) > 0.01f)
            {
                if (s.puddleLevel < 0.0f) WEATHER::RESET_PUDDLES();
                else                      WEATHER::SET_PUDDLES(s.puddleLevel);
                g_applied.puddleLevel = s.puddleLevel;
            }
            if (s.calmWaterZone && ped.valid())
            {
                WEATHER::SET_WATER_CALM_ZONE_ENTITY(veh.valid() ? veh : ped);
                g_applied.calmWaterZone = true;
            }
            else if (g_applied.calmWaterZone)
            {
                WEATHER::RESET_WATER_CALM_ZONE();
                g_applied.calmWaterZone = false;
            }
            if (std::fabs(s.seaLevel - g_applied.seaLevel) > 0.05f)
            {
                WEATHER::SET_SEA_LEVEL_OFFSET(s.seaLevel);
                g_applied.seaLevel = s.seaLevel;
            }
            if (s.oceanBeaufort != g_applied.oceanBeaufort)
            {
                WEATHER::SET_OCEAN_BEAUFORT(s.oceanBeaufort, true);
                g_applied.oceanBeaufort = s.oceanBeaufort;
            }
            if (std::fabs(s.waveCalm - g_applied.waveCalm) > 0.01f)
            {
                WEATHER::SET_OCEAN_WAVE_CALM_SCALER(std::clamp(s.waveCalm, 0.1f, 10.0f));
                g_applied.waveCalm = s.waveCalm;
            }
        }
    }

    void Initialize(const NodHostBridge* bridge)
    {
        g_bridge = bridge;
        {
            std::lock_guard<std::mutex> lock(g_stateMutex);
            LoadConfigLocked();
        }
        g_running.store(true, std::memory_order_release);
        if (g_bridge && g_bridge->registerUiCallback)
            g_bridge->registerUiCallback(&OnRenderUi, nullptr);
    }

    void Shutdown()
    {
        g_running.store(false, std::memory_order_release);
        shviClearAllControlLocks();
        if (g_bridge)
        {
            if (g_bridge->setMenuOpen) g_bridge->setMenuOpen(0);
            if (g_bridge->unregisterUiCallback) g_bridge->unregisterUiCallback(&OnRenderUi);
        }
        g_bridge = nullptr;
    }

    void ScriptMain()
    {
        while (g_running.load(std::memory_order_acquire) && !shviIsShuttingDown())
        {
            ScriptTickOnce();
            WAIT(0);
        }
        RestoreAllState();
    }

    void OnRenderUi(const NodDrawApi* draw, const NodInput* input, void*)
    {
        State uiState{};
        State origState{};
        Telemetry uiTele{};
        static std::vector<std::string> s_localToasts;
        static std::vector<LiveStation> s_localStations;
        static std::vector<Cmd>         s_uiCmds;
        s_localToasts.clear();
        s_uiCmds.clear();

        {
            std::lock_guard<std::mutex> lock(g_stateMutex);
            uiState   = g_state;
            origState = g_state;
            uiTele    = g_tele;
            if (!g_pendingToasts.empty())
                s_localToasts.swap(g_pendingToasts);
            if (g_ui.open && g_ui.activeTab == 12)
                s_localStations = g_liveStations;
        }

        for (const auto& msg : s_localToasts)
            g_ui.Notify(msg.c_str());

        DrawWorldHud(draw, input, uiState, uiTele);

        g_ui.userScale = uiState.uiScale;
        g_ui.posNormX  = std::clamp(uiState.menuPosX * 0.01f, 0.0f, 1.0f);
        g_ui.posNormY  = std::clamp(uiState.menuPosY * 0.01f, 0.0f, 1.0f);

        const bool wasOpen = g_ui.open;
        if (!ui::BeginFrame(g_ui, draw, input, "ICARUS", "GTA VI", kTabs, kTabCount, "Made by Travers"))
        {
            if (wasOpen && g_bridge && g_bridge->setMenuOpen)
                g_bridge->setMenuOpen(0);
            g_menuOpen.store(false, std::memory_order_release);
            return;
        }
        uiState.menuPosX = std::clamp(g_ui.posNormX * 100.0f, 0.0f, 100.0f);
        uiState.menuPosY = std::clamp(g_ui.posNormY * 100.0f, 0.0f, 100.0f);
        if (g_bridge && g_bridge->setMenuOpen)
            g_bridge->setMenuOpen(uiState.lockControls ? 1 : 2);
        g_menuOpen.store(true, std::memory_order_release);
        g_activeTabAtomic.store(g_ui.activeTab, std::memory_order_relaxed);

        bool resetDefaults = false;

        switch (g_ui.activeTab)
        {
        case 0:
            ui::BeginCard(g_ui, "HEALTH & PROTECTION", kSprHeart);
            ui::Toggle(g_ui, "Invincible (God Mode)", uiState.godMode, "Prevents all health loss and player death");
            ui::Toggle(g_ui, "Continuous Auto-Heal", uiState.autoHeal, "Continuously refills health without blocking hit reactions");
            ui::Toggle(g_ui, "All Damage Proofs", uiState.damageProofs, "Grants bullet, fire, explosion, collision, melee, and headshot immunity");
            ui::Toggle(g_ui, "Bulletproof Inside Vehicle", uiState.bulletproofInVeh, "Prevents enemy gunfire from hitting you while seated in vehicles");
            ui::Toggle(g_ui, "Iron Jaw (No Melee Stagger)", uiState.ironJaw, "Prevents flinching and hit-stagger reactions from melee blows");
            ui::Toggle(g_ui, "Infinite Stamina", uiState.infStamina, "Keeps sprinting and exertion stamina permanently full");
            ui::SliderFloat(g_ui, "Stamina Recharge Multiplier", uiState.stamRechMult, 1.0f, 10.0f, 0.5f, "%.1fx", "Speeds up natural stamina recovery rate");
            ui::Toggle(g_ui, "Infinite Special Ability Meter", uiState.infSpecialAbility, "Continuously recharges your protagonist's special ability meter");
            ui::Toggle(g_ui, "Infinite Underwater Breath", uiState.infBreath, "Prevents drowning while diving underwater");
            ui::Toggle(g_ui, "Full No Ragdoll", uiState.noRagdoll, "Prevents falling over, stumbles, and knockdowns");
            ui::Toggle(g_ui, "No Critical / Headshot Hits", uiState.noCritHits, "Disables bonus critical and headshot damage on the player");
            ui::Toggle(g_ui, "Fire, Fall & Drown Immunity", uiState.elementImmune, "Protects against fire burns, fall impacts, and drowning");
            ui::Toggle(g_ui, "Anti-Grab & No Melee Knockout", uiState.antiGrab, "Prevents enemies from grabbing or knocking out the player");
            ui::Toggle(g_ui, "Explosion & Stun Immunity", uiState.blastImmunity, "Blocks explosive damage, shockwaves, and taser stuns");
            ui::SliderFloat(g_ui, "Health Regen Multiplier", uiState.regenMult, 1.0f, 8.0f, 0.5f, "%.1fx", "Boosts passive health regeneration speed");
            ui::SliderInt(g_ui, "Max Health Boost (0 = def)", uiState.maxHealthBonus, 0, 2000, 100, " HP", "Raises maximum player health cap up to 2000 HP (0 restores default)");
            ui::SliderFloat(g_ui, "AI Damage Taken Multiplier", uiState.aiDmgTakenMult, 0.0f, 3.0f, 0.25f, "%.2fx", "Scales incoming damage from AI enemies (0.0x = zero AI damage)");
            if (ui::Button(g_ui, "Heal & Refill Vitals", "Heal", "Instantly restores health, armor, and clears injuries")) s_uiCmds.push_back(Cmd::HealPlayer);
            if (ui::Button(g_ui, "Reset Stamina to Full", "Reset", "Immediately refills stamina bar to 100%")) s_uiCmds.push_back(Cmd::ResetStamina);
            if (ui::Button(g_ui, "Trigger Special Ability", "Activate", "Activates the active protagonist's special ability")) s_uiCmds.push_back(Cmd::TriggerSpecialAbility);
            if (uiTele.valid)
            {
                char buf[96];
                if (uiTele.pocketCash >= 0)
                {
                    std::snprintf(buf, sizeof(buf), "$%lld  |  Stamina %.0f/%.0f",
                        static_cast<long long>(uiTele.pocketCash), uiTele.stamina, uiTele.maxStamina);
                    ui::InfoRow(g_ui, "Cash / Stamina", buf);
                }
                else
                {
                    std::snprintf(buf, sizeof(buf), "%.0f / %.0f", uiTele.stamina, uiTele.maxStamina);
                    ui::InfoRow(g_ui, "Stamina", buf);
                }
            }
            ui::EndCard(g_ui);
            ui::BeginCard(g_ui, "ARMOUR & DEFENSE", kSprStar);
            ui::Toggle(g_ui, "Infinite 6-Slot Body Armour", uiState.infBodyArmour, "Continuously tops up all 6 worn body-armour plates silently");
            if (ui::Button(g_ui, "Refill Body Armour Now", "Fill", "Instantly refills all worn helmet, torso, and limb armour plates")) s_uiCmds.push_back(Cmd::ArmourRefillNow);
            if (ui::Button(g_ui, "Shatter Nearby Enemy Armour", "Break", "Destroys all worn armour plates on surrounding hostile NPCs")) s_uiCmds.push_back(Cmd::ArmourShatterEnemies);
            ui::Choice(g_ui, "Damage Defense Tier", uiState.defenseTier, kDefenseTierNames, 4, "Applies Kevlar, Juggernaut, or Glass Cannon damage scaling across all 19 types");
            ui::Toggle(g_ui, "Upper-Body Damage Only", uiState.upperBodyOnly, "Blocks incoming limb and lower-body hit damage on the player");
            ui::Toggle(g_ui, "Infinite Water Endurance", uiState.infWaterTime, "Removes swimming fatigue and time-in-water penalties indefinitely");
            ui::Toggle(g_ui, "No Downed Writhing & Untargetable", uiState.noDownedWrithing, "Disables injured ground writhing and stops enemies targeting you while downed");
            ui::Toggle(g_ui, "Anti-Grapple & Pin Auto-Escape", uiState.antiGrapple, "Instantly throws off any enemy or animal that grabs or pins you");
            ui::Toggle(g_ui, "Anti-Carjack & Counter-Jack", uiState.antiCarjack, "Ragdolls anyone attempting to pull you out of your vehicle");
            ui::Toggle(g_ui, "Hold-to-Turbo-Mash QTE Assist", uiState.qteTurboMash, "Auto-pulses held struggle/sprint/jump inputs at rapid speed for QTEs");
            ui::Toggle(g_ui, "Auto-Unlock Locked Vehicles", uiState.autoUnlockVeh, "Automatically unlocks doors the instant you pull a locked car handle");
            ui::Toggle(g_ui, "Silent Break-In (Auto-Kill Alarms)", uiState.silentBreakIn, "Silences car theft alarms immediately when entering or breaking in");
            if (ui::Button(g_ui, "Fill Special Ability (All 3 Bars)", "Fill", "Instantly fills all 3 segments of your character special ability")) s_uiCmds.push_back(Cmd::SpecialAbilityFill);
            if (ui::Button(g_ui, "Reset Special Ability", "Reset", "Resets your character special ability state")) s_uiCmds.push_back(Cmd::SpecialAbilityReset);
            ui::EndCard(g_ui);
            ui::BeginCard(g_ui, "STEALTH", kSprStar);
            ui::Toggle(g_ui, "Invisible Player", uiState.playerInvis, "Hides the player character model from view");
            ui::Toggle(g_ui, "Ghost Mode (Semi-Transparent)", uiState.playerGhost, "Renders the player semi-transparent like a ghost");
            ui::Toggle(g_ui, "No Collision (Walk Through)", uiState.playerNoCol, "Disables player collision to pass through props and actors");
            ui::Toggle(g_ui, "Everyone Ignores Player (Stealth)", uiState.everyoneIgnore, "Prevents NPCs, gangs, and police from noticing you");
            ui::Toggle(g_ui, "Silent Footsteps", uiState.silentSteps, "Mutes footsteps and movement noise for stealth");
            ui::Toggle(g_ui, "Mute Pain Audio", uiState.mutePainAudio, "Silences player grunts, screams, and hit reaction audio");
            ui::EndCard(g_ui);
            ui::BeginCard(g_ui, "BODY & LOOK", kSprHeart);
            ui::SliderInt(g_ui, "Player Height Scale (0 = def)", uiState.pedHeightCm, 0, 260, 10, " cm", "Scales live character skeleton height in cm (100-260, 0 restores default)");
            ui::SliderFloat(g_ui, "Ped Glow Emissive (<0 def)", uiState.pedEmissive, -1.0f, 25.0f, 1.0f, "%.0f", "Boosts self-emissive glow intensity on the player (-1 default)");
            ui::Toggle(g_ui, "Player Outline Glow (Mask)", uiState.playerLight, "Highlights the player using the native Entity Mask shader");
            if (ui::Button(g_ui, "Clean Blood, Dirt & Wetness", "Clean", "Removes bloodstains, mud, sweat, and water from clothes")) s_uiCmds.push_back(Cmd::CleanPlayer);
            if (ui::Button(g_ui, "Knock Off Hat, Glasses & Helmet", "Drop", "Removes worn headwear, glasses, and helmets cleanly")) s_uiCmds.push_back(Cmd::KnockOffProps);
            if (ui::SliderFloat(g_ui, "Wetness Height", uiState.wetnessHeight, 0.0f, 2.0f, 0.1f, "%.1f m", "Sets how high water-soaking appears on player clothing"))
                s_uiCmds.push_back(Cmd::ApplyWetness);
            if (ui::SliderFloat(g_ui, "Sweat Intensity", uiState.sweatLevel, 0.0f, 1.0f, 0.1f, "%.1f", "Adjusts visible sweat sheen on the player"))
                s_uiCmds.push_back(Cmd::ApplySweat);
            ui::SliderInt(g_ui, "Body Muscle (Save)", uiState.bodyMuscle, 0, 100, 5, "%", "Adjusts protagonist muscularity (persists when game saves)");
            if (ui::Button(g_ui, "Apply Body Muscle (Persists in Save)", "Apply", "Writes selected muscle percentage to the active character")) s_uiCmds.push_back(Cmd::ApplyBodyMuscle);
            ui::SliderInt(g_ui, "Body Weight (Save)", uiState.bodyWeight, 0, 100, 5, "%", "Adjusts protagonist body weight (persists when game saves)");
            if (ui::Button(g_ui, "Apply Body Weight (Persists in Save)", "Apply", "Writes selected weight percentage to the active character")) s_uiCmds.push_back(Cmd::ApplyBodyWeight);
            ui::SliderInt(g_ui, "Strength Stat (Save)", uiState.bodyStrength, 0, 100, 5, "%", "Adjusts character strength attribute 0-100 (persists when saved)");
            if (ui::Button(g_ui, "Apply Strength Stat (Persists in Save)", "Apply", "Writes selected strength stat to the active protagonist")) s_uiCmds.push_back(Cmd::ApplyBodyStrength);
            ui::SliderInt(g_ui, "Relationship Level (Save)", uiState.relLevel, 1, 4, 1, "/4", "Sets Jason & Lucia bond tier 1-4 (persists when saved)");
            if (ui::Button(g_ui, "Apply Relationship Level (Save)", "Apply", "Applies selected relationship tier to save state")) s_uiCmds.push_back(Cmd::ApplyRelLevel);
            ui::SliderInt(g_ui, "Relationship Score (Save)", uiState.relScore, 0, 100, 5, "%", "Sets Jason & Lucia bond meter 0-100% (persists when saved)");
            if (ui::Button(g_ui, "Apply Relationship Score (Save)", "Apply", "Applies selected relationship score to save state")) s_uiCmds.push_back(Cmd::ApplyRelScore);
            ui::EndCard(g_ui);
            ui::BeginCard(g_ui, "QUALITY OF LIFE", kSprWrench);
            ui::Toggle(g_ui, "Prevent Auto Seat Shuffle", uiState.noSeatShuffle, "Stops automatic sliding from passenger into driver seat");
            ui::Toggle(g_ui, "Block Phone Input", uiState.blockPhone, "Suppresses opening the in-game phone while exploring");
            ui::SliderFloat(g_ui, "Animation Move Speed", uiState.pedMoveRate, 0.50f, 1.15f, 0.05f, "%.2fx", "Adjusts on-foot locomotion animation rate (0.50x to 1.15x)");
            ui::SliderFloat(g_ui, "Personal Time Scale", uiState.playerTimeScale, 0.25f, 2.50f, 0.05f, "%.2fx", "Speeds up or slows down only the player character");
            ui::Toggle(g_ui, "Infinite Focus / Trail Vision", uiState.infTrailVision, "Keeps Leonida trail and focus vision active continuously");
            ui::Toggle(g_ui, "Auto-Open Parachute", uiState.autoParachute, "Automatically deploys your parachute before hitting the ground");
            ui::Toggle(g_ui, "No Bullet & Blood Decals", uiState.noWeaponDecals, "Prevents bullet holes and blood splatter decals on the player");
            if (ui::Button(g_ui, "Instant Vehicle Bail-Out", "Eject", "Warps you immediately out of your current vehicle")) s_uiCmds.push_back(Cmd::BailOutVehicle);
            ui::Toggle(g_ui, "Hands-Free Auto-Walk", uiState.autoWalk, "Continuously walks forward on foot without holding the stick or W");
            ui::Choice(g_ui, "Collision Capsule Mode", uiState.capsuleMode, kCapsuleModeNames, 3, "Shrinks your body capsule for tight gaps or widens it to bulldozer crowds");
            ui::Toggle(g_ui, "Stiff Action-Figure Walk (No IK)", uiState.stiffNoIk, "Disables foot and leg inverse kinematics for rigid action-figure movement");
            ui::Toggle(g_ui, "Spotless Clean Shield", uiState.spotlessShield, "Prevents dirt, mud, and environmental grime from accumulating on you");
            ui::Toggle(g_ui, "Keep Engine & Lights On Exit", uiState.keepEngOnExitPcf, "Leaves vehicle engine and headlights running when stepping out");
            ui::Toggle(g_ui, "Wildlife & Guard-Dog Truce", uiState.wildlifeTruce, "Prevents aggressive wildlife and guard dogs from attacking you");
            ui::Toggle(g_ui, "Agile Vehicle Entry & Quick Bail", uiState.agileVehBail, "Speeds up vehicle boarding and allows fast one-tap exits");
            ui::Toggle(g_ui, "Ignore Auto-Open Doors", uiState.ignoreAutoDoors, "Stops automatic sliding doors from reacting as you walk past");
            ui::Toggle(g_ui, "Disable Controller Vibration", uiState.noPadShake, "Continuously cancels gamepad rumble and motor shake feedback");
            if (ui::Button(g_ui, "Retrieve Last Dropped Hat", "Fetch", "Warps your most recently knocked-off hat back in front of you")) s_uiCmds.push_back(Cmd::RetrieveDroppedHat);
            if (ui::Button(g_ui, "Drop Held Ambient Prop", "Drop", "Drops any cup, phone, or ambient item currently in your hand")) s_uiCmds.push_back(Cmd::DropAmbientProp);
            ui::EndCard(g_ui);
            break;
        case 1:
            ui::BeginCard(g_ui, "NOCLIP & FREEZE", kSprBolt);
            ui::Toggle(g_ui, "Pure-Native Noclip (Free Fly)", uiState.noclip, "Stick/WASD move, Jump/RT up, Crouch/LT down, Sprint boost");
            ui::SliderFloat(g_ui, "Noclip Speed", uiState.noclipSpeed, 5.0f, 120.0f, 5.0f, "%.0f m/s", "Base fly speed in meters per second (3x with Sprint)");
            ui::Toggle(g_ui, "Freeze Position (Player / Vehicle)", uiState.freezePlayer, "Locks current player or vehicle coordinates in place");
            ui::Toggle(g_ui, "Zero Player Gravity", uiState.zeroGravity, "Disables gravity on the player ped");
            ui::Toggle(g_ui, "Smart Noclip Ground Snap", uiState.smartNoclipSnap, "Automatically snaps safely to ground elevation when exiting noclip");
            ui::EndCard(g_ui);
            ui::BeginCard(g_ui, "MOVEMENT POWERS", kSprBolt);
            ui::Toggle(g_ui, "Velocity Super Run (On Foot)", uiState.superRun, "High-speed directional sprint on foot (auto-pauses on jump)");
            ui::SliderFloat(g_ui, "Super Run Speed", uiState.superRunSpeed, 8.0f, 32.0f, 2.0f, "%.0f m/s", "Target horizontal movement speed for Velocity Super Run");
            ui::Toggle(g_ui, "Unlock Interior Sprint", uiState.interiorSprint, "Removes forced slow walking inside shops, clubs, and safehouses");
            ui::Toggle(g_ui, "Auto-Sprint (Hands-Free Run)", uiState.autoSprint, "Automatically sprints whenever pushing the movement stick or WASD");
            ui::Toggle(g_ui, "Skydive Auto-Bail Out", uiState.skydiveBail, "Automatically enters skydive pose when exiting aircraft mid-air");
            ui::Toggle(g_ui, "Walk on Water", uiState.walkOnWater, "Keeps the player walking smoothly across water surfaces");
            ui::SliderFloat(g_ui, "Super Jump Multiplier", uiState.superJumpMult, 1.0f, 6.0f, 0.5f, "%.1fx", "Multiplies upward jump impulse on foot");
            ui::SliderFloat(g_ui, "Super Swim Boost", uiState.swimBoost, 1.0f, 3.0f, 0.25f, "%.2fx", "Increases swimming speed on the surface and underwater");
            ui::Toggle(g_ui, "Controllable Ragdoll", uiState.ragdollCtrl, "Lets you steer and tumble while ragdolling");
            if (ui::Button(g_ui, "Super Hop", "Jump", "Launches the player upward with an instant vertical hop")) s_uiCmds.push_back(Cmd::SuperHop);
            if (ui::Button(g_ui, "Super Dash (Forward Launch)", "Dash", "Propels the player rapidly forward in the look direction")) s_uiCmds.push_back(Cmd::SuperDash);
            if (ui::Button(g_ui, "Rocket Sky Launch (+45 m/s)", "Launch", "Blasts the player straight into the sky")) s_uiCmds.push_back(Cmd::RocketLaunch);
            if (ui::Button(g_ui, "Sky-Drop (+300 m & Skydive)", "Drop", "Teleports high above current location to skydive")) s_uiCmds.push_back(Cmd::SkyDrop);
            if (ui::Button(g_ui, "Deploy Parachute Now", "Open", "Immediately deploys a parachute while airborne")) s_uiCmds.push_back(Cmd::DeployParachute);
            if (ui::Button(g_ui, "Rappel From Helicopter Now", "Rappel", "Fast-ropes down from a helicopter passenger seat")) s_uiCmds.push_back(Cmd::HeliRappelNow);
            ui::EndCard(g_ui);
            ui::BeginCard(g_ui, "MELEE & COMBAT", kSprStar);
            ui::Toggle(g_ui, "Melee Auto-Block & Counter", uiState.meleeAutoBlock, "Automatically blocks incoming melee swings from nearby NPCs");
            ui::Toggle(g_ui, "No Enemy Melee Swings", uiState.noEnemyMelee, "Disables melee attacks on surrounding hostile NPCs");
            ui::Toggle(g_ui, "Bowling Ball Crowd Knockdown", uiState.bowlingBall, "Makes any pedestrian you bump into immediately ragdoll");
            ui::Toggle(g_ui, "Hostile Kill Aura (18 m)", uiState.hostileKillAura, "Automatically neutralizes hostile enemies within 18 meters");
            ui::Toggle(g_ui, "Cash Pinata ($500 NPC Drops)", uiState.cashPinata, "Sets nearby NPCs to drop $500 cash piles when defeated");
            ui::Toggle(g_ui, "Super Punch (Mega Launch)", uiState.superPunch, "Sends melee targets flying across the street");
            ui::Toggle(g_ui, "Explosive Melee (Blast Punch)", uiState.explosiveMelee, "Triggers a shockwave blast on melee impact");
            if (ui::Button(g_ui, "Revive Nearby Downed NPCs", "Revive", "Resurrects and heals downed pedestrians around you")) s_uiCmds.push_back(Cmd::ReviveNearbyNpcs);
            ui::EndCard(g_ui);
            break;
        case 2:
            ui::BeginCard(g_ui, "WANTED & POLICE", kSprStar);
            ui::Toggle(g_ui, "Never Wanted", uiState.neverWanted, "Keeps wanted level permanently cleared at zero stars");
            ui::Toggle(g_ui, "Anti-Arrest (Never Busted)", uiState.antiArrest, "Prevents police from busting or arresting the player");
            ui::Toggle(g_ui, "Disable Police Dispatch", uiState.policeOff, "Stops law enforcement units from dispatching");
            ui::Toggle(g_ui, "Disable Law Incident Escalation", uiState.disableLawResp, "Prevents active law incidents from spawning escalating responses");
            ui::Toggle(g_ui, "No Crime Reports (Safe Per-Frame)", uiState.noReports, "Suppresses witness crime reporting every tick");
            ui::Toggle(g_ui, "Silent Kills (No Wanted Trigger)", uiState.silentKills, "Prevents nearby NPCs from raising wanted stars when defeated");
            ui::Toggle(g_ui, "Off-Duty Cops (Ignore Crimes)", uiState.offDutyCops, "Stops nearby police officers from behaving like active law");
            ui::Toggle(g_ui, "Polite Carjack (No Driver Fight)", uiState.politeCarjack, "Prevents drivers from panicking or fighting back when carjacked");
            if (ui::SliderInt(g_ui, "Wanted Level", uiState.wantedLevel, 0, 6, 1, " stars", "Sets current wanted star level immediately"))
                s_uiCmds.push_back(Cmd::ApplyWanted);
            ui::SliderInt(g_ui, "Max Wanted Star Cap", uiState.maxWantedCap, 0, 6, 1, " stars", "Caps the highest wanted level you can accrue");
            ui::SliderFloat(g_ui, "Wanted Difficulty (<0 default)", uiState.wantedDiff, -0.1f, 1.0f, 0.1f, "%.1f", "Overrides law enforcement aggression (-0.1 restores default)");
            if (ui::Button(g_ui, "Clear Wanted Level", "Clear", "Instantly wipes all active wanted stars and pursuit")) s_uiCmds.push_back(Cmd::ClearWanted);
            if (ui::Button(g_ui, "Instant Evade & Delete Law Incident", "Evade", "Deletes active law incident, witnesses, cooldowns, and heat")) s_uiCmds.push_back(Cmd::EvadeActiveLaw);
            if (ui::Button(g_ui, "Clear Face, Outfit & Weapon Heat", "Clear", "Resets police recognition of your look and gear")) s_uiCmds.push_back(Cmd::ClearHeatId);
            if (ui::Button(g_ui, "Cancel Police Scanner Audio", "Mute", "Stops active dispatch chatter on the police radio")) s_uiCmds.push_back(Cmd::CancelPoliceAudio);
            if (uiTele.valid)
            {
                char buf[96];
                std::snprintf(buf, sizeof(buf), "Score %d | Witnesses: %s", uiTele.wantedScore, uiTele.witnesses ? "Yes" : "No");
                ui::InfoRow(g_ui, "Law Status", buf);
            }
            ui::EndCard(g_ui);
            ui::BeginCard(g_ui, "GANGS & FACTIONS", kSprStar);
            ui::Toggle(g_ui, "Friendly Gangs (Calm Nearby Gangs)", uiState.friendlyGangs, "Turns nearby gang members peaceful toward you");
            {
                const char* facNames[kFactionCount];
                for (int i = 0; i < kFactionCount; ++i) facNames[i] = kFactions[i].label;
                ui::Choice(g_ui, "Player Faction Disguise", uiState.factionIdx, facNames, kFactionCount, "Sets your relationship group to blend in with a faction");
            }
            ui::Toggle(g_ui, "Gang Wars (Armed Nearby Brawl)", uiState.gangWars, "Turns nearby pedestrians into rival armed factions");
            ui::Toggle(g_ui, "Stormtrooper AI Accuracy", uiState.stormtrooperAi, "Drops enemy NPC weapon accuracy near zero");
            ui::EndCard(g_ui);
            ui::BeginCard(g_ui, "BODYGUARD SQUAD", kSprStar);
            ui::Choice(g_ui, "Squad Formation", uiState.bgFormation, kFormationNames, 4, "Selects how recruited bodyguards position around you");
            {
                const char* kitNames[kLoadoutCount];
                for (int i = 0; i < kLoadoutCount; ++i) kitNames[i] = kLoadouts[i].label;
                ui::Choice(g_ui, "Bodyguard Weapon Kit", uiState.bgLoadoutIdx, kitNames, kLoadoutCount, "Choose the weapon loadout given to recruited bodyguards");
            }
            ui::Toggle(g_ui, "Bodyguard God Mode & No Friendly Fire", uiState.bgGodMode, "Makes your squad invincible and immune to your shots");
            if (ui::Button(g_ui, "Recruit Nearest NPC", "Add", "Adds the closest pedestrian to your bodyguard squad")) s_uiCmds.push_back(Cmd::RecruitBodyguard);
            if (ui::Button(g_ui, "Recruit Aimed NPC", "Add", "Recruits whichever NPC you are currently aiming at")) s_uiCmds.push_back(Cmd::RecruitAimedGuard);
            if (ui::Button(g_ui, "Summon Bodyguards to Ring", "Summon", "Teleports active bodyguards into formation around you")) s_uiCmds.push_back(Cmd::SummonBodyguards);
            if (ui::Button(g_ui, "Squad Attack Aimed Target", "Attack", "Orders all bodyguards to engage your aimed target")) s_uiCmds.push_back(Cmd::SquadAttackAimed);
            if (ui::Button(g_ui, "Squad Hold Current Position", "Hold", "Orders bodyguards to guard their current spots")) s_uiCmds.push_back(Cmd::SquadHoldPosition);
            if (ui::Button(g_ui, "Squad Stand Down / Cease Fire", "Stop", "Cancels squad combat tasks and returns to follow mode")) s_uiCmds.push_back(Cmd::SquadStandDown);
            if (ui::Button(g_ui, "Warp Squad Into Vehicle", "Seat", "Seats active bodyguards inside your current vehicle")) s_uiCmds.push_back(Cmd::SquadWarpToVeh);
            if (ui::Button(g_ui, "Dismiss All Bodyguards", "Clear", "Releases all bodyguards back to normal ambient AI")) s_uiCmds.push_back(Cmd::DismissBodyguards);
            ui::EndCard(g_ui);
            break;
        case 3:
            ui::BeginCard(g_ui, "EMOTES & FACIAL MOODS", kSprHeart);
            {
                const char* animNames[kAnimCount];
                for (int i = 0; i < kAnimCount; ++i) animNames[i] = kAnims[i].label;
                ui::Choice(g_ui, "Emote / Dance", uiState.animIdx, animNames, kAnimCount, "Alphabetical list of GTA VI animations and dances");
                ui::Toggle(g_ui, "Loop Emote", uiState.animLoop, "Repeats the selected emote continuously until stopped");
                if (ui::Button(g_ui, "Play Selected Emote", "Play", "Streams and plays the selected animation on foot")) s_uiCmds.push_back(Cmd::PlayAnim);
                if (ui::Button(g_ui, "Stop Current Emote", "Stop", "Stops the playing animation and restores normal movement")) s_uiCmds.push_back(Cmd::StopAnim);

                const char* faceNames[kFaceCount];
                for (int i = 0; i < kFaceCount; ++i) faceNames[i] = kFaces[i].label;
                ui::Choice(g_ui, "Facial Expression", uiState.faceIdx, faceNames, kFaceCount, "Alphabetical list of character facial moods and reactions");
                if (ui::Button(g_ui, "Apply Facial Expression", "Apply", "Applies the chosen mood or one-shot facial expression")) s_uiCmds.push_back(Cmd::ApplyFace);
                if (ui::Button(g_ui, "Reset Face to Normal", "Reset", "Clears active facial expression overrides")) s_uiCmds.push_back(Cmd::ResetFace);
            }
            ui::EndCard(g_ui);
            ui::BeginCard(g_ui, "ACTIONS, SCENARIOS & VOICE", kSprBolt);
            ui::Toggle(g_ui, "Drunk Walk / Sway", uiState.drunkWalk, "Applies intoxicated stumbling locomotion and camera sway");
            ui::Toggle(g_ui, "Injured Limp Walk", uiState.injuredWalk, "Switches player locomotion to an injured limp");
            ui::Toggle(g_ui, "Combat Action Stance", uiState.actionStance, "Keeps player in alert tactical combat posture");
            if (ui::Button(g_ui, "Instant Ragdoll Flop", "Flop", "Drops the player into physics ragdoll on demand")) s_uiCmds.push_back(Cmd::RagdollFlop);
            {
                const char* scNames[kScenarioCount];
                for (int i = 0; i < kScenarioCount; ++i) scNames[i] = kScenarios[i].label;
                ui::Choice(g_ui, "Ambient Scenario", uiState.scenarioIdx, scNames, kScenarioCount, "Alphabetical list of 28 ambient world actions and poses");
                if (ui::Button(g_ui, "Start Selected Scenario", "Play", "Starts the selected ambient scenario in place on foot")) s_uiCmds.push_back(Cmd::StartScenario);
            }
            if (ui::Button(g_ui, "Clear Current Tasks", "Reset", "Cancels all active scenarios, emotes, and scripted tasks")) s_uiCmds.push_back(Cmd::ClearTasks);
            {
                const char* pvNames[kPainCount];
                for (int i = 0; i < kPainCount; ++i) pvNames[i] = kPainVoices[i].label;
                ui::Choice(g_ui, "Pain Voice", uiState.painIdx, pvNames, kPainCount, "Alphabetical list of vocal pain reactions to trigger");
            }
            if (ui::Button(g_ui, "Play Pain Voice", "Play", "Plays the selected vocal pain line on the player")) s_uiCmds.push_back(Cmd::PlayPainVoice);
            ui::EndCard(g_ui);
            ui::BeginCard(g_ui, "PARTNER AI (JASON / LUCIA)", kSprHeart);
            ui::Toggle(g_ui, "Partner God Mode & Fast Regen", uiState.partnerGod, "Makes your active secondary protagonist invincible with rapid health regen");
            ui::Toggle(g_ui, "Partner Infinite Ammo", uiState.partnerInfAmmo, "Grants infinite clip and reserve ammunition to your partner");
            ui::Toggle(g_ui, "Partner Combat Overdrive", uiState.partnerOverdrive, "Maxes partner accuracy, prevents ragdoll, and removes headshot bonus");
            if (ui::Button(g_ui, "Bring Partner Here", "Bring", "Warps your partner beside you or into your passenger seat")) s_uiCmds.push_back(Cmd::PartnerBring);
            if (ui::Button(g_ui, "Teleport to Partner", "Warp", "Teleports you directly next to your partner's current location")) s_uiCmds.push_back(Cmd::PartnerTeleportTo);
            if (ui::Button(g_ui, "Heal, Revive & Clean Partner", "Heal", "Restores partner health, body armour slots, and cleans blood/dirt")) s_uiCmds.push_back(Cmd::PartnerHealClean);
            if (ui::Button(g_ui, "Arm Partner (Selected Loadout)", "Arm", "Equips your partner with the currently selected weapon loadout")) s_uiCmds.push_back(Cmd::PartnerArmAll);
            ui::Choice(g_ui, "Partner Tactical Order", uiState.partnerOrderIdx, kPartnerOrderNames, 6, "Selects a tactical movement or combat order for your partner");
            if (ui::Button(g_ui, "Issue Partner Order", "Send", "Commands your partner to carry out the selected tactical order")) s_uiCmds.push_back(Cmd::PartnerIssueOrder);
            ui::EndCard(g_ui);
            break;
        case 4:
            ui::BeginCard(g_ui, "QUICK TELEPORT & SAVED SLOTS", kSprWaypoint);
            if (ui::Button(g_ui, "Teleport to Map Waypoint", "Warp", "Warps player (or vehicle) safely to your active map waypoint")) s_uiCmds.push_back(Cmd::TpWaypoint);
            ui::SliderFloat(g_ui, "Forward Distance", uiState.tpForwardDist, 5.0f, 200.0f, 5.0f, "%.0f m", "Distance in meters jumped by Teleport Forward");
            if (ui::Button(g_ui, "Teleport Forward", "Jump", "Jumps ahead along the camera look direction")) s_uiCmds.push_back(Cmd::TpForward);
            if (ui::Button(g_ui, "Teleport Up (+50 m)", "Lift", "Lifts player or vehicle 50 meters straight up")) s_uiCmds.push_back(Cmd::TpUp);
            if (ui::Button(g_ui, "Nudge Up (+3 m)", "+3m", "Small upward step through floors or ceilings")) s_uiCmds.push_back(Cmd::TpNudgeUp);
            if (ui::Button(g_ui, "Nudge Down (-3 m)", "-3m", "Small downward step to drop beneath surfaces")) s_uiCmds.push_back(Cmd::TpNudgeDown);
            if (ui::Button(g_ui, "Teleport Into Nearest Vehicle", "Warp", "Warps directly into the driver seat of the closest vehicle")) s_uiCmds.push_back(Cmd::TpNearestVeh);
            if (ui::Button(g_ui, "Teleport to Nearest NPC", "Warp", "Warps beside the closest pedestrian in range")) s_uiCmds.push_back(Cmd::TpNearestNpc);
            if (ui::Button(g_ui, "Teleport Next to Last Vehicle", "Warp", "Warps right next to your previously driven vehicle")) s_uiCmds.push_back(Cmd::TpNextToLastVeh);
            if (ui::Button(g_ui, "Summon Last Vehicle Ahead", "Summon", "Brings your last vehicle in front of your current position")) s_uiCmds.push_back(Cmd::SummonLastVeh);
            ui::Choice(g_ui, "Saved Position Slot", uiState.saveSlotIdx, kSaveSlotNames, 5, "Selects one of 5 bookmark slots (Slot 1 saves to INI)");
            if (ui::Button(g_ui, "Save Current Position to Slot", "Save", "Bookmarks your current world coordinates in this slot")) s_uiCmds.push_back(Cmd::SavePos);
            if (ui::Button(g_ui, "Return to Saved Slot", "Load", "Teleports back to the bookmarked coordinates in this slot")) s_uiCmds.push_back(Cmd::LoadPos);
            ui::EndCard(g_ui);
            ui::BeginCard(g_ui, "LEONIDA FAST TRAVEL", kSprHouse);
            {
                const char* shNames[kSafehouseCount];
                for (int i = 0; i < kSafehouseCount; ++i) shNames[i] = kSafehouses[i].label;
                if (ui::Choice(g_ui, "Safehouse", uiState.safehouseIdx, shNames, kSafehouseCount, "Alphabetical list of Leonida safehouses and residences")) g_lastLocCategory = 0;
                if (ui::Button(g_ui, "Warp to Selected Safehouse", "Warp", "Fast-travels directly to the selected safehouse")) { g_lastLocCategory = 0; s_uiCmds.push_back(Cmd::TpSafehouse); }

                const char* lmNames[kLandmarkCount];
                for (int i = 0; i < kLandmarkCount; ++i) lmNames[i] = kLandmarks[i].label;
                if (ui::Choice(g_ui, "City / Island / Airport", uiState.landmarkIdx, lmNames, kLandmarkCount, "Alphabetical list of cities, islands, keys, and airfields")) g_lastLocCategory = 1;
                if (ui::Button(g_ui, "Warp to Selected Location", "Warp", "Fast-travels to the selected city, island, or airport")) { g_lastLocCategory = 1; s_uiCmds.push_back(Cmd::TpLandmark); }

                const char* hsNames[kHotspotCount];
                for (int i = 0; i < kHotspotCount; ++i) hsNames[i] = kHotspots[i].label;
                if (ui::Choice(g_ui, "Rooftop / Raceway / Secret", uiState.hotspotIdx, hsNames, kHotspotCount, "Alphabetical list of rooftops, raceways, and hidden spots")) g_lastLocCategory = 2;
                if (ui::Button(g_ui, "Warp to Selected Hotspot", "Warp", "Fast-travels to the selected hotspot location")) { g_lastLocCategory = 2; s_uiCmds.push_back(Cmd::TpHotspot); }

                const char* intNames[kInteriorCount];
                for (int i = 0; i < kInteriorCount; ++i) intNames[i] = kInteriors[i].label;
                if (ui::Choice(g_ui, "Interior / Story Hub / Facility", uiState.interiorIdx, intNames, kInteriorCount, "Alphabetical list of interiors, banks, and facilities")) g_lastLocCategory = 3;
                if (ui::Button(g_ui, "Warp to Selected Interior", "Warp", "Fast-travels to the selected interior or facility")) { g_lastLocCategory = 3; s_uiCmds.push_back(Cmd::TpInterior); }

                const char* swNames[kShopWreckCount];
                for (int i = 0; i < kShopWreckCount; ++i) swNames[i] = kShopsAndWrecks[i].label;
                if (ui::Choice(g_ui, "Shops, Bars & Landmarks", uiState.shopWreckIdx, swNames, kShopWreckCount, "Alphabetical list of shops, lounges, gyms, and landmarks")) g_lastLocCategory = 4;
                if (ui::Button(g_ui, "Warp to Selected Venue", "Warp", "Fast-travels to the selected shop or venue")) { g_lastLocCategory = 4; s_uiCmds.push_back(Cmd::TpShopWreck); }
            }
            ui::EndCard(g_ui);
            ui::BeginCard(g_ui, "MAP, GPS & COORDS", kSprWaypoint);
            if (ui::Button(g_ui, "Reveal Entire Map (Fog-of-War)", "Reveal", "Progressively uncovers the full Leonida pause map")) s_uiCmds.push_back(Cmd::StartFowReveal);
            if (ui::Button(g_ui, "Reset Map Fog-of-War", "Reset", "Restores unexplored fog-of-war on the map")) s_uiCmds.push_back(Cmd::ResetFowMap);
            ui::Toggle(g_ui, "Lock Current Interior Room", uiState.lockInteriorRoom, "Prevents interior walls and props from deloading while exploring rooms");
            if (ui::Button(g_ui, "Set GPS Route to Selected Location", "Route", "Sets the live minimap GPS waypoint to your chosen city/landmark")) s_uiCmds.push_back(Cmd::SetGpsToPreset);
            if (ui::Button(g_ui, "Clear GPS Waypoint", "Clear", "Removes the active GPS waypoint and route line from the map")) s_uiCmds.push_back(Cmd::ClearGpsWaypoint);
            if (ui::Button(g_ui, "Snap to Nearest Roadside Curb", "Curb", "Warps you cleanly onto the closest paved roadside curb")) s_uiCmds.push_back(Cmd::SnapRoadsideCurb);
            if (ui::Button(g_ui, "Focus Pause Map on Selected Location", "Focus", "Centers the pause map camera on your chosen city or landmark")) s_uiCmds.push_back(Cmd::PauseMapFocusPreset);
            if (ui::Button(g_ui, "Reset Pause Map Focus", "Reset", "Restores normal pause map camera centering")) s_uiCmds.push_back(Cmd::PauseMapResetFocus);
            ui::Toggle(g_ui, "Pause Map Zoom Lock", uiState.pauseMapZoomLock, "Locks the pause map zoom level to prevent accidental zoom drift");
            {
                char buf[96];
                if (uiTele.valid)
                {
                    std::snprintf(buf, sizeof(buf), "%.1f, %.1f, %.1f", uiTele.pos.x, uiTele.pos.y, uiTele.pos.z);
                    ui::InfoRow(g_ui, "Coordinates", buf);
                    std::snprintf(buf, sizeof(buf), "%.1f deg  |  %.1f m/s", uiTele.heading, uiTele.speed);
                    ui::InfoRow(g_ui, "Heading / Speed", buf);
                }
                else
                {
                    ui::InfoRow(g_ui, "Status", "Waiting for active script tick...");
                }
            }
            ui::EndCard(g_ui);
            ui::BeginCard(g_ui, "KEYPAD & SAFE CODES", kSprStar);
            ui::Toggle(g_ui, "Proximity Code HUD (Within 25 m)", uiState.showKeypadHud, "Shows keypad/safe codes on screen when within 25 m");
            {
                const char* kpNames[kKeypadCodeCount];
                for (int i = 0; i < kKeypadCodeCount; ++i) kpNames[i] = kKeypadCodes[i].label;
                if (ui::Choice(g_ui, "Keypad / Safe Location & Code", uiState.keypadIdx, kpNames, kKeypadCodeCount, "Alphabetical list of keypad and safe locations with codes")) g_lastLocCategory = 5;
                if (ui::Button(g_ui, "Warp to Selected Keypad / Safe", "Warp", "Fast-travels directly to the selected keypad or safe")) { g_lastLocCategory = 5; s_uiCmds.push_back(Cmd::TpKeypadCode); }
            }
            ui::EndCard(g_ui);
            break;
        case 5:
            ui::BeginCard(g_ui, "LOADOUTS, AMMO & ATTACHMENTS", kSprGun);
            {
                const char* kitNames[kLoadoutCount];
                for (int i = 0; i < kLoadoutCount; ++i) kitNames[i] = kLoadouts[i].label;
                ui::Choice(g_ui, "Tactical Loadout Kit (21 Kits)", uiState.loadoutIdx, kitNames, kLoadoutCount, "Alphabetical list of preset weapon loadouts");
                if (ui::Button(g_ui, "Equip Selected Loadout", "Give", "Grants the selected weapon loadout to your character")) s_uiCmds.push_back(Cmd::GiveLoadout);
            }
            ui::Toggle(g_ui, "No Reload (Bottomless Clip)", uiState.noReload, "Keeps your active magazine full without reloading");
            ui::Toggle(g_ui, "Infinite All Ammo & Throwables", uiState.infAmmoAll, "Engine-native infinite reserve ammo and throwables across all weapons");
            ui::SliderFloat(g_ui, "Weapon Damage Multiplier", uiState.wpnDmgMult, 1.0f, 10.0f, 0.5f, "%.1fx", "Multiplies outgoing damage on your currently held weapon (up to 10x)");
            ui::SliderFloat(g_ui, "Pinpoint Accuracy Floor", uiState.accFloorMult, 0.0f, 2.0f, 0.1f, "%.1fx", "Tightens local weapon spread and accuracy floor (0.0x - 2.0x)");
            ui::Toggle(g_ui, "One-Tap Headshots (10x Damage)", uiState.oneTapHeadshots, "Multiplies headshot damage on nearby enemies by 10x");
            ui::Toggle(g_ui, "Auto-Headshot Lock-On Offset", uiState.headshotLockon, "Shifts native target lock-on point upward onto enemy heads");
            ui::Toggle(g_ui, "Target Lock Through Cover", uiState.throughCoverLock, "Allows native targeting lock-on even without line of sight");
            ui::Toggle(g_ui, "Tactical Weapon Flashlight Always On", uiState.weaponFlashlight, "Keeps your equipped weapon flashlight illuminated continuously");
            ui::Toggle(g_ui, "Rapid Fire (Bonus Rounds)", uiState.rapidFire, "Fires additional rounds while holding the trigger");
            ui::Toggle(g_ui, "Enemy Guns Fire Blanks Aura", uiState.blanksAura, "Causes nearby hostile NPC weapons to fire harmless blanks");
            ui::Toggle(g_ui, "Active Trophy System (Anti-Rocket)", uiState.trophySystem, "Automatically intercepts incoming rockets, grenades, and explosives");
            ui::Toggle(g_ui, "Return-to-Sender Projectile Shield", uiState.returnToSender, "Reverses incoming rockets and grenades back toward the attacker");
            ui::Toggle(g_ui, "Hide Held Weapon", uiState.hideWeapon, "Makes your equipped weapon model invisible");
            if (ui::Button(g_ui, "Empty Nearby Enemies Ammo", "Strip", "Strips all reserve ammunition from nearby hostile NPCs")) s_uiCmds.push_back(Cmd::StripEnemiesAmmo);
            if (ui::Button(g_ui, "Refill Current Clip", "Fill", "Tops off the magazine of your active firearm")) s_uiCmds.push_back(Cmd::RefillClip);
            if (ui::Button(g_ui, "Refill Active Weapon Ammo", "Fill", "Refills reserve ammunition for your active weapon")) s_uiCmds.push_back(Cmd::RefillActiveWpn);
            if (ui::Button(g_ui, "Refill All 33 Ammo & Throwables", "Max", "Maxes out all 33 ammo categories and throwables")) s_uiCmds.push_back(Cmd::RefillAllAmmo);
            if (ui::Button(g_ui, "Drop Held Weapon", "Drop", "Drops your currently held weapon onto the ground")) s_uiCmds.push_back(Cmd::DropHeldWeapon);
            {
                const char* attNames[kWeaponAttachCount];
                for (int i = 0; i < kWeaponAttachCount; ++i) attNames[i] = kWeaponAttachments[i].label;
                ui::Choice(g_ui, "Owned Weapon Attachment (Save)", uiState.attachIdx, attNames, kWeaponAttachCount, "Alphabetical list of attachments you own (persists in save)");
                if (ui::Button(g_ui, "Equip Owned Attachment (Save)", "Equip", "Attaches the selected owned upgrade to your active gun")) s_uiCmds.push_back(Cmd::EquipAttachment);
                if (ui::Button(g_ui, "Detach Optional Attachment (Save)", "Detach", "Removes a detachable muzzle, optic, or light upgrade")) s_uiCmds.push_back(Cmd::DetachAttachment);
            }
            {
                const char* exNames[kExplosionTypeCount];
                for (int i = 0; i < kExplosionTypeCount; ++i) exNames[i] = kExplosionTypes[i].label;
                ui::Choice(g_ui, "Explosion Type (28 Types)", uiState.explTypeIdx, exNames, kExplosionTypeCount, "Alphabetical list of explosion styles for triggers & gun");
            }
            if (ui::Button(g_ui, "Trigger Explosion Ahead", "Fire", "Detonates the selected explosion type at your aim point")) s_uiCmds.push_back(Cmd::ExplodeAhead);
            ui::EndCard(g_ui);
            ui::BeginCard(g_ui, "SPECIAL GUNS & TELEKINESIS", kSprBolt);
            {
                const char* sgNames[kSpecialGunCount];
                for (int i = 0; i < kSpecialGunCount; ++i) sgNames[i] = kSpecialGuns[i].label;
                ui::Choice(g_ui, "Active Gun Mode", uiState.specialGunMode, sgNames, kSpecialGunCount, "Alphabetical list of custom special-gun impact effects");
            }
            ui::Toggle(g_ui, "Gravity Gun (Aim Lift / Fire Launch)", uiState.gravityGun, "Aim to levitate entities; fire to hurl them away");
            ui::Toggle(g_ui, "ADS Bullet-Time (0.3x Slow-Mo)", uiState.adsBulletTime, "Slows world time to 0.3x whenever aiming down sights");
            {
                const char* vfxNames[kVfxBlastCount];
                for (int i = 0; i < kVfxBlastCount; ++i) vfxNames[i] = kVfxBlasts[i].label;
                ui::Choice(g_ui, "Custom-VFX Blast Style", uiState.vfxBlastIdx, vfxNames, kVfxBlastCount, "Selects the particle effect used by the Custom-VFX Blast Gun");
            }
            ui::SliderFloat(g_ui, "Bullet Impact VFX Scale", uiState.bulletVfxScale, 0.0f, 8.0f, 0.5f, "%.1fx", "Scales bullet spark/dust particles (0.0x boosts firefight FPS)");
            ui::Toggle(g_ui, "Armor-Piercing Engine-Buster Rounds", uiState.apEngineBuster, "Forces bullets fired at aimed vehicles to damage the engine block");
            ui::Toggle(g_ui, "Enemies Always Drop Weapons", uiState.enemiesDropWpns, "Forces nearby defeated hostiles to drop their equipped weapons");
            ui::Toggle(g_ui, "Auto-Extinguish Fire Sanctuary", uiState.fireSanctuary, "Automatically douses flames on you, your car, and within 10 meters");
            if (ui::Button(g_ui, "Mass Disarm Nearby Hostiles", "Disarm", "Makes all nearby pedestrians drop their active weapons immediately")) s_uiCmds.push_back(Cmd::MassDisarmHostiles);
            ui::InfoRow(g_ui, "Targeting", "Pure-native camera raycast + free-aim");
            ui::EndCard(g_ui);
            ui::BeginCard(g_ui, "AIM ASSIST & CROSSHAIR", kSprStar);
            ui::Toggle(g_ui, "Pure-Native Aim Assist (ADS)", uiState.aimAssist, "Smoothly assists aim toward targets while ADS (yields on turn)");
            ui::Choice(g_ui, "Aim Target Zone", uiState.aimZone, kAimZoneNames, 2, "Selects Head or Chest bone offset for aim assist");
            ui::Choice(g_ui, "Aim Target Priority", uiState.aimPriority, kAimPriorityNames, 3, "Ranks targets by closest to crosshair, nearest, or lowest HP");
            ui::Toggle(g_ui, "Ignore Allies & Bodyguards", uiState.aimIgnoreAllies, "Prevents aim assist from locking onto friends or squad");
            ui::Toggle(g_ui, "Line-of-Sight Check", uiState.aimVisCheck, "Verifies target visibility before engaging aim assist");
            ui::Choice(g_ui, "Game Targeting Mode", uiState.targetModeIdx, kTargetModeNames, 5, "Overrides the game's built-in lock-on / free-aim mode");
            ui::SliderFloat(g_ui, "Aim FOV", uiState.aimFovDeg, 3.0f, 25.0f, 1.0f, "%.0f deg", "Maximum angular cone around center screen for aim assist");
            ui::SliderFloat(g_ui, "Aim Smoothness", uiState.aimSmooth, 0.08f, 0.65f, 0.03f, "%.2f", "Blending strength per tick (lower is softer, higher is snappier)");
            ui::SliderFloat(g_ui, "Aim Max Distance", uiState.aimMaxDist, 15.0f, 150.0f, 5.0f, "%.0f m", "Maximum target acquisition range in meters");
            ui::Toggle(g_ui, "Show Aim FOV Circle", uiState.showFovCircle, "Draws a subtle reticle ring showing your aim FOV cone");
            ui::Toggle(g_ui, "Show Center Crosshair", uiState.showCrosshair, "Draws a clean tactical crosshair at screen center");
            ui::EndCard(g_ui);
            break;
        case 6:
            ui::BeginCard(g_ui, "PROTECTION & REPAIR", kSprWrench);
            ui::Toggle(g_ui, "Vehicle Invincible", uiState.vehGod, "Protects body, engine, axles, lights, and tyres from damage");
            ui::Toggle(g_ui, "Bulletproof Tyres Only", uiState.vehBulletTyres, "Prevents tyre punctures without full vehicle god mode");
            ui::Toggle(g_ui, "Infinite Vehicle Fuel", uiState.vehInfFuel, "Keeps the vehicle fuel tank topped up continuously");
            ui::Toggle(g_ui, "Disable Engine & Petrol Fires", uiState.vehNoFires, "Prevents engine bay and fuel tank ignition");
            ui::Toggle(g_ui, "No Contact / Blast Explosion", uiState.vehNoExplode, "Stops the vehicle from blowing up on heavy crashes");
            ui::Toggle(g_ui, "Auto-Skip Vehicle Hotwire", uiState.vehAutoHotwire, "Automatically unlocks and starts hotwired vehicles");
            ui::Toggle(g_ui, "Auto-Repair & Keep Clean", uiState.vehAutoFix, "Continuously repairs damage and washes off dirt");
            ui::Toggle(g_ui, "Auto-Flip Upright", uiState.vehAutoFlip, "Automatically rights your vehicle if rolled upside down");
            ui::Toggle(g_ui, "Seatbelt (No Knock-Off)", uiState.vehSeatbelt, "Prevents flying through windshields or off bikes");
            ui::Toggle(g_ui, "Anti-Missile Lock-On", uiState.vehAntiLockon, "Blocks homing missiles from locking onto your vehicle");
            ui::Toggle(g_ui, "No Engine Wear", uiState.vehNoDegrade, "Stops long-term engine degradation");
            ui::Toggle(g_ui, "Boat Never Sinks", uiState.boatNoSink, "Keeps boats buoyant and prevents taking on water");
            ui::Toggle(g_ui, "Invisible Vehicle", uiState.vehInvis, "Hides your current vehicle model from view");
            ui::Toggle(g_ui, "Ghost Vehicle (Semi-Transparent)", uiState.vehGhost, "Renders your current vehicle semi-transparent");
            if (ui::Button(g_ui, "Repair & Clean Vehicle", "Fix", "Instantly fixes all damage, deformation, and dirt")) s_uiCmds.push_back(Cmd::VehFix);
            if (ui::Button(g_ui, "Deep Repair (+Trailers & Decals)", "Fix", "Full chassis, trailer, body health, wheel, and shader dirt repair")) s_uiCmds.push_back(Cmd::VehDeepRepair);
            if (ui::Button(g_ui, "Fix Tyres & Wheels", "Fix", "Repairs burst tyres and bent wheels")) s_uiCmds.push_back(Cmd::VehFixTyres);
            if (ui::Button(g_ui, "Reset Wheels & Suspension", "Reset", "Resets wheel physics, alignment, and suspension damage")) s_uiCmds.push_back(Cmd::VehResetWheels);
            if (ui::Button(g_ui, "Wash Vehicle & Decals", "Wash", "Cleans dirt, mud, blood, and bullet decals")) s_uiCmds.push_back(Cmd::VehWash);
            if (ui::Button(g_ui, "Factory Clean Bodywork (6 Wear Mods)", "Clean", "Strips rust and wear presets for showroom finish")) s_uiCmds.push_back(Cmd::VehFactoryClean);
            if (ui::Button(g_ui, "Stealth Vehicle (Clear Stolen & Tracker)", "Clean", "Clears stolen flags and police tracker recipes")) s_uiCmds.push_back(Cmd::VehStealthClean);
            if (ui::Button(g_ui, "Install Nitro / Boost Kit", "Install", "Applies native nitrous boost recipes to current vehicle")) s_uiCmds.push_back(Cmd::VehInstallNitro);
            if (ui::Button(g_ui, "Install Bulletproof Windows", "Install", "Upgrades vehicle glass to bulletproof glazing")) s_uiCmds.push_back(Cmd::VehBulletproofWin);
            ui::EndCard(g_ui);
            ui::BeginCard(g_ui, "PAINT, MODS & LOOK", kSprCar);
            if (ui::Button(g_ui, "Cycle Official Look Preset (199 Auto-Match)", "Next", "Cycles matching Rockstar visual presets for your vehicle")) s_uiCmds.push_back(Cmd::VehNextPreset);
            if (ui::Button(g_ui, "Apply Blackout Window Tint", "Tint", "Applies dark blackout window tint recipe")) s_uiCmds.push_back(Cmd::VehBlackoutTint);
            {
                const char* modNames[kVehModPresetCount];
                for (int i = 0; i < kVehModPresetCount; ++i) modNames[i] = kVehModPresets[i].label;
                ui::Choice(g_ui, "Paint / Finish / Neon Mod", uiState.vehModIdx, modNames, kVehModPresetCount, "Alphabetical list of paint, carbon, tint, and neon mods");
                if (ui::Button(g_ui, "Apply Selected Vehicle Mod", "Apply", "Applies the chosen paint, finish, or neon recipe")) s_uiCmds.push_back(Cmd::VehApplyMod);
            }
            ui::Choice(g_ui, "Body Material Tint RGB", uiState.vehTintColor, kVehLightColorNames, 8, "Applies live shader RGB or rainbow material tint across your vehicle");
            ui::SliderFloat(g_ui, "Dirt Level (<0 default)", uiState.vehDirt, -0.1f, 1.0f, 0.1f, "%.1f", "Overrides surface dirt amount (-0.1 restores default)");
            ui::SliderFloat(g_ui, "Mud Level (<0 default)", uiState.vehMud, -0.1f, 1.0f, 0.1f, "%.1f", "Overrides mud buildup amount (-0.1 restores default)");
            ui::SliderFloat(g_ui, "Wetness / Rain Gloss (<0 def)", uiState.vehWet, -0.1f, 1.0f, 0.1f, "%.1f", "Overrides wet rain-gloss sheen on vehicle bodywork (-0.1 default)");
            ui::SliderFloat(g_ui, "Paint Wear / Rust (<0 def)", uiState.vehWear, -0.1f, 1.0f, 0.1f, "%.1f", "Overrides weathered rust and paint wear intensity (-0.1 default)");
            ui::SliderFloat(g_ui, "Vehicle Light Intensity Boost", uiState.vehLightGlow, 0.0f, 20.0f, 1.0f, "%.0fx", "Multiplies headlight, taillight, and neon emission intensity (1x default)");
            ui::Choice(g_ui, "Vehicle Light RGB Color", uiState.vehLightColor, kVehLightColorNames, 8, "Tints your vehicle's headlights and lamps with RGB or Rainbow cycle");
            if (ui::Button(g_ui, "Randomize Nearby Traffic Presets", "Style", "Applies official Rockstar look presets and finishes to nearby cars")) s_uiCmds.push_back(Cmd::VehRandomizeTraffic);
            ui::Toggle(g_ui, "Dynamic Point-Light Underglow", uiState.vehUnderglow, "Projects real-time neon underglow light beneath any vehicle");
            {
                int ugIdx = std::clamp(uiState.vehUnderglowCol - 1, 0, 6);
                if (ui::Choice(g_ui, "Underglow Color", ugIdx, kVehLightColorNames + 1, 7, "Selects static neon color or rainbow RGB cycle for underglow"))
                    uiState.vehUnderglowCol = ugIdx + 1;
            }
            ui::Toggle(g_ui, "Taxi Roof Sign Light", uiState.vehTaxiSign, "Illuminates or extinguishes the roof sign light on taxis");
            ui::Toggle(g_ui, "Hero Vehicle Force-HD Reflections", uiState.vehForceHd, "Locks highest-detail mesh and reflection LOD on your vehicle");
            ui::Toggle(g_ui, "Lowered Stance (Slammed)", uiState.vehLowered, "Drops vehicle suspension to a slammed street stance");
            ui::EndCard(g_ui);
            ui::BeginCard(g_ui, "LIGHTS, DOORS & SEATS", kSprCar);
            ui::Toggle(g_ui, "Vehicle Hood View", uiState.hoodView, "Locks camera to first-person hood view while driving");
            ui::Choice(g_ui, "Headlights Mode", uiState.vehLightMode, kHeadlightModeNames, 4, "Forces headlights off, on, or full high-beam");
            ui::Toggle(g_ui, "Interior Cabin Light", uiState.vehIntLight, "Toggles interior dome lighting inside the vehicle");
            ui::Toggle(g_ui, "Hazard Lights", uiState.vehHazards, "Toggles left and right hazard blinkers");
            ui::Toggle(g_ui, "Siren Active", uiState.vehSiren, "Turns emergency vehicle lightbar and siren on/off");
            ui::Toggle(g_ui, "Siren Without Driver", uiState.vehSirenNoDrv, "Keeps emergency sirens running after leaving vehicle");
            ui::Toggle(g_ui, "Mute Sirens", uiState.vehMuteSiren, "Keeps emergency lights flashing with silent audio");
            ui::Toggle(g_ui, "Dancing Doors (Lowrider Wave)", uiState.vehDanceDoors, "Rhythmically flaps all vehicle doors, hood, and trunk in a wave");
            if (ui::Button(g_ui, "Unlock & Clear Hotwire", "Unlock", "Unlocks vehicle doors and clears hotwire state")) s_uiCmds.push_back(Cmd::VehUnlock);
            if (ui::Button(g_ui, "Start Engine", "On", "Turns the current vehicle engine on immediately")) s_uiCmds.push_back(Cmd::VehEngineOn);
            if (ui::Button(g_ui, "Stop Engine", "Off", "Shuts off the current vehicle engine")) s_uiCmds.push_back(Cmd::VehEngineOff);
            if (ui::Button(g_ui, "Cycle Vehicle Seat", "Swap", "Moves you to the next available seat in the vehicle")) s_uiCmds.push_back(Cmd::VehCycleSeat);
            ui::Choice(g_ui, "Target Seat", uiState.vehSeatIdx, kSeatNames, 4, "Selects a specific seat index to enter");
            if (ui::Button(g_ui, "Move Into Selected Seat", "Enter", "Warps you directly into the chosen vehicle seat")) s_uiCmds.push_back(Cmd::VehEnterSeat);
            ui::SliderInt(g_ui, "Vehicle Extra ID", uiState.vehExtraIdx, 1, 12, 1, "", "Selects extra part slot 1-12 (spoilers, racks, lightbars)");
            ui::Toggle(g_ui, "Disable Selected Extra", uiState.vehExtraDisable, "Choose whether to remove (ON) or attach (OFF) the extra");
            if (ui::Button(g_ui, "Apply Vehicle Extra Toggle", "Apply", "Applies the selected extra part visibility state")) s_uiCmds.push_back(Cmd::VehToggleExtra);
            if (ui::Button(g_ui, "Open All Doors", "Open", "Swings open every door, hood, and trunk")) s_uiCmds.push_back(Cmd::VehDoorsOpen);
            if (ui::Button(g_ui, "Close All Doors", "Close", "Shuts every open door, hood, and trunk")) s_uiCmds.push_back(Cmd::VehDoorsClose);
            if (ui::Button(g_ui, "Pop All Doors Off", "Pop", "Detaches all doors, hood, and trunk from the chassis")) s_uiCmds.push_back(Cmd::VehDoorsPop);
            if (ui::Button(g_ui, "Lower Convertible Roof", "Lower", "Animates lowering the convertible soft-top or hardtop roof")) s_uiCmds.push_back(Cmd::VehRoofLower);
            if (ui::Button(g_ui, "Raise Convertible Roof", "Raise", "Animates raising the convertible roof back up")) s_uiCmds.push_back(Cmd::VehRoofRaise);
            if (ui::Button(g_ui, "Detach Trailer / Tow", "Detach", "Uncouples any attached trailer or towed vehicle")) s_uiCmds.push_back(Cmd::VehDetachTrailer);
            if (ui::Button(g_ui, "Trigger Car Alarm", "Alarm", "Sets off the vehicle's theft alarm")) s_uiCmds.push_back(Cmd::VehAlarmTrigger);
            if (ui::Button(g_ui, "Burst All Tyres", "Burst", "Pops all tyres on the current vehicle")) s_uiCmds.push_back(Cmd::VehBurstTyres);
            if (ui::Button(g_ui, "Roll Down Windows", "Down", "Lowers all side windows")) s_uiCmds.push_back(Cmd::VehWindowsDown);
            if (ui::Button(g_ui, "Roll Up Windows", "Up", "Raises all side windows")) s_uiCmds.push_back(Cmd::VehWindowsUp);
            if (ui::Button(g_ui, "Smash All Windows", "Smash", "Shatters every glass panel on the vehicle")) s_uiCmds.push_back(Cmd::VehSmashWindows);
            if (ui::Button(g_ui, "Strip All Glass Panels", "Strip", "Cleanly removes all windows and windshields without shattering")) s_uiCmds.push_back(Cmd::VehStripGlass);
            if (ui::Button(g_ui, "Warp Into Last Vehicle", "Warp", "Teleports straight back into your previous vehicle")) s_uiCmds.push_back(Cmd::VehWarpLast);
            ui::EndCard(g_ui);
            break;
        case 7:
            ui::BeginCard(g_ui, "SPEED & BOOST", kSprBolt);
            ui::Toggle(g_ui, "Horn Boost (Hold Horn)", uiState.vehHornBoost, "Accelerates your vehicle forward while holding the horn");
            ui::SliderFloat(g_ui, "Horn Boost Speed", uiState.vehHornSpd, 35.0f, 115.0f, 5.0f, "%.0f m/s", "Target speed in m/s when using Horn Boost");
            ui::Toggle(g_ui, "Vehicle Rocket Cannon (Horn)", uiState.vehRockets, "Fires forward rockets from your vehicle on horn press");
            ui::Toggle(g_ui, "Velocity Cruise Control (Steered)", uiState.vehVelCruise, "Maintains target cruise speed (auto-pauses on brake)");
            ui::SliderFloat(g_ui, "Cruise Speed Target", uiState.vehVelKmh, 40.0f, 160.0f, 10.0f, "%.0f km/h", "Target speed in km/h for Velocity Cruise Control");
            ui::Toggle(g_ui, "Autopilot (Drive to Waypoint)", uiState.vehAutopilot, "Hands driving to AI toward your active map waypoint");
            ui::Toggle(g_ui, "Chauffeur Cruise (Free-Roam Wander)", uiState.vehCruise, "Lets AI cruise aimlessly around Leonida roads");
            ui::SliderFloat(g_ui, "Autopilot Speed", uiState.vehAutoSpeed, 10.0f, 55.0f, 2.5f, "%.0f m/s", "Target cruising speed for AI Autopilot and Chauffeur");
            ui::SliderFloat(g_ui, "Engine Power Multiplier", uiState.vehPowerMult, 1.0f, 5.0f, 0.25f, "%.2fx", "Multiplies engine torque and acceleration output");
            ui::SliderFloat(g_ui, "Top Speed Bonus", uiState.vehTopSpeedPct, 0.0f, 100.0f, 5.0f, "+%.0f%%", "Increases top speed cap by percentage");
            ui::SliderFloat(g_ui, "Boost Forward Speed", uiState.vehBoostSpd, 15.0f, 120.0f, 5.0f, "%.0f m/s", "Target speed applied by Boost Forward Now");
            if (ui::Button(g_ui, "Boost Forward Now", "Boost", "Gives an instant forward velocity surge")) s_uiCmds.push_back(Cmd::VehBoost);
            if (ui::Button(g_ui, "Vehicle Super Dash (85 m/s)", "Dash", "Launches your vehicle forward at high speed")) s_uiCmds.push_back(Cmd::VehSuperDash);
            if (ui::Button(g_ui, "Vehicle Sky Launch", "Launch", "Blasts your vehicle straight into the air")) s_uiCmds.push_back(Cmd::VehSkyLaunch);
            ui::SliderFloat(g_ui, "Speed Limiter (0 = off)", uiState.vehSpeedLimit, 0.0f, 90.0f, 5.0f, "%.0f m/s", "Caps maximum vehicle speed in m/s (0 disables)");
            ui::EndCard(g_ui);
            ui::BeginCard(g_ui, "STUNTS", kSprBolt);
            if (ui::Button(g_ui, "Stunt: 360 Spin", "Spin", "Applies an instant horizontal 360-degree spin impulse")) s_uiCmds.push_back(Cmd::VehSpin360);
            if (ui::Button(g_ui, "Stunt: Barrel Roll", "Roll", "Applies a mid-air longitudinal barrel-roll impulse")) s_uiCmds.push_back(Cmd::VehBarrelRoll);
            if (ui::Button(g_ui, "Instant 180 U-Turn", "Turn", "Flips vehicle heading 180 degrees instantaneously")) s_uiCmds.push_back(Cmd::VehUTurn180);
            if (ui::Button(g_ui, "Flip Upright Now", "Flip", "Immediately sets your vehicle flat on its wheels")) s_uiCmds.push_back(Cmd::VehFlipUpright);
            if (ui::Button(g_ui, "Vehicle Hop", "Hop", "Pops your vehicle upward over obstacles")) s_uiCmds.push_back(Cmd::VehHop);
            if (ui::Button(g_ui, "Instant Stop", "Stop", "Brings your vehicle to an immediate dead stop")) s_uiCmds.push_back(Cmd::VehStop);
            ui::Choice(g_ui, "Scripted Vehicle Stunt", uiState.vehStuntIdx, kVehStuntNames, 6, "Selects a scripted burnout, J-turn, spin, or swerve stunt");
            if (ui::Button(g_ui, "Trigger Vehicle Stunt", "Stunt", "Executes the selected scripted driving stunt for 1.8 seconds")) s_uiCmds.push_back(Cmd::VehTriggerStunt);
            ui::Toggle(g_ui, "Muscle Wheelie Mode", uiState.vehWheelie, "Enables wheelie launches on supported muscle cars and bikes");
            ui::Toggle(g_ui, "Hydraulics Bounce", uiState.vehHydraulics, "Rhythmically bounces vehicle suspension");
            ui::EndCard(g_ui);
            ui::BeginCard(g_ui, "HANDLING & TRAFFIC", kSprCar);
            ui::Toggle(g_ui, "Ghost Through Traffic (No Collision)", uiState.ghostTraffic, "Phases cleanly through nearby traffic vehicles without crashing");
            ui::Toggle(g_ui, "Flaming Tires (Fire Trail)", uiState.flamingTires, "Leaves burning petrol fire trails behind your tyres while driving");
            ui::Toggle(g_ui, "Drift Mode (Reduced Tyre Grip)", uiState.vehDriftMode, "Reduces lateral tyre grip for effortless powerslides and drifts");
            ui::Choice(g_ui, "Gearbox Lock / Drift Gear", uiState.vehDriftGear, kDriftGearNames, 7, "Locks transmission into a single gear for sustained high-RPM drifts");
            ui::Toggle(g_ui, "Burnout Mode", uiState.vehBurnout, "Locks front brakes to spin rear tyres in place");
            ui::Toggle(g_ui, "Handbrake Lock", uiState.vehHandbrake, "Holds vehicle handbrake engaged continuously");
            ui::Toggle(g_ui, "Vehicle Brake Lock", uiState.vehBrakeLock, "Engages full native hydraulic brake lock on all wheels");
            ui::Toggle(g_ui, "Super Brake (ABS Dead-Stop)", uiState.vehSuperBrake, "Stops your vehicle instantaneously whenever brake or handbrake is pressed");
            ui::Toggle(g_ui, "Traffic Plow Aura (Launch Cars)", uiState.vehPlowAura, "Launches blocking traffic vehicles out of your lane while driving");
            ui::Toggle(g_ui, "Traffic Parts For You (Ghost Siren)", uiState.vehGhostSiren, "Makes ambient traffic pull aside as if you have emergency sirens on");
            ui::Toggle(g_ui, "Prop-Smashing Ram Mode", uiState.vehRamSmash, "Smashes street props and barriers cleanly at any driving speed");
            ui::Toggle(g_ui, "Arcade Slipstream Drafting", uiState.vehSlipstream, "Enables high-speed aerodynamic slipstream drafting behind traffic");
            ui::Toggle(g_ui, "Doors Never Break Off", uiState.vehNoBreakDoors, "Prevents vehicle doors, hood, and trunk from detaching in crashes");
            ui::Toggle(g_ui, "Anti-Climb Vehicle Hull", uiState.vehAntiClimb, "Prevents NPCs or players from climbing onto your vehicle roof");
            ui::Toggle(g_ui, "Keep Engine Running On Exit", uiState.vehKeepEngOn, "Leaves engine and lights on after exiting vehicle");
            ui::SliderFloat(g_ui, "Body Friction Override (<0 default)", uiState.vehGrip, -1.0f, 5.0f, 0.25f, "%.2f", "Adjusts tyre/body grip (-1.0 restores default)");
            ui::Toggle(g_ui, "Drive on Water", uiState.vehDriveWater, "Lets land vehicles skim cleanly across ocean and rivers");
            ui::Toggle(g_ui, "Vehicle Zero Gravity", uiState.vehNoGrav, "Disables gravity on your current vehicle");
            ui::SliderFloat(g_ui, "Air-Brake / Drag Multiplier", uiState.vehAirDragMult, 1.0f, 50.0f, 1.0f, "%.0fx", "Scales aerodynamic drag on your vehicle (1x normal, higher = air-brake)");
            if (ui::Button(g_ui, "Instant Vehicle Rescue (Road + Fix)", "Rescue", "Flips, repairs, and places your vehicle safely onto the nearest road")) s_uiCmds.push_back(Cmd::VehInstantRescue);
            ui::Choice(g_ui, "Emergency Lightbar Stage (ELS-Lite)", uiState.vehElsStage, kElsStageNames, 6, "Directly sets emergency vehicle lightbar flash stage 0 through 5");
            ui::Toggle(g_ui, "Impact Shockwave Bumper", uiState.vehShockBumper, "Blasts nearby cars away on high-energy bumper collisions");
            ui::Toggle(g_ui, "Untargetable & Anti-Theft Vehicle", uiState.vehUntargetable, "Stops AI from targeting or ambiently stealing your current vehicle");
            ui::Toggle(g_ui, "Auto-Unlock FM Radio in Cop Cars", uiState.vehAutoCopRadio, "Automatically unlocks civilian FM radio stations in emergency vehicles");
            if (ui::Button(g_ui, "Unlock FM Radio on This Vehicle", "Unlock", "Enables regular FM radio stations inside your current cop/EMS vehicle")) s_uiCmds.push_back(Cmd::VehUnlockCopRadio);
            if (ui::Button(g_ui, "Detonate Aimed Vehicle", "Boom", "Instantly explodes whichever vehicle you are aiming at")) s_uiCmds.push_back(Cmd::VehDetonateAimed);
            ui::EndCard(g_ui);
            ui::BeginCard(g_ui, "BOATS, AIRCRAFT & TRAINS", kSprBolt);
            ui::Toggle(g_ui, "Boat Anchor Lock", uiState.boatAnchor, "Drops anchor to keep boats stationary in water");
            ui::Toggle(g_ui, "Keep Boat Anchored While Driving", uiState.boatAnchorDrive, "Prevents boat anchor from releasing when you take the helm");
            ui::SliderFloat(g_ui, "Boat Stability Scalar (<0 def)", uiState.boatStability, -0.1f, 1.0f, 0.1f, "%.1f", "Scales boat hull stability factor from 0.1 to 1.0 (-0.1 default)");
            ui::Toggle(g_ui, "Boat Ignore Shallow Land Probes", uiState.boatLandProbeOff, "Prevents boats from beaching or stalling in shallow water");
            if (ui::Button(g_ui, "Reset Watercraft Buoyancy", "Reset", "Restores normal flotation buoyancy on submerged watercraft")) s_uiCmds.push_back(Cmd::BoatResetBuoyancy);
            ui::Toggle(g_ui, "Helicopter Flight Assist", uiState.heliFlightAssist, "Enables automatic rotor hover stabilization on helicopters");
            if (ui::Button(g_ui, "Spin Up Heli / Prop Blades", "Spin", "Spools helicopter rotors or propellers to full RPM")) s_uiCmds.push_back(Cmd::VehHeliBladesFull);
            if (ui::Button(g_ui, "Toggle Aircraft Landing Gear", "Gear", "Retracts or deploys aircraft landing gear")) s_uiCmds.push_back(Cmd::VehToggleGear);
            ui::Toggle(g_ui, "Mute Aircraft Stall Warning", uiState.vehNoStallSnd, "Silences cockpit stall and altitude alarms");
            ui::SliderFloat(g_ui, "Train Speed (<0 default)", uiState.trainSpeed, -5.0f, 80.0f, 5.0f, "%.0f m/s", "Overrides speed of trains you are riding (-5 default)");
            ui::Toggle(g_ui, "Train Stops at Stations", uiState.trainStops, "Controls whether trains halt at scheduled stations");
            ui::Toggle(g_ui, "Train Destruction Enabled", uiState.trainDestruct, "Controls whether trains can derail or be damaged");
            if (ui::Button(g_ui, "Train Leave Station Now", "Go", "Commands a stopped train to depart immediately")) s_uiCmds.push_back(Cmd::TrainLeaveStation);
            if (ui::Button(g_ui, "Blow Train Whistle", "Horn", "Sounds the locomotive horn/whistle while aboard a train")) s_uiCmds.push_back(Cmd::TrainWhistle);
            ui::SliderFloat(g_ui, "Plane VTOL Nozzle Tilt (<0 def)", uiState.vehVtolNozzle, -0.1f, 1.0f, 0.1f, "%.1f", "Controls vertical flight thruster nozzle ratio from 0.0 to 1.0 (-0.1 default)");
            ui::SliderFloat(g_ui, "Forklift Fork Height (<0 def)", uiState.vehForkHeight, -0.1f, 1.0f, 0.1f, "%.1f", "Raises or lowers forklift prongs smoothly from 0.0 to 1.0 (-0.1 default)");
            ui::Toggle(g_ui, "Boat Force-Anchor", uiState.boatForceAnchor, "Anchors watercraft in place with maximum anchor holding force");
            if (ui::Button(g_ui, "Deploy / Retract Cargobob Rope", "Rope", "Deploys or retracts the Cargobob pickup winch cable")) s_uiCmds.push_back(Cmd::VehCargobobRopeToggle);
            if (ui::Button(g_ui, "Drop Cargobob Slung Cargo", "Drop", "Detaches any vehicle or entity hanging from your Cargobob")) s_uiCmds.push_back(Cmd::VehCargobobDropCargo);
            ui::SliderFloat(g_ui, "Tow Truck Arm Height (<0 def)", uiState.vehTowArmHeight, -0.1f, 1.0f, 0.1f, "%.1f", "Adjusts tow truck crane boom elevation from 0.0 to 1.0 (-0.1 default)");
            if (ui::Button(g_ui, "Hook Nearest Vehicle / Trailer", "Hook", "Winches the closest vehicle or hitches a nearby trailer")) s_uiCmds.push_back(Cmd::VehTowHookNearest);
            if (ui::Button(g_ui, "Release Towed Vehicle / Trailer", "Drop", "Uncouples any winched car or hitched trailer immediately")) s_uiCmds.push_back(Cmd::VehTowReleaseAll);
            ui::EndCard(g_ui);
            break;
        case 8:
            ui::BeginCard(g_ui, "PHYSICS & TIME", kSprWorld);
            if (ui::Button(g_ui, "Calm World / Stop All Chaos (Panic)", "Calm", "Instantly disables all active chaos modes, clears fires, and drops wanted"))
            {
                uiState.npcRiot = false;
                uiState.gangWars = false;
                uiState.worldZeroG = false;
                uiState.worldFreeze = false;
                uiState.npcDance = false;
                uiState.tornadoVortex = false;
                uiState.repelField = false;
                uiState.meteorShower = false;
                uiState.zeusStormAura = false;
                uiState.pedGravityOrbit = false;
                uiState.vehicleMagnet = false;
                uiState.drunkCity = false;
                uiState.blanksAura = false;
                uiState.trafficChaosMode = 0;
                uiState.quicksandTraffic = false;
                uiState.piedPiperCrowd = false;
                uiState.stareDownAura = false;
                uiState.avianMode = 0;
                uiState.allPedsFlee = false;
                s_uiCmds.push_back(Cmd::WorldCalmPanic);
            }
            ui::SliderFloat(g_ui, "Game Time Scale", uiState.timeScale, 0.1f, 1.5f, 0.05f, "%.2fx", "Slows down or speeds up global world simulation speed");
            ui::Choice(g_ui, "World Gravity", uiState.gravityMode, kGravityNames, 4, "Switches global physics gravity (Normal, Low, Moon, Zero)");
            ui::SliderFloat(g_ui, "AI Melee Damage Scale", uiState.aiMeleeMult, 0.0f, 3.0f, 0.25f, "%.2fx", "Scales melee damage dealt by enemy NPCs");
            ui::Toggle(g_ui, "City Far-Lights Blackout", uiState.farBlackout, "Switches off distant city street and building lights");
            ui::Choice(g_ui, "Traffic Lights Override", uiState.trafficLightMode, kTrafficLightNames, 5, "Forces nearby traffic signals Green, Red, Amber, or Disco Cycle");
            ui::Choice(g_ui, "Local Streetlights Mode", uiState.streetlightMode, kStreetlightModeNames, 4, "Blacks out, rainbow-cycles, or overdrives nearby street lamps");
            ui::Choice(g_ui, "Traffic Chaos Mode", uiState.trafficChaosMode, kTrafficChaosNames, 6, "Applies reckless speeders, swerving, out-of-control, turbo, or eject");
            ui::Toggle(g_ui, "Quicksand Traffic (2 m/s Cap)", uiState.quicksandTraffic, "Slows all nearby traffic vehicles down to a 2 m/s crawl");
            ui::Toggle(g_ui, "Foliage & Brush Clearer Aura", uiState.foliageClearer, "Flattens grass, bushes, and ground foliage in an 18 m radius around you");
            ui::Toggle(g_ui, "Calm City (Suppress Shocking Events)", uiState.calmCity, "Keeps civilians calm by blocking panic events");
            ui::Toggle(g_ui, "Make All Random NPCs Flee", uiState.allPedsFlee, "Causes ambient pedestrians around you to run away");
            ui::EndCard(g_ui);
            ui::BeginCard(g_ui, "POPULATION", kSprHeart);
            ui::Toggle(g_ui, "Ghost Highway (Empty Roads)", uiState.ghostHighway, "Disables ambient road traffic and sidewalk spawns for open cruising");
            ui::Toggle(g_ui, "Distant Traffic LOD FPS Boost", uiState.trafficLodBoost, "Lowers mesh LOD on vehicles beyond 25 m for higher city framerates");
            ui::SliderFloat(g_ui, "Pedestrian Density", uiState.pedDensity, 0.0f, 2.0f, 0.1f, "%.1fx", "Scales ambient sidewalk and crowd spawn density");
            ui::SliderFloat(g_ui, "Traffic Density", uiState.vehDensity, 0.0f, 2.0f, 0.1f, "%.1fx", "Scales ambient road and parked vehicle spawn density");
            ui::SliderFloat(g_ui, "Parked Vehicle Density (FPS)", uiState.parkedVehDensity, 0.0f, 2.0f, 0.1f, "%.1fx", "Per-frame parked car multiplier (0.0x frees heavy city VRAM/CPU)");
            ui::SliderFloat(g_ui, "Moving Traffic Density (Live)", uiState.trafficVehDensity, 0.0f, 2.0f, 0.1f, "%.1fx", "Per-frame moving road vehicle multiplier");
            ui::SliderFloat(g_ui, "Scenario Ped Density (FPS)", uiState.scenarioPedDens, 0.0f, 2.0f, 0.1f, "%.1fx", "Per-frame ambient seated/working NPC multiplier");
            ui::Toggle(g_ui, "Random Cops", uiState.randomCops, "Enables or disables ambient police patrols");
            ui::Toggle(g_ui, "Random Trains", uiState.randomTrains, "Enables or disables ambient rail traffic");
            ui::Toggle(g_ui, "Random Boats", uiState.randomBoats, "Enables or disables ambient watercraft spawns");
            if (ui::Button(g_ui, "Instant Refill Pedestrians", "Fill", "Immediately repopulates ambient sidewalk pedestrians")) s_uiCmds.push_back(Cmd::WorldFillPeds);
            if (ui::Button(g_ui, "Instant Refill Traffic", "Fill", "Immediately repopulates ambient road traffic vehicles")) s_uiCmds.push_back(Cmd::WorldFillTraffic);
            if (ui::Button(g_ui, "Delete All Active Trains", "Clear", "Removes active spawned trains from the rail network")) s_uiCmds.push_back(Cmd::WorldDeleteTrains);
            ui::EndCard(g_ui);
            break;
        case 9:
            ui::BeginCard(g_ui, "AURAS & FIELDS", kSprStar);
            ui::Toggle(g_ui, "Tornado Vortex (Black Hole Ahead)", uiState.tornadoVortex, "Swirls nearby vehicles and NPCs into a vortex ahead");
            ui::Toggle(g_ui, "Repel Force Field (Push All Away)", uiState.repelField, "Pushes nearby vehicles and NPCs outward from you");
            ui::Toggle(g_ui, "Vehicle Magnet (Orbit + Horn Launch)", uiState.vehicleMagnet, "Orbits nearby vehicles around you; press Horn or Fire to slingshot");
            ui::Toggle(g_ui, "Ped Gravity Orbit (Floating Ring)", uiState.pedGravityOrbit, "Levitates nearby pedestrians in a zero-gravity ring around you");
            ui::Toggle(g_ui, "Smart Loot Magnet (Pull Pickups)", uiState.smartLootMagnet, "Gently pulls nearby cash, valuables, and named pickups toward you");
            ui::Toggle(g_ui, "Pacify & Hands-Up Aura", uiState.pacifyHandsUp, "Makes nearby pedestrians stop fighting and raise their hands");
            ui::Toggle(g_ui, "Drunk City Aura", uiState.drunkCity, "Makes surrounding pedestrians stumble around intoxicated");
            ui::Toggle(g_ui, "Meteor Shower (Blasts Around Player)", uiState.meteorShower, "Rains periodic explosive impacts around the area");
            ui::Toggle(g_ui, "Ice-Slide Corpses", uiState.iceCorpses, "Makes ragdolled bodies slide with near-zero friction");
            ui::Toggle(g_ui, "NPC Riot Mode (Nearby)", uiState.npcRiot, "Causes nearby pedestrians to fight each other");
            ui::Toggle(g_ui, "World Zero-Gravity Float", uiState.worldZeroG, "Floats nearby vehicles and NPCs weightlessly upward");
            ui::Toggle(g_ui, "Freeze Nearby World", uiState.worldFreeze, "Freezes surrounding NPCs and vehicles in place");
            ui::Toggle(g_ui, "NPC Dance Party", uiState.npcDance, "Streams dance animations and makes nearby NPCs dance");
            ui::Toggle(g_ui, "Glowing Hunter Tracking Trails", uiState.hunterTrails, "Adds glowing tracking footprints behind nearby NPCs and wildlife");
            ui::Toggle(g_ui, "Navmesh Crowd-Parting Bubble", uiState.navmeshBubble, "Creates a moving navmesh exclusion bubble that parts crowds around you");
            ui::Toggle(g_ui, "Tame & Peaceful Wildlife", uiState.tameWildlife, "Calms nearby predators and wild animals into peaceful unalerted states");
            ui::Toggle(g_ui, "Pied Piper Fan Crowd", uiState.piedPiperCrowd, "Makes surrounding pedestrians follow behind you like a fan club");
            ui::Toggle(g_ui, "Stare-Down Aura", uiState.stareDownAura, "Makes every nearby pedestrian stop and turn to stare at you");
            ui::Toggle(g_ui, "Police-Free Dispatch Sanctuary", uiState.policeSanctuary, "Maintains an 85 m dispatch-blocking volume around your position");
            ui::Toggle(g_ui, "Public Enemy #1 Bullseye", uiState.publicEnemyNo1, "Marks you as top-priority target for nearby hostile AI");
            ui::Toggle(g_ui, "Buoyant Floating Ragdolls", uiState.buoyantRagdolls, "Makes ragdolled pedestrians float buoyantly on water");
            ui::Toggle(g_ui, "No Pedestrian Car-Dodging", uiState.noPedCarDodge, "Stops pedestrians from diving out of the way of oncoming traffic");
            ui::Toggle(g_ui, "Bodyguard Motorcade Convoy", uiState.bgConvoyEscort, "Orders bodyguards in vehicles to aggressively escort your car");
            ui::Toggle(g_ui, "Bodyguard Aggro Decoy", uiState.bgAggroDecoy, "Draws hostile AI attention toward your recruited bodyguards first");
            ui::EndCard(g_ui);
            ui::BeginCard(g_ui, "CROWD WAVES", kSprStar);
            if (ui::Button(g_ui, "Crowd Cower Wave", "Cower", "Makes nearby pedestrians drop and cower in fear")) s_uiCmds.push_back(Cmd::WorldCowerWave);
            if (ui::Button(g_ui, "Sleep / Knockout Wave", "Sleep", "Knocks out nearby pedestrians non-lethally for 15 seconds")) s_uiCmds.push_back(Cmd::WorldSleepWave);
            if (ui::Button(g_ui, "Eject Nearby Drivers & Riders", "Eject", "Knocks nearby drivers and bikers off their vehicles")) s_uiCmds.push_back(Cmd::WorldEjectRiders);
            if (ui::Button(g_ui, "Road-Rage Chase Squad", "Chase", "Commands up to 8 nearby drivers to aggressively chase your target")) s_uiCmds.push_back(Cmd::WorldRoadRageSquad);
            if (ui::Button(g_ui, "Citizen's Arrest Chaos", "Arrest", "Pairs up nearby pedestrians to perform citizen's arrests on each other")) s_uiCmds.push_back(Cmd::WorldCitizensArrest);
            if (ui::Button(g_ui, "Crowd Hop Wave (Jump!)", "Hop", "Makes every nearby pedestrian leap into the air simultaneously")) s_uiCmds.push_back(Cmd::WorldCrowdHopWave);
            if (ui::Button(g_ui, "Wildlife Charge (Sic Animals)", "Charge", "Commands nearby animals to charge your aimed target or closest NPC")) s_uiCmds.push_back(Cmd::WorldWildlifeCharge);
            if (ui::Button(g_ui, "Mass Handcuff Nearby NPCs", "Cuff", "Places handcuffs on all nearby pedestrians within 60 meters")) s_uiCmds.push_back(Cmd::WorldMassHandcuff);
            if (ui::Button(g_ui, "Uncuff All Nearby NPCs", "Free", "Removes handcuffs from all nearby pedestrians")) s_uiCmds.push_back(Cmd::WorldMassUncuff);
            ui::Choice(g_ui, "Avian Flock Director", uiState.avianMode, kAvianModeNames, 4, "Directs nearby birds to circle overhead, dive-bomb, or scatter");
            if (ui::Button(g_ui, "Crime Boss Intimidation Wave", "Scare", "Intimidates all surrounding pedestrians within 60 meters")) s_uiCmds.push_back(Cmd::WorldIntimidateWave);
            if (ui::Button(g_ui, "Traffic Fire-Drill (All Drivers Bail)", "Bail", "Forces every nearby driver to abandon their vehicle immediately")) s_uiCmds.push_back(Cmd::WorldTrafficFireDrill);
            ui::Choice(g_ui, "Synchronized Crowd Wave", uiState.crowdWaveIdx, kCrowdWaveNames, 5, "Selects a synchronized climb, duck, dive, bark, or calm wander wave");
            if (ui::Button(g_ui, "Trigger Crowd Wave", "Wave", "Orders all nearby pedestrians or animals to perform the chosen wave")) s_uiCmds.push_back(Cmd::WorldTriggerCrowdWave);
            ui::EndCard(g_ui);
            ui::BeginCard(g_ui, "NEAREST NPC", kSprStar);
            if (ui::Button(g_ui, "Pull Nearest NPC Here", "Pull", "Yanks the closest pedestrian directly toward you")) s_uiCmds.push_back(Cmd::PullNearestNpc);
            if (ui::Button(g_ui, "Launch Nearest NPC", "Launch", "Sends the closest pedestrian flying skyward")) s_uiCmds.push_back(Cmd::LaunchNearestNpc);
            if (ui::Button(g_ui, "Explode Nearest NPC", "Blast", "Triggers an explosion at the closest pedestrian")) s_uiCmds.push_back(Cmd::ExplodeNearestNpc);
            if (ui::Button(g_ui, "Freeze / Unfreeze Nearest NPC", "Toggle", "Toggles position freeze on the closest pedestrian")) s_uiCmds.push_back(Cmd::FreezeNearestNpc);
            if (ui::Button(g_ui, "Attach Aimed Entity (Roof / Head)", "Attach", "Attaches the entity you aim at onto your head or roof")) s_uiCmds.push_back(Cmd::AttachAimedEntity);
            if (ui::Button(g_ui, "Detach All Attached Entities", "Detach", "Releases every entity attached to you or your car")) s_uiCmds.push_back(Cmd::DetachAllEntities);
            ui::EndCard(g_ui);
            ui::BeginCard(g_ui, "DESTRUCTION & CLEANUP", kSprBolt);
            if (ui::Button(g_ui, "Unanchor Nearby Street Props", "Free", "Turns static nearby props dynamic so physics blasts can fling them")) s_uiCmds.push_back(Cmd::WorldUnanchorProps);
            if (ui::Button(g_ui, "360 Explosion Ring", "Blast", "Detonates a circular ring of blasts around the player")) s_uiCmds.push_back(Cmd::ExplosionRing);
            if (ui::Button(g_ui, "Explosion Barrage Ahead", "Fire", "Fires a forward line of sequential explosions")) s_uiCmds.push_back(Cmd::ExplosionBarrage);
            if (ui::Button(g_ui, "Shockwave Blast (Hulk Slam)", "Slam", "Launches all nearby NPCs and cars outward from you")) s_uiCmds.push_back(Cmd::ShockwaveBlast);
            if (ui::Button(g_ui, "Ragdoll Wave (Nearby NPCs)", "Wave", "Knocks nearby pedestrians into physics ragdoll")) s_uiCmds.push_back(Cmd::RagdollWave);
            if (ui::Button(g_ui, "Explode Nearby Vehicles", "Boom", "Detonates vehicles within radius (excluding yours)")) s_uiCmds.push_back(Cmd::ExplodeNearbyVehs);
            if (ui::Button(g_ui, "Launch Nearby Vehicles Skyward", "Launch", "Flings surrounding vehicles straight into the air")) s_uiCmds.push_back(Cmd::LaunchNearbyVehs);
            if (ui::Button(g_ui, "Launch Nearby NPCs Skyward", "Launch", "Flings surrounding pedestrians straight into the air")) s_uiCmds.push_back(Cmd::LaunchNearbyNpcs);
            if (ui::Button(g_ui, "Eliminate Nearby NPCs", "Clear", "Neutralizes hostile or ambient NPCs in the vicinity")) s_uiCmds.push_back(Cmd::KillNearbyNpcs);
            if (ui::Button(g_ui, "Clear Nearby Area (Traffic & Debris)", "Clear", "Clears surrounding ambient vehicles, peds, and clutter")) s_uiCmds.push_back(Cmd::ClearNearbyArea);
            if (ui::Button(g_ui, "EMP Blackout Pulse (Kill Cars & Lights)", "EMP", "Kills nearby car engines, lights, sirens, radios, and street lamps")) s_uiCmds.push_back(Cmd::WorldEmpPulse);
            if (ui::Button(g_ui, "Reset Nearby Loot Containers (Re-Loot)", "Reset", "Resets nearby looted safes and containers so they can be looted again")) s_uiCmds.push_back(Cmd::WorldResetLoot);
            if (ui::Button(g_ui, "Shatter Nearby Breakable Props", "Break", "Breaks all destructible fragment props within 40 meters")) s_uiCmds.push_back(Cmd::WorldShatterProps);
            if (ui::Button(g_ui, "Repair Nearby Broken Props", "Fix", "Instantly restores shattered breakable props within 50 meters")) s_uiCmds.push_back(Cmd::WorldRepairProps);
            if (ui::Button(g_ui, "Sky-Drop Nearby Crowd (+Parachutes)", "Drop", "Lifts nearby pedestrians 120 m into the sky with open parachutes")) s_uiCmds.push_back(Cmd::WorldSkyDropCrowd);
            if (ui::Button(g_ui, "Trigger All Nearby Car Alarms", "Alarm", "Sets off theft alarms on every nearby parked and moving car")) s_uiCmds.push_back(Cmd::WorldTriggerCarAlarms);
            if (ui::Button(g_ui, "Extinguish All Nearby Fires", "Douse", "Douses all active fire sources around the player")) s_uiCmds.push_back(Cmd::ExtinguishFires);
            if (ui::Button(g_ui, "Clear Blood, Scorch & Bullet Decals", "Wash", "Removes combat decals from nearby surfaces")) s_uiCmds.push_back(Cmd::ClearDecals);
            if (ui::Button(g_ui, "Stop All Active Screen FX", "Stop", "Immediately terminates all post-process screen effects")) s_uiCmds.push_back(Cmd::StopAllFx);
            if (ui::Button(g_ui, "Sonic Glass Shatter Wave", "Glass", "Shatters glass on all nearby vehicles in a 50-meter shockwave")) s_uiCmds.push_back(Cmd::WorldSonicGlassShatter);
            if (ui::Button(g_ui, "Erase Aimed World Obstacle / Door", "Hide", "Hides an aimed locked door or prop so you can walk right through")) s_uiCmds.push_back(Cmd::WorldEraseAimedObstacle);
            if (ui::Button(g_ui, "Restore All Erased Obstacles", "Show", "Brings back every obstacle or door hidden during this session")) s_uiCmds.push_back(Cmd::WorldRestoreObstacles);
            ui::EndCard(g_ui);
            break;
        case 10:
            ui::BeginCard(g_ui, "CAMERA, FILTERS & VISUALS", kSprBolt);
            ui::Toggle(g_ui, "Native Night Vision", uiState.nightVision, "Toggles the game's built-in green night vision");
            ui::Toggle(g_ui, "Focus / Eagle-Eye Screen FX", uiState.focusFx, "Toggles Focus visual effect (boosts Entity Mask glow)");
            ui::Toggle(g_ui, "Smooth Filter Cross-Fade", uiState.smoothFilters, "Blends picture filters smoothly instead of snapping");
            {
                const char* filtNames[kFilterCount];
                for (int i = 0; i < kFilterCount; ++i) filtNames[i] = kFilters[i].label;
                ui::Choice(g_ui, "Picture Filter Look (95 Looks)", uiState.filterIdx, filtNames, kFilterCount, "Alphabetical list of 95 timecycle visual color grades");
            }
            ui::SliderFloat(g_ui, "Filter Strength", uiState.filterStr, 0.1f, 1.0f, 0.1f, "%.1f", "Adjusts opacity/intensity of the active picture filter");
            ui::Choice(g_ui, "Official Game Screen Filter", uiState.worldFxIdx, kWorldFxNames, kWorldFxCount, "Applies one of GTA VI's 16 built-in named world screen filters");
            ui::Choice(g_ui, "FPS / Visual Clarity Preset", uiState.fpsBoostPreset, kFpsPresetNames, 5, "Applies Low Grass, Low Detail FPS boost, Fullbright, or Night Boost");
            ui::Choice(g_ui, "Camera Shake", uiState.camShakeIdx, kShakeModeNames, 4, "Applies handheld, rumble, or earthquake camera shake");
            ui::Toggle(g_ui, "Force First-Person View", uiState.firstPerson, "Locks camera into first-person perspective");
            ui::Choice(g_ui, "Follow Cam Distance", uiState.followCamDist, kFollowDistNames, 4, "Overrides third-person camera distance preset");
            ui::Toggle(g_ui, "No Camera Shake", uiState.noCamShake, "Cancels explosions and recoil camera shake");
            ui::Choice(g_ui, "Gameplay Camera Rig", uiState.camRigMode, kCamRigModeNames, 4, "Runs 360 auto-orbit, front selfie cam, or classic top-down view");
            ui::Choice(g_ui, "Hard-Lock Follow Distance", uiState.hardCamDist, kFollowDistNames, 4, "Forces native follow-cam distance lock override cleanly");
            ui::Toggle(g_ui, "Auto-Clear Game Screen Grade", uiState.autoClearGrade, "Removes unwanted mission/zone tint grades when no menu filter is active");
            if (ui::Button(g_ui, "Take High-Quality Photo Snapshot", "Snap", "Captures a full-resolution in-game photo snapshot")) s_uiCmds.push_back(Cmd::TakeHighQualityPhoto);
            if (ui::Button(g_ui, "Slow-Mo Kill Cam (Aimed NPC)", "Cam", "Triggers dramatic slow-motion execute camera on your aimed NPC")) s_uiCmds.push_back(Cmd::WorldKillCamAimed);
            if (ui::Button(g_ui, "Clear Stuck Loading Spinner", "Clear", "Dismisses any stuck bottom-right loading spinner icon")) s_uiCmds.push_back(Cmd::WorldKillSpinner);
            if (ui::Button(g_ui, "Unlock Minimap Rotation", "Unlock", "Unlocks the minimap compass if stuck at a fixed angle")) s_uiCmds.push_back(Cmd::WorldUnlockMinimap);
            ui::EndCard(g_ui);
            ui::BeginCard(g_ui, "ESP, RARE ANIMALS & CHAMS", kSprWaypoint);
            ui::Choice(g_ui, "ESP Draw Mode", uiState.espDrawMode, kEspModeNames, 3, "Choose DX12 overlay, native game sprites, or both");
            ui::Choice(g_ui, "ESP Color Theme", uiState.espThemeIdx, kEspThemeNames, 4, "Switches overlay accent palette for ESP markers");
            ui::Toggle(g_ui, "Ped / NPC ESP (+ Armor)", uiState.espPeds, "Draws distance boxes and armor readouts on nearby NPCs");
            ui::Toggle(g_ui, "Vehicle ESP", uiState.espVehicles, "Draws markers, distance, and speed on nearby vehicles");
            ui::Toggle(g_ui, "Item / Object ESP (Unlooted Only)", uiState.espItems, "Highlights nearby unlooted world items (throttled for FPS)");
            ui::Toggle(g_ui, "Wildlife & Rare Animal ESP", uiState.espRareAnimals, "Highlights all 250 animal species with Legendary & Mutated callouts");
            ui::Toggle(g_ui, "ESP Entity Names (Vehicles / NPCs / Loot)", uiState.espShowNames, "Displays exact vehicle models, gangs, story NPCs, animals, and loot names");
            ui::Toggle(g_ui, "Loot ESP: Named Pickups Only", uiState.espNamedLootOnly, "Filters Item ESP to real pickups/cash/loot and hides decorative props");
            ui::Toggle(g_ui, "ESP Snaplines", uiState.espSnaplines, "Draws tactical sightlines from screen bottom to NPCs");
            ui::Toggle(g_ui, "3D Multi-Layer Faction Chams", uiState.espNativeGlow, "Applies native Entity Mask outlines color-coded by faction");
            ui::SliderFloat(g_ui, "Chams Halo Radius", uiState.chamsHaloSize, 0.05f, 0.50f, 0.05f, "%.2f", "Adjusts thickness of the 3D Entity Mask outline glow");
            ui::SliderFloat(g_ui, "ESP Max Distance", uiState.espMaxDist, 25.0f, 300.0f, 10.0f, "%.0f m", "Maximum range in meters for ESP and Chams rendering");
            ui::SliderFloat(g_ui, "ESP Sync Trim", uiState.espSyncTrim, -1.5f, 1.5f, 0.1f, "%+.1f f", "Fine-tunes ESP frame-delay alignment for DLSS Frame Gen / VSync (0.0 auto)");
            ui::EndCard(g_ui);
            break;
        case 11:
            ui::BeginCard(g_ui, "CLOCK & CALENDAR", kSprWeather);
            {
                const char* tpNames[kTimePresetCount];
                for (int i = 0; i < kTimePresetCount; ++i) tpNames[i] = kTimePresets[i].label;
                ui::Choice(g_ui, "Quick Time Preset", uiState.timePresetIdx, tpNames, kTimePresetCount, "Selects Dawn, Morning, Noon, Golden Hour, Sunset, or Midnight");
                if (ui::Button(g_ui, "Apply Selected Time Preset", "Apply", "Jumps the in-game clock to the chosen time of day")) s_uiCmds.push_back(Cmd::ApplyTimePreset);
            }
            ui::SliderInt(g_ui, "Hour", uiState.clockHour, 0, 23, 1, "h", "Sets target clock hour (0-23)");
            ui::SliderInt(g_ui, "Minute", uiState.clockMin, 0, 59, 5, "m", "Sets target clock minute (0-59)");
            if (ui::Button(g_ui, "Apply Clock Time", "Set", "Applies the selected Hour and Minute immediately")) s_uiCmds.push_back(Cmd::SetClockNow);
            ui::Toggle(g_ui, "Freeze Clock", uiState.freezeClock, "Pauses progression of the in-game time of day");
            ui::Toggle(g_ui, "Sync to System Clock", uiState.syncSysClock, "Matches the game clock to your PC local time");
            ui::Choice(g_ui, "Clock Speed", uiState.clockSpeedIdx, kClockSpeedNames, kClockSpeedCount, "Adjusts how quickly in-game minutes pass");
            if (ui::Button(g_ui, "Hour Forward (+1h)", "+1h", "Advances the world clock forward by one hour")) s_uiCmds.push_back(Cmd::HourForward);
            if (ui::Button(g_ui, "Hour Backward (-1h)", "-1h", "Rewinds the world clock backward by one hour")) s_uiCmds.push_back(Cmd::HourBack);
            {
                const char* dpNames[kDatePresetCount];
                for (int i = 0; i < kDatePresetCount; ++i) dpNames[i] = kDatePresets[i].label;
                ui::Choice(g_ui, "Calendar Date / Season", uiState.datePresetIdx, dpNames, kDatePresetCount, "Selects a seasonal calendar date preset");
                if (ui::Button(g_ui, "Apply Date Preset", "Apply", "Applies the chosen day, month, and year to the world")) s_uiCmds.push_back(Cmd::ApplyDatePreset);
            }
            ui::EndCard(g_ui);
            ui::BeginCard(g_ui, "WEATHER & OCEAN", kSprBolt);
            {
                const char* names[kWeatherCount];
                for (int i = 0; i < kWeatherCount; ++i) names[i] = kWeathers[i].label;
                if (ui::Choice(g_ui, "Weather Preset", uiState.weatherIdx, names, kWeatherCount, "Alphabetical list of all 25 Leonida weather conditions"))
                    s_uiCmds.push_back(Cmd::ApplyWeather);
            }
            if (ui::Button(g_ui, "Smooth 10s Weather Blend", "Blend", "Gradually transitions sky and lighting to selected weather over 10s")) s_uiCmds.push_back(Cmd::BlendWeatherSlow);
            if (ui::Button(g_ui, "Cycle Next Weather", "Next", "Steps through the weather list one preset at a time")) s_uiCmds.push_back(Cmd::NextWeather);
            if (ui::Button(g_ui, "Roll Random Weather", "Roll", "Instantly rolls a random valid Leonida weather preset")) s_uiCmds.push_back(Cmd::RandomWeather);
            ui::Toggle(g_ui, "Lock Weather Cycle", uiState.weatherLock, "Locks the current weather so it never changes naturally");
            if (ui::Button(g_ui, "Clear Weather Override", "Reset", "Returns weather transitions to natural dynamic control")) s_uiCmds.push_back(Cmd::ClearWeather);
            ui::Toggle(g_ui, "Zeus Storm Aura (Smite Hostiles)", uiState.zeusStormAura, "Periodically strikes nearby hostile NPCs with lightning bolts");
            ui::SliderFloat(g_ui, "Wind Speed (<0 default)", uiState.windSpeed, -1.0f, 80.0f, 1.0f, "%.0f m/s", "Overrides wind velocity in m/s (-1 restores default)");
            ui::SliderFloat(g_ui, "Rain Intensity (<0 default)", uiState.rainOverride, -0.1f, 1.0f, 0.1f, "%.1f", "Overrides precipitation density (-0.1 restores default)");
            ui::SliderFloat(g_ui, "Road Wetness (<0 default)", uiState.roadWetness, -0.1f, 1.0f, 0.1f, "%.1f", "Overrides wet-asphalt reflection level (-0.1 default)");
            ui::SliderFloat(g_ui, "Puddle Level (<0 default)", uiState.puddleLevel, -0.1f, 1.0f, 0.1f, "%.1f", "Overrides standing rainwater puddle depth (-0.1 default)");
            if (ui::Button(g_ui, "Dry Roads & Puddles Instantly", "Dry", "Instantly dries road wetness and standing puddles")) s_uiCmds.push_back(Cmd::DryRoadsNow);
            if (ui::Button(g_ui, "Force Lightning Flash", "Flash", "Triggers an instant sky lightning bolt and flash")) s_uiCmds.push_back(Cmd::ForceLightning);
            ui::Toggle(g_ui, "Calm Ocean Around Player", uiState.calmWaterZone, "Flattens rough ocean swells around your position");
            ui::SliderFloat(g_ui, "Sea Level Offset", uiState.seaLevel, -20.0f, 40.0f, 1.0f, "%.0f m", "Raises or lowers global ocean water height in meters");
            ui::SliderInt(g_ui, "Ocean Storm (Beaufort, -1 def)", uiState.oceanBeaufort, -1, 12, 1, "", "Sets Beaufort wave intensity 0-12 (-1 restores default)");
            ui::SliderFloat(g_ui, "Wave Calm Decay Rate", uiState.waveCalm, 0.1f, 10.0f, 0.5f, "%.1fx", "Higher values damp ocean wakes and chop faster (1.0x default)");
            if (uiTele.valid)
            {
                char wbuf[96];
                std::snprintf(wbuf, sizeof(wbuf), "Wind %.1f m/s | Rain %.0f%% | City %.0f%%",
                    uiTele.windSpeed, uiTele.rainLevel * 100.0f, uiTele.cityDensity * 100.0f);
                ui::InfoRow(g_ui, "Live Atmosphere", wbuf);
            }
            ui::EndCard(g_ui);
            break;
        case 12:
            ui::BeginCard(g_ui, "RADIO STUDIO", kSprRadio);
            {
                const char* stNames[32];
                int stCount = 0;
                if (!s_localStations.empty())
                {
                    stCount = (std::min)(static_cast<int>(s_localStations.size()), 32);
                    for (int i = 0; i < stCount; ++i) stNames[i] = s_localStations[i].label;
                }
                else
                {
                    stCount = (std::min)(kKnownStationCount, 32);
                    for (int i = 0; i < stCount; ++i) stNames[i] = kKnownStations[i].name;
                }
                uiState.stationIdx = std::clamp(uiState.stationIdx, 0, (std::max)(0, stCount - 1));
                ui::Choice(g_ui, "Radio Station", uiState.stationIdx, stNames, stCount, "Alphabetical list of detected Leonida radio stations");
                if (ui::Button(g_ui, "Tune Selected Station", "Tune", "Tunes your radio directly to the selected station")) s_uiCmds.push_back(Cmd::RadioTuneStation);
            }
            ui::Toggle(g_ui, "Mobile Radio (On Foot)", uiState.mobileRadio, "Lets you listen to radio stations while walking on foot");
            ui::Toggle(g_ui, "Mute Police Scanner Audio", uiState.mutePoliceScanner, "Persistently disables background police dispatch scanner chatter");
            ui::Toggle(g_ui, "Mute Nearby NPC Chatter (Aura)", uiState.muteNearbyPeds, "Continuously prevents nearby pedestrians from speaking");
            ui::SliderFloat(g_ui, "Vehicle Stereo Volume Gain", uiState.vehRadioGain, 0.0f, 1.0f, 0.05f, "%.2fx", "Adjusts vehicle radio output volume gain (0.00x to 1.00x)");
            if (ui::Button(g_ui, "Skip to Next Track", "Next", "Skips to the next song on the active radio station")) s_uiCmds.push_back(Cmd::RadioSkip);
            if (ui::Button(g_ui, "Fast-Forward Track (+30s)", "+30s", "Jumps the current radio song ahead by 30 seconds")) s_uiCmds.push_back(Cmd::RadioFastFwd);
            if (ui::Button(g_ui, "Rewind Track (-30s)", "-30s", "Seeks the active radio station track backward by 30 seconds")) s_uiCmds.push_back(Cmd::RadioRewind30s);
            if (ui::Button(g_ui, "Restart Current Track (0:00)", "0:00", "Seeks the active radio station track back to the beginning")) s_uiCmds.push_back(Cmd::RadioRestartTrack);
            if (ui::Button(g_ui, "Broadcast Station to Nearby Cars", "Sync", "Tunes all nearby traffic vehicles to your station at max volume")) s_uiCmds.push_back(Cmd::RadioBroadcastAll);
            if (ui::Button(g_ui, "Mute All Nearby Traffic Radios", "Mute", "Switches off radios on all surrounding vehicles")) s_uiCmds.push_back(Cmd::RadioMuteTraffic);
            if (ui::Button(g_ui, "Unlock All Radio Stations", "Unlock", "Unlocks every Leonida radio station for instant tuning")) s_uiCmds.push_back(Cmd::RadioUnlockAll);
            if (ui::Button(g_ui, "Silence Nearby NPC Chatter", "Quiet", "Stops active speech and ambient chatter on nearby pedestrians")) s_uiCmds.push_back(Cmd::RadioSilenceNpcs);
            if (ui::Button(g_ui, "Skip Active Scripted Dialogue", "Skip", "Immediately stops active scripted voice conversations")) s_uiCmds.push_back(Cmd::RadioSkipDialogue);
            if (ui::Button(g_ui, "Freeze Current Station", "Freeze", "Pauses the current radio station playlist progression")) s_uiCmds.push_back(Cmd::RadioFreeze);
            if (ui::Button(g_ui, "Unfreeze Current Station", "Unfreeze", "Resumes normal playback on a frozen radio station")) s_uiCmds.push_back(Cmd::RadioUnfreeze);
            if (ui::Button(g_ui, "Force Radio On", "On", "Turns the player radio system on")) s_uiCmds.push_back(Cmd::RadioOn);
            if (ui::Button(g_ui, "Force Radio Off", "Off", "Turns the player radio system off")) s_uiCmds.push_back(Cmd::RadioOff);
            if (ui::Button(g_ui, "Turn Vehicle Radio On", "On", "Powers on the radio inside your current vehicle")) s_uiCmds.push_back(Cmd::RadioVehOn);
            if (ui::Button(g_ui, "Turn Vehicle Radio Off", "Off", "Powers off the radio inside your current vehicle")) s_uiCmds.push_back(Cmd::RadioVehOff);
            {
                const char* cueNames[kMusicCueCount];
                for (int i = 0; i < kMusicCueCount; ++i) cueNames[i] = kMusicCues[i].label;
                ui::Choice(g_ui, "Dynamic Music Cue (15 Cues)", uiState.musicCueIdx, cueNames, kMusicCueCount, "Alphabetical list of GTA VI dynamic soundtrack cues");
                if (ui::Button(g_ui, "Trigger Selected Music Cue", "Play", "Prepares and plays the chosen dynamic music cue")) s_uiCmds.push_back(Cmd::RadioPlayMusicCue);
            }
            if (ui::Button(g_ui, "Stop Dynamic Music", "Stop", "Stops active mission or combat background score")) s_uiCmds.push_back(Cmd::MusicStop);
            ui::EndCard(g_ui);
            ui::BeginCard(g_ui, "POLICE SCANNER, SPEECH & HORNS", kSprStar);
            if (ui::Button(g_ui, "Scanner: Player APB Report", "Play", "Broadcasts a live police scanner dispatch report on your location")) s_uiCmds.push_back(Cmd::AudioScannerPlayer);
            if (ui::Button(g_ui, "Scanner: Vehicle APB Report", "Play", "Broadcasts a police radio APB describing your current vehicle")) s_uiCmds.push_back(Cmd::AudioScannerVehicle);
            if (ui::Button(g_ui, "Scanner: Coord Dispatch Callout", "Play", "Plays a police dispatch callout for your exact world coordinates")) s_uiCmds.push_back(Cmd::AudioScannerCoord);
            if (ui::Button(g_ui, "Scanner: Radio Dispatch Chirp", "Chirp", "Queues the Leonida police radio mic chirp audio cue")) s_uiCmds.push_back(Cmd::AudioScannerChirp);
            {
                const char* spNames[kSpeechLineCount];
                for (int i = 0; i < kSpeechLineCount; ++i) spNames[i] = kSpeechLines[i].label;
                ui::Choice(g_ui, "Ambient Voice Line", uiState.speechLineIdx, spNames, kSpeechLineCount, "Selects a greet, taunt, curse, insult, or scream voice line");
            }
            if (ui::Button(g_ui, "Speak Ambient Line Now", "Speak", "Triggers the selected ambient voice line on your character")) s_uiCmds.push_back(Cmd::AudioPlaySpeech);
            if (ui::Button(g_ui, "Stop Active Speech", "Stop", "Immediately cuts off your character's current ambient speech")) s_uiCmds.push_back(Cmd::AudioStopSpeech);
            ui::Toggle(g_ui, "Persistent Car Conversations", uiState.persistCarConv, "Prevents vehicle dialogue from cutting off when exiting a car");
            ui::Toggle(g_ui, "Mute Scripted NPC Chatter", uiState.muteScriptSpeech, "Silences scripted background dialogue on nearby pedestrians");
            ui::Toggle(g_ui, "Vehicle Horn Enabled", uiState.vehHornEnabled, "Enables or mutes the horn on your current vehicle");
            ui::EndCard(g_ui);
            ui::BeginCard(g_ui, "NOW PLAYING", kSprBolt);
            {
                char buf[96];
                char nameBuf[48];
                if (uiTele.valid && uiTele.radioStation != 0)
                {
                    FormatStationName(uiTele.radioStation, nameBuf, sizeof(nameBuf));
                    std::snprintf(buf, sizeof(buf), "%s (%s)", nameBuf, uiTele.radioActive ? "Active" : "Paused");
                    ui::InfoRow(g_ui, "Station", buf);
                    if (std::isfinite(uiTele.radioElapsed) && std::isfinite(uiTele.radioDuration) && uiTele.radioDuration > 0.5f)
                    {
                        const int el = (std::max)(0, static_cast<int>(uiTele.radioElapsed));
                        const int du = (std::max)(1, static_cast<int>(uiTele.radioDuration));
                        std::snprintf(buf, sizeof(buf), "%d:%02d / %d:%02d", el / 60, el % 60, du / 60, du % 60);
                        ui::InfoRow(g_ui, "Track Progress", buf);
                    }
                    if (uiTele.radioTrack != 0)
                    {
                        std::snprintf(buf, sizeof(buf), "0x%08X", uiTele.radioTrack);
                        ui::InfoRow(g_ui, "Track Hash", buf);
                    }
                }
                else
                {
                    ui::InfoRow(g_ui, "Radio Status", "Off / Tuning");
                }
                ui::InfoRow(g_ui, "Dynamic Music", uiTele.musicPlaying ? "Playing" : "Silent");
            }
            ui::EndCard(g_ui);
            break;
        case 13:
            ui::BeginCard(g_ui, "INPUT, DISPLAY & CONFIG", kSprSettings);
            ui::Toggle(g_ui, "Lock Game Controls While Open", uiState.lockControls, "Blocks all movement, camera, driving, combat, pause & controller inputs while open");
            ui::Toggle(g_ui, "Live Mini-HUD (Speed / FPS / Clock / HP)", uiState.showMiniHud, "Shows compact bottom-right speed, compass, time, and FPS HUD");
            ui::Toggle(g_ui, "Auto-Match Game Units & 12h/24h Clock", uiState.autoMatchUnits, "Syncs Mini-HUD MPH/KMH and 12h/24h clock to your game settings");
            ui::Toggle(g_ui, "2D Tactical Proximity Radar", uiState.showTacticalRadar, "Draws a zero-cost top-left proximity radar for nearby peds and vehicles");
            ui::Toggle(g_ui, "Top Compass Bearing Tape", uiState.showTopCompass, "Draws a sleek N/NE/E/SE/S/SW/W/NW heading tape at top center");
            ui::Toggle(g_ui, "Live Aimed Entity Inspector HUD", uiState.showAimInspector, "Shows model hash, type, HP, speed, and distance of whatever you aim at");
            ui::Toggle(g_ui, "Minimap Zoom Mode Override", uiState.minimapZoomOver, "Toggles the game's alternate minimap zoom mode cleanly");
            ui::Toggle(g_ui, "Hide Aircraft Radar Altimeter", uiState.hideAltimeter, "Hides the minimap altitude bar while flying aircraft");
            ui::Toggle(g_ui, "Hide Target Info Cards", uiState.hideInfoCards, "Hides on-screen target prompt info cards for cleaner screenshots");
            ui::Toggle(g_ui, "Movie Subtitles Enabled", uiState.movieSubtitles, "Toggles in-game movie and cutscene subtitle display");
            ui::Toggle(g_ui, "Auto-Clear Stuck Loading Spinner", uiState.autoClearSpinner, "Automatically dismisses stuck busy-spinner icons in the corner");
            if (ui::Button(g_ui, "Close All Stuck UI / Phone Apps", "Close", "Force-closes frozen phone apps or stuck full-screen UI overlays")) s_uiCmds.push_back(Cmd::HudCloseUiApps);
            if (ui::Button(g_ui, "Clear Objective Banner", "Clear", "Clears the cached mission objective prompt banner")) s_uiCmds.push_back(Cmd::HudClearObjective);
            if (ui::Button(g_ui, "Replay Objective Banner", "Show", "Re-displays the current cached mission objective prompt")) s_uiCmds.push_back(Cmd::HudReplayObjective);
            if (ui::Button(g_ui, "Force Dismiss Loading Screen", "Force", "Force-closes a stuck loading screen overlay immediately")) s_uiCmds.push_back(Cmd::HudDismissLoading);
            ui::Toggle(g_ui, "Show Live Game Blip Sprite (HUD)", uiState.liveGameSprite, "Displays a live OOTB game texture sprite in the top-right");
            if (ui::Choice(g_ui, "Extra Toggle Key", uiState.toggleKeyIdx, kToggleKeyNames, kToggleKeyCount, "Adds an optional F-key shortcut alongside Ins/F4/F8/RB+Left"))
            {
                if (g_bridge && g_bridge->setToggleKeyVk)
                    g_bridge->setToggleKeyVk(kToggleKeyVks[uiState.toggleKeyIdx]);
            }
            ui::SliderFloat(g_ui, "Menu UI Scale", uiState.uiScale, 0.80f, 1.40f, 0.05f, "%.2fx", "Scales menu text, spacing, and window size (0.80x - 1.40x)");
            ui::SliderFloat(g_ui, "Menu Position X (Left -> Right)", uiState.menuPosX, 0.0f, 100.0f, 2.0f, "%.0f%%", "Horizontal screen placement for controller/console users");
            ui::SliderFloat(g_ui, "Menu Position Y (Top -> Bottom)", uiState.menuPosY, 0.0f, 100.0f, 2.0f, "%.0f%%", "Vertical screen placement for controller/console users");
            if (ui::Button(g_ui, "Reset Menu Position (Top-Right)", "Reset", "Snaps the menu window back to the top-right corner"))
            {
                uiState.menuPosX = 100.0f;
                uiState.menuPosY = 0.0f;
                g_ui.Notify("Menu snapped to top-right");
            }
            if (ui::Button(g_ui, "Save Settings (NodMenu.ini)", "Save", "Writes current toggles, position, and Slot 1 to NodMenu.ini"))
                g_ui.Notify(SaveConfigToDisk(uiState) ? "Saved to NodMenu.ini" : "Config path unavailable");
            if (ui::Button(g_ui, "Reset All Settings to Defaults", "Reset", "Resets every menu toggle and slider to factory defaults"))
            {
                uiState = State{};
                resetDefaults = true;
                if (g_bridge && g_bridge->setToggleKeyVk) g_bridge->setToggleKeyVk(0);
                g_ui.Notify("Settings reset to defaults");
            }
            ui::EndCard(g_ui);
            ui::BeginCard(g_ui, "SCRIPTHOOK VI RUNTIME", kSprWrench);
            {
                char buf[96];
                float ms = 0.0f;
                uint32_t rw = 0, rh = 0;
                if (g_bridge && g_bridge->getPerfStats)
                    g_bridge->getPerfStats(&ms, &rw, &rh);

                ui::InfoRow(g_ui, "Author", "Made by Travers");
                std::snprintf(buf, sizeof(buf), "%u handlers resolved", shviGetNativeCount());
                ui::InfoRow(g_ui, "Native Table", buf);
                if (shviIsWorldPoolReady() && uiTele.valid)
                {
                    std::snprintf(buf, sizeof(buf), "Peds %d | Vehs %d | Objs %d | Str %d",
                        uiTele.poolPeds, uiTele.poolVehs, uiTele.poolObjs, uiTele.streamReqs);
                    ui::InfoRow(g_ui, "Live Pools", buf);
                }
                else
                {
                    ui::InfoRow(g_ui, "World Pools", shviIsWorldPoolReady() ? "Ready (Peds / Vehicles / Objects)" : "Unavailable");
                }
                std::snprintf(buf, sizeof(buf), "%llu ticks", static_cast<unsigned long long>(shviGetTickCount()));
                ui::InfoRow(g_ui, "Script Loop", buf);
                std::snprintf(buf, sizeof(buf), "%.2f ms  (%ux%u)", ms, rw, rh);
                ui::InfoRow(g_ui, "Overlay Cost", buf);
                std::snprintf(buf, sizeof(buf), "%.2f ms / tick", g_lastTickMs.load(std::memory_order_relaxed));
                ui::InfoRow(g_ui, "Script Tick Cost", buf);
                ui::InfoRow(g_ui, "Controller", input->gamepadConnected ? "Connected (RB + D-Pad Left)" : "Not detected");
            }
            if (ui::Button(g_ui, "Reload *.asi Plugins", "Reload", "Unloads and reloads all plugins from the scripts folder")) s_uiCmds.push_back(Cmd::ReloadPlugins);
            if (ui::Button(g_ui, "Unload ScriptHookVI (END)", "Unload", "Cleanly restores game state and unloads ScriptHookVI")) s_uiCmds.push_back(Cmd::UnloadRuntime);
            ui::EndCard(g_ui);
            break;
        default:
            break;
        }

        ui::EndFrame(g_ui);

        if (uiState.lockControls != origState.lockControls && g_bridge && g_bridge->setMenuOpen)
            g_bridge->setMenuOpen(uiState.lockControls ? 1 : 2);

        const bool stateChanged = resetDefaults || (std::memcmp(&uiState, &origState, sizeof(State)) != 0);
        if (stateChanged || !s_uiCmds.empty())
        {
            std::lock_guard<std::mutex> lock(g_stateMutex);
            if (stateChanged)
            {
                std::memcpy(uiState.hasSavedPos, g_state.hasSavedPos, sizeof(uiState.hasSavedPos));
                std::memcpy(uiState.savedPos, g_state.savedPos, sizeof(uiState.savedPos));
                if (!resetDefaults)
                {
                    if (g_clearAutopilotReq.exchange(false, std::memory_order_acq_rel))
                        uiState.vehAutopilot = false;
                    if (g_clearCruiseReq.exchange(false, std::memory_order_acq_rel))
                        uiState.vehCruise = false;
                    if (g_clearWeatherLockReq.exchange(false, std::memory_order_acq_rel))
                        uiState.weatherLock = false;
                }
                g_state = uiState;
            }
            for (Cmd c : s_uiCmds)
                g_cmdQueue.push_back(c);
        }
    }
}