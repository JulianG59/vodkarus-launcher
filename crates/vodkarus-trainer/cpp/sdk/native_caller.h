#pragma once

#include "scripthook_vi.h"

#include <cstdint>
#include <cstring>
#include <type_traits>
#include <utility>

namespace shvi
{
    struct alignas(16) Guid
    {
        uint64_t lo = 0;
        uint64_t hi = 0;

        constexpr Guid() noexcept = default;
        constexpr Guid(uint64_t l, uint64_t h) noexcept : lo(l), hi(h) {}
        constexpr Guid(ShviGuid g) noexcept : lo(g.lo), hi(g.hi) {}

        constexpr bool valid() const noexcept { return lo != 0 || hi != 0; }
        constexpr explicit operator bool() const noexcept { return valid(); }
        constexpr bool operator==(const Guid& o) const noexcept { return lo == o.lo && hi == o.hi; }
        constexpr bool operator!=(const Guid& o) const noexcept { return !(*this == o); }
    };
    static_assert(sizeof(Guid) == 16 && alignof(Guid) == 16, "Guid must be 16-byte aligned");

    struct alignas(16) Vec3
    {
        float x = 0.0f;
        float y = 0.0f;
        float z = 0.0f;
        float pad = 0.0f;

        constexpr Vec3() noexcept = default;
        constexpr Vec3(float x_, float y_, float z_, float p_ = 0.0f) noexcept
            : x(x_), y(y_), z(z_), pad(p_) {}
    };
    static_assert(sizeof(Vec3) == 16 && alignof(Vec3) == 16, "Vec3 must be 16-byte aligned");

    using Hash    = uint32_t;
    using Entity  = Guid;
    using Ped     = Guid;
    using Vehicle = Guid;
    using Object  = Guid;
    using Player  = int32_t;

    constexpr uint32_t joaat(const char* s) noexcept
    {
        uint32_t h = 0;
        if (!s) return 0;
        while (*s)
        {
            char c = *s++;
            if (c >= 'A' && c <= 'Z') c = static_cast<char>(c + ('a' - 'A'));
            h += static_cast<uint8_t>(c);
            h += (h << 10);
            h ^= (h >> 6);
        }
        h += (h << 3);
        h ^= (h >> 11);
        h += (h << 15);
        return h;
    }

    namespace detail
    {
        inline void pushArg(uint64_t v) noexcept { nativePush64(v); }
        inline void pushArg(int64_t v)  noexcept { nativePush64(static_cast<uint64_t>(v)); }
        inline void pushArg(uint32_t v) noexcept { nativePush64(static_cast<uint64_t>(v)); }
        inline void pushArg(int32_t v)  noexcept { nativePush64(static_cast<uint64_t>(static_cast<uint32_t>(v))); }
        inline void pushArg(bool v)     noexcept { nativePush64(v ? 1ull : 0ull); }

        inline void pushArg(float v) noexcept
        {
            uint32_t bits = 0;
            std::memcpy(&bits, &v, sizeof(bits));
            nativePush64(static_cast<uint64_t>(bits));
        }

        inline void pushArg(double v) noexcept { pushArg(static_cast<float>(v)); }

        template <typename T>
        inline void pushArg(T* ptr) noexcept
        {
            nativePush64(reinterpret_cast<uintptr_t>(ptr));
        }

        inline void pushArg(const Guid& g) noexcept
        {
            nativePush64(g.lo);
            nativePush64(g.hi);
        }

        inline void pushArg(const Vec3& v) noexcept
        {
            uint64_t slots[2] = {};
            std::memcpy(slots, &v, sizeof(slots));
            nativePush64(slots[0]);
            nativePush64(slots[1]);
        }
    }

    template <typename Ret, typename... Args>
    inline Ret invoke(uint64_t hash, Args&&... args) noexcept
    {
        nativeInit(hash);
        (detail::pushArg(std::forward<Args>(args)), ...);
        const uint64_t* res = nativeCall();

        if constexpr (std::is_void_v<Ret>)
        {
            (void)res;
            return;
        }
        else if constexpr (std::is_same_v<Ret, bool>)
        {
            return res && ((*reinterpret_cast<const uint8_t*>(res)) != 0);
        }
        else
        {
            Ret out{};
            if (res) std::memcpy(&out, res, sizeof(Ret));
            return out;
        }
    }
}
