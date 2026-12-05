#include "debug/StateHash.hpp"

#include <cstring>
#include <vector>

namespace
{
    // FNV-1a 64-bit: start at the offset basis, then for each byte: h = (h XOR byte) * prime.
    constexpr std::uint64_t kOffsetBasis = 14695981039346656037ull;
    constexpr std::uint64_t kPrime       = 1099511628211ull;

    struct Hasher
    {
        std::uint64_t h = kOffsetBasis;

        void addByte(std::uint8_t b)
        {
            h ^= b;
            h *= kPrime;
        }

        // Fixed little-endian byte order, so the hash does not depend on how the
        // compiler lays out memory.
        void addU32(std::uint32_t v)
        {
            for (int i = 0; i < 4; ++i) addByte(static_cast<std::uint8_t>((v >> (8 * i)) & 0xFFu));
        }

        void addInt(int v)
        {
            addU32(static_cast<std::uint32_t>(v));
        }

        // Exact bits of the float: two values that differ only in the last bit give different hashes.
        void addFloat(float f)
        {
            std::uint32_t bits = 0;
            static_assert(sizeof(bits) == sizeof(f), "float must be 32 bits");
            std::memcpy(&bits, &f, sizeof(bits));
            addU32(bits);
        }

        void addVec2(Vec2 v)
        {
            addFloat(v.x);
            addFloat(v.y);
        }

        void addBool(bool b)
        {
            addByte(b ? 1u : 0u);
        }
    };
}

namespace debug
{
    std::uint64_t hashWorld(const PhysicsWorld& world)
    {
        Hasher hs;
        const std::vector<Fruit>& fruits = world.fruits();
        hs.addInt(static_cast<int>(fruits.size()));

        // Every field of Fruit, in a fixed order. If Fruit gets a new field, add it here too.
        for (const Fruit& f : fruits) {
            hs.addInt(f.id);
            hs.addVec2(f.pos);
            hs.addVec2(f.prevPos);
            hs.addFloat(f.angle);
            hs.addFloat(f.prevAngle);
            hs.addVec2(f.accumulatedAccel);
            hs.addInt(f.tier);
            hs.addBool(f.alive);
            hs.addInt(f.age);
            hs.addFloat(f.currentRadius);
            hs.addBool(f.consumedSubStep);
            hs.addInt(f.growth);
            hs.addBool(f.touched);
        }
        return hs.h;
    }
}
