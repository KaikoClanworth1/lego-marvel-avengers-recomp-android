// The game's extra packs. The game asks Steam about each one by its number in Steam's shop; the files are called DLC1.DAT, DLC1.HDR and so on.
// A pack counts as owned when its files are there: the app only ever gets them from Steam with an account that owns them.
#pragma once
#include <cstdio>
#include <cstdint>
struct DlcId { uint32_t id; int no; };
static const DlcId DLC_IDS[] = {{418220, 1}, {418221, 2}, {422480, 3}, {446520, 4}, {439500, 5}, {439501, 6}, {449390, 7}, {449391, 8}, {449392, 9}, {449393, 10}, {449394, 12}};
/** exists(file name) tells whether the game folder has that file. */
template<class F> static bool dlcHere(uint32_t id, F exists) { for (auto& d : DLC_IDS) if (d.id == id) { char a[24], b[24]; snprintf(a, 24, "DLC%d.DAT", d.no); snprintf(b, 24, "DLC%d.HDR", d.no); return exists(a) && exists(b); } return false; }
