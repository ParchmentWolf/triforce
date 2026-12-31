// (Triforce, 12-31) Cards of 3.5 GB or less (2 and 3 GB cards, and RX_VK_TEST_CARD_MB=2048 on a larger one): the rules that
// size VRAM's fixed parts by a 4 to 8 GB card's needs, smaller there. After Longshot's fb771f309 and 7feb6b176, for this
// back end's own blocks: on a card playing 2 GB, 496 of the 1641 MB allowed sat free inside 128 MB image blocks.
//  - the image blocks (the textures', the render targets', the other images'): 32 MB, not 128 (RX_VK_IMAGE_BLOCK_MB over it);
//  - the render targets' pool: a twelfth of the allowance down to 96 MB under 3 GB allowed, not at least 256;
//  - no pool mirror made while VRAM is over 90% of the allowance (RX_VK_MIRROR_TIGHT's rule).
// RX_VK_SMALL_CARD=0: none of them; =1: on any card. Apart from Vulkan so that tests/test_small_card.py runs it.
#pragma once

#include <algorithm>
#include <cstdint>
#include <cstdlib>

namespace small_card {

inline constexpr uint64_t kMB = 1ull << 20;
inline constexpr uint64_t kHeapMost = 3584 * kMB, kAllowedLow = 3072 * kMB;
inline constexpr uint64_t kBlock = 32 * kMB, kTargetPoolLeastMb = 96, kTargetPoolMostMb = 256;

/// Whether the rules hold: heap is the card's device-local heap in bytes (0: not known, never on). e: RX_VK_SMALL_CARD
inline bool on(const char* e, uint64_t heap) {
    if (e && *e) return atoi(e) != 0;
    return heap && heap <= kHeapMost;
}
/// The image blocks' size: env_mb is RX_VK_IMAGE_BLOCK_MB (0: unset), else 32 MB on a small card and 128 MB on the others
inline uint64_t image_block(int env_mb, bool small) {
    if (env_mb > 0) return (uint64_t)std::max(16, env_mb) * kMB;
    return small ? kBlock : 128 * kMB;
}
/// The render targets' pool in MB on a small card under 3 GB allowed: a twelfth, 96 to 256. Otherwise (or not known): normal_mb
inline uint64_t target_pool_mb(bool small, uint64_t allowed, uint64_t normal_mb) {
    if (!small || !allowed || allowed >= kAllowedLow) return normal_mb;
    return std::clamp<uint64_t>((allowed / kMB) / 12, kTargetPoolLeastMb, kTargetPoolMostMb);
}

} // namespace small_card
