#pragma once
#include <algorithm>
#include <cstring>
#include "daily.h"
#include "menu.h"

constexpr size_t cardSize = 25 * 176;
struct DeckHeader {
    char magic[4];
    uint32_t count, checksum;
};
struct Entry {
    uint32_t id, checksum;
};
static_assert(sizeof(DeckHeader) == 12 && sizeof(Entry) == 8);

// Frozen identifiers and checksums for the original /svenska/07d478bd.bin,
// whose frames had no index. Never derive these from an edited dictionary.
constexpr Entry original[] = {
    {0x7abfc539,0x3a6cb222}, {0x05b60db5,0x9b22363a}, {0x0811bdc6,0x34d8bc3e},
    {0x2b9e86ae,0x683db11a}, {0x9171446c,0x5c75677b}, {0x13dfe538,0xd93101b7},
    {0x423bb3e1,0x18233f6d}, {0xe7d5e6df,0x3f36117f}, {0x81c02e22,0x52d043a9},
    {0xd95d16b2,0x1a878310}, {0xaacc82d5,0x0a050a45}, {0x7155c4c9,0x4c1f3130},
    {0x42c77973,0xd7a1d6d2}, {0x7800f697,0x3c417870}, {0xa9c867d5,0x2dc9822c},
    {0x34138966,0x7e45dc23}, {0x67e3bc61,0x46e4135a}, {0xca92c96c,0xe64225e2},
    {0x6db987eb,0xccac3adb}, {0x9dd2a81c,0x914acc81}, {0xf36cc538,0x8e1e7a61},
    {0x92606cc7,0x687d941c}, {0x8cbbbcab,0x10db1f4c}, {0x666a160e,0xb5f2d52a},
    {0x50039de4,0x8e7ea934}, {0x6513d911,0x04b0df4b}, {0xe940451f,0x301a6b55},
    {0xc142433f,0xd334f046}, {0xda83b142,0x4be5245a}, {0x032048fb,0xc2236abf},
    {0x09ce8890,0x9154157a}, {0x75f0275f,0x09fbc85e}, {0x4259b46a,0x660ac21e},
    {0xc7d78bce,0x27d270a1}, {0x1281aea5,0x36211d79}, {0xbe2f2d89,0x7cade2cf},
    {0x8814e231,0xf5dc65d6}, {0x551e6ade,0x0dd5b5c8}, {0xe344ea69,0xee516a95},
    {0xd958b10a,0x49d7339d}, {0x7eb262bc,0x660ed267}, {0x67478034,0xb2354e13},
    {0x4b64fef3,0xb0f9d409}, {0x2bcc8fea,0x85423ae8}, {0x5a9d755a,0xfed189e0},
    {0x82ddfee2,0x516fcab5}, {0xd0fa36c6,0x6a9ee3c6}, {0xd47a2a46,0x478c48e5},
    {0x33c6cef4,0x3a4ec734}, {0x26432bdc,0xc674b914}, {0xca71e6df,0x21719dde},
    {0x5781badf,0x8e70938d}, {0x3fe9db79,0xc6170d6c}, {0x68e17427,0x3e6162e5},
    {0x3162d38f,0x376cb756}, {0x160a5a11,0x1f1089a0}, {0x7cae8ffe,0xcb8847ed},
    {0x16084506,0xcac9c0c9}, {0xe2cdea70,0x5180a4aa}, {0x7684a43b,0x93e0a2c3}
};
static_assert(sizeof original == 60 * sizeof(Entry));

static inline uint32_t checksum(const void *data, size_t length) {
    const auto *p = static_cast<const uint8_t *>(data);
    uint32_t crc = UINT32_MAX;
    while (length--) {
        crc ^= *p++;
        for (int i=0; i<8; ++i) crc = (crc >> 1) ^ (crc & 1 ? 0xedb88320u : 0);
    }
    return ~crc;
}

// Keep SD transfers in small, aligned internal-RAM buffers, even for PSRAM destinations.
template<class File>
bool readBlocks(File &file, void *data, size_t length) {
    alignas(4) uint8_t block[512];
    auto *p = static_cast<uint8_t *>(data);
    while (length) {
        size_t n = std::min(length, sizeof block);
        if (file.read(block, n) != n) return false;
        memcpy(p, block, n);
        p += n;
        length -= n;
    }
    return true;
}

struct Deck {
    Entry entries[COUNT];
    uint32_t ids[COUNT];
    uint32_t count, offset;
    uint8_t groups[COUNT];
    bool levelsReady;

    template<class File>
    bool openLevels(File &file) {
        levelsReady = false;
        DeckHeader h;
        if (!readBlocks(file, &h, sizeof h) || memcmp(h.magic, "SVL1", 4) ||
            h.count != count || file.size() != sizeof h + count * sizeof(Entry)) return false;
        uint32_t crc = UINT32_MAX;
        for (unsigned i=0; i<count; ++i) {
            Entry entry;
            if (!readBlocks(file, &entry, sizeof entry) || entry.id != entries[i].id || entry.checksum > 2)
                return false;
            groups[i] = entry.checksum;
            const auto *p = reinterpret_cast<const uint8_t *>(&entry);
            for (size_t n=0; n<sizeof entry; ++n) {
                crc ^= p[n];
                for (int bit=0; bit<8; ++bit) crc = (crc >> 1) ^ (crc & 1 ? 0xedb88320u : 0);
            }
        }
        levelsReady = ~crc == h.checksum;
        return levelsReady;
    }

    LevelGroup effectiveGroup(LevelGroup group) const {
        if (levelsReady && group < RANDOM &&
            std::find(groups, groups + count, uint8_t(group)) != groups + count) return group;
        return RANDOM;
    }

    template<class File>
    bool open(File &file, bool legacy) {
        if (legacy) {
            count = 60;
            offset = 0;
            memcpy(entries, original, sizeof original);
            return file.size() == count * cardSize;
        }
        DeckHeader h;
        if (!readBlocks(file, &h, sizeof h) || memcmp(h.magic, "SVD1", 4) ||
            !h.count || h.count > COUNT) return false;
        count = h.count;
        size_t bytes = count * sizeof(Entry);
        offset = sizeof h + bytes;
        if (file.size() != offset + count * cardSize || !readBlocks(file, entries, bytes) ||
            checksum(entries, bytes) != h.checksum) return false;
        for (unsigned i=0; i<count; ++i) ids[i] = entries[i].id;
        std::sort(ids, ids + count);
        return ids[0] && std::adjacent_find(ids, ids + count) == ids + count;
    }

    template<class File>
    bool read(File &file, unsigned index, uint8_t *frame) const {
        return index < count && file.seek(offset + index * cardSize) &&
               readBlocks(file, frame, cardSize) && checksum(frame, cardSize) == entries[index].checksum;
    }
};
