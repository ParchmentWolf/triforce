// ((Triforce) Enhancements' Cosmetics page) Link drawn for the page, from the player's own game files: young Link, or adult Link in the
// Kokiri, Goron or Zora tunic, in any of the boots, in his standing pose, in the colours asked for (link_preview.cpp). On a thread of its own: nothing here waits
#pragma once
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace link_preview {
enum Look { kChild, kAdult, kGoron, kZora, kChildGoron, kChildZora, kLooks };   // (the last two: Timeless Equipment's, fitted to him)
enum State { kLoading, kReady, kMissing };   // (kMissing: the game's files were not read)
struct Ask {
    int look = kChild, w = 0, h = 0;
    int boots = 0;                                           // (his own, the Iron Boots, the Hover Boots)
    int hands = 0;                                           // (his own, the Silver Gauntlets, the Golden ones, young Link's bracelet)
    int sword = 0, shield = 0;                               // (none; the Kokiri, the Master, Biggoron's Sword; the Deku, the Hylian, the Mirror Shield)
    bool n64 = false;                                        // (as the N64's menu had him: its stances, a big shield on young Link's back, the sword's sheath)
    float yaw = 0;                                           // (radians; 0 from the front)
    float zoom = 1, focus = 0.5f;                            // (how near, and the height of him that is brought to the middle: 0 his feet, 1 his cap)
    bool plain = false;                                      // (quicker, its edges rough: while he turns)
    int hero = 0;                                            // ((Triforce) who is played: link_parts.h HERO_*, the parts the colours are of)
    std::vector<std::pair<std::string, unsigned>> colors;    // (a part's id and its 0xrrggbb; one not in it has the game's own)
    bool operator==(const Ask&) const = default;
};
/// The picture wanted now: drawn when the one before is done, the newest alone
void want(const Ask& ask);
/// A picture finished since the last call: RGBA8, its alpha the figure's; false none
bool take(std::vector<uint8_t>* rgba, int* w, int* h);
State state(const Ask& ask);   // (of the look, the gear and the rest it asks for)
}   // namespace link_preview
