// SPDX-FileCopyrightText: Copyright 2026 Eden Emulator Project
// SPDX-License-Identifier: GPL-3.0-or-later

// SPDX-License-Identifier: GPL-2.0-or-later

#include <algorithm>
#include <cstring>

#include <catch2/catch_test_macros.hpp>

#ifdef _WIN32
#include <windows.h>
#include <psapi.h>
#else
#include <unistd.h>
#endif

#include "common/host_memory.h"
#include "common/literals.h"

using Common::HostMemory;
using namespace Common::Literals;

static constexpr size_t VIRTUAL_SIZE = 1ULL << 39;
static constexpr size_t BACKING_SIZE = 4_GiB;
static constexpr auto PERMS = Common::MemoryPermission::ReadWrite;
static constexpr auto HEAP = false;

static bool MapsSingleGuestPages() {
#ifdef _WIN32
    return true;
#else
    return sysconf(_SC_PAGESIZE) == 0x1000;
#endif
}

TEST_CASE("HostMemory: Initialize and deinitialize", "[common]") {
    {
        HostMemory mem(BACKING_SIZE, VIRTUAL_SIZE);
        REQUIRE(mem.BackingBasePointer() != nullptr);
    }
    {
        HostMemory mem(BACKING_SIZE, VIRTUAL_SIZE);
        REQUIRE(mem.BackingBasePointer() != nullptr);
    }
}

TEST_CASE("HostMemory: Simple map", "[common]") {
    if (!MapsSingleGuestPages()) {
        SKIP("Host pages larger than 4 KiB only map whole host pages");
    }
    HostMemory mem(BACKING_SIZE, VIRTUAL_SIZE);
    REQUIRE(mem.BackingBasePointer() != nullptr);
    mem.Map(0x5000, 0x8000, 0x1000, PERMS, HEAP);

    volatile u8* const data = mem.VirtualBasePointer() + 0x5000;
    data[0] = 50;
    REQUIRE(data[0] == 50);
}

TEST_CASE("HostMemory: Aligned contiguous map", "[common]") {
    HostMemory mem(BACKING_SIZE, VIRTUAL_SIZE);
    REQUIRE(mem.BackingBasePointer() != nullptr);
    mem.Map(0x40000, 0x80000, 0x10000, PERMS, HEAP);

    volatile u8* const data = mem.VirtualBasePointer() + 0x40000;
    data[0] = 1;
    data[0x5fff] = 2;
    data[0xffff] = 3;
    REQUIRE(mem.BackingBasePointer()[0x80000] == 1);
    REQUIRE(mem.BackingBasePointer()[0x85fff] == 2);
    REQUIRE(mem.BackingBasePointer()[0x8ffff] == 3);
}

TEST_CASE("HostMemory: Simple mirror map", "[common]") {
    if (!MapsSingleGuestPages()) {
        SKIP("Host pages larger than 4 KiB only map whole host pages");
    }
    HostMemory mem(BACKING_SIZE, VIRTUAL_SIZE);
    REQUIRE(mem.BackingBasePointer() != nullptr);
    mem.Map(0x5000, 0x3000, 0x2000, PERMS, HEAP);
    mem.Map(0x8000, 0x4000, 0x1000, PERMS, HEAP);

    volatile u8* const mirror_a = mem.VirtualBasePointer() + 0x5000;
    volatile u8* const mirror_b = mem.VirtualBasePointer() + 0x8000;
    mirror_b[0] = 76;
    REQUIRE(mirror_a[0x1000] == 76);
}

TEST_CASE("HostMemory: Simple unmap", "[common]") {
    if (!MapsSingleGuestPages()) {
        SKIP("Host pages larger than 4 KiB only map whole host pages");
    }
    HostMemory mem(BACKING_SIZE, VIRTUAL_SIZE);
    REQUIRE(mem.BackingBasePointer() != nullptr);
    mem.Map(0x5000, 0x3000, 0x2000, PERMS, HEAP);

    volatile u8* const data = mem.VirtualBasePointer() + 0x5000;
    data[75] = 50;
    REQUIRE(data[75] == 50);

    mem.Unmap(0x5000, 0x2000, HEAP);
}

TEST_CASE("HostMemory: Simple unmap and remap", "[common]") {
    if (!MapsSingleGuestPages()) {
        SKIP("Host pages larger than 4 KiB only map whole host pages");
    }
    HostMemory mem(BACKING_SIZE, VIRTUAL_SIZE);
    REQUIRE(mem.BackingBasePointer() != nullptr);
    mem.Map(0x5000, 0x3000, 0x2000, PERMS, HEAP);

    volatile u8* const data = mem.VirtualBasePointer() + 0x5000;
    data[0] = 50;
    REQUIRE(data[0] == 50);

    mem.Unmap(0x5000, 0x2000, HEAP);

    mem.Map(0x5000, 0x3000, 0x2000, PERMS, HEAP);
    REQUIRE(data[0] == 50);

    mem.Map(0x7000, 0x2000, 0x5000, PERMS, HEAP);
    REQUIRE(data[0x3000] == 50);
}

TEST_CASE("HostMemory: Nieche allocation", "[common]") {
    HostMemory mem(BACKING_SIZE, VIRTUAL_SIZE);
    REQUIRE(mem.BackingBasePointer() != nullptr);
    mem.Map(0x0000, 0, 0x20000, PERMS, HEAP);
    mem.Unmap(0x0000, 0x4000, HEAP);
    mem.Map(0x1000, 0, 0x2000, PERMS, HEAP);
    mem.Map(0x3000, 0, 0x1000, PERMS, HEAP);
    mem.Map(0, 0, 0x1000, PERMS, HEAP);
}

TEST_CASE("HostMemory: Full unmap", "[common]") {
    HostMemory mem(BACKING_SIZE, VIRTUAL_SIZE);
    REQUIRE(mem.BackingBasePointer() != nullptr);
    mem.Map(0x8000, 0, 0x4000, PERMS, HEAP);
    mem.Unmap(0x8000, 0x4000, HEAP);
    mem.Map(0x6000, 0, 0x16000, PERMS, HEAP);
}

TEST_CASE("HostMemory: Right out of bounds unmap", "[common]") {
    HostMemory mem(BACKING_SIZE, VIRTUAL_SIZE);
    REQUIRE(mem.BackingBasePointer() != nullptr);
    mem.Map(0x0000, 0, 0x4000, PERMS, HEAP);
    mem.Unmap(0x2000, 0x4000, HEAP);
    mem.Map(0x2000, 0x80000, 0x4000, PERMS, HEAP);
}

TEST_CASE("HostMemory: Left out of bounds unmap", "[common]") {
    HostMemory mem(BACKING_SIZE, VIRTUAL_SIZE);

    mem.Map(0x8000, 0, 0x4000, PERMS, HEAP);
    mem.Unmap(0x6000, 0x4000, HEAP);
    mem.Map(0x8000, 0, 0x2000, PERMS, HEAP);
}

TEST_CASE("HostMemory: Multiple placeholder unmap", "[common]") {
    HostMemory mem(BACKING_SIZE, VIRTUAL_SIZE);
    REQUIRE(mem.BackingBasePointer() != nullptr);
    mem.Map(0x0000, 0, 0x4000, PERMS, HEAP);
    mem.Map(0x4000, 0, 0x1b000, PERMS, HEAP);
    mem.Unmap(0x3000, 0x1c000, HEAP);
    mem.Map(0x3000, 0, 0x20000, PERMS, HEAP);
}

TEST_CASE("HostMemory: Unmap between placeholders", "[common]") {
    HostMemory mem(BACKING_SIZE, VIRTUAL_SIZE);
    REQUIRE(mem.BackingBasePointer() != nullptr);
    mem.Map(0x0000, 0, 0x4000, PERMS, HEAP);
    mem.Map(0x4000, 0, 0x4000, PERMS, HEAP);
    mem.Unmap(0x2000, 0x4000, HEAP);
    mem.Map(0x2000, 0, 0x4000, PERMS, HEAP);
}

TEST_CASE("HostMemory: Unmap to origin", "[common]") {
    HostMemory mem(BACKING_SIZE, VIRTUAL_SIZE);
    REQUIRE(mem.BackingBasePointer() != nullptr);
    mem.Map(0x4000, 0, 0x4000, PERMS, HEAP);
    mem.Map(0x8000, 0, 0x4000, PERMS, HEAP);
    mem.Unmap(0x4000, 0x4000, HEAP);
    mem.Map(0, 0, 0x4000, PERMS, HEAP);
    mem.Map(0x4000, 0, 0x4000, PERMS, HEAP);
}

TEST_CASE("HostMemory: Unmap to right", "[common]") {
    HostMemory mem(BACKING_SIZE, VIRTUAL_SIZE);
    REQUIRE(mem.BackingBasePointer() != nullptr);
    mem.Map(0x4000, 0, 0x4000, PERMS, HEAP);
    mem.Map(0x8000, 0, 0x4000, PERMS, HEAP);
    mem.Unmap(0x8000, 0x4000, HEAP);
    mem.Map(0x8000, 0, 0x4000, PERMS, HEAP);
}

TEST_CASE("HostMemory: Partial right unmap check bindings", "[common]") {
    if (!MapsSingleGuestPages()) {
        SKIP("Host pages larger than 4 KiB only map whole host pages");
    }
    HostMemory mem(BACKING_SIZE, VIRTUAL_SIZE);
    REQUIRE(mem.BackingBasePointer() != nullptr);
    mem.Map(0x4000, 0x10000, 0x4000, PERMS, HEAP);

    volatile u8* const ptr = mem.VirtualBasePointer() + 0x4000;
    ptr[0x1000] = 17;

    mem.Unmap(0x6000, 0x2000, HEAP);

    REQUIRE(ptr[0x1000] == 17);
}

TEST_CASE("HostMemory: Partial left unmap check bindings", "[common]") {
    if (!MapsSingleGuestPages()) {
        SKIP("Host pages larger than 4 KiB only map whole host pages");
    }
    HostMemory mem(BACKING_SIZE, VIRTUAL_SIZE);
    REQUIRE(mem.BackingBasePointer() != nullptr);
    mem.Map(0x4000, 0x10000, 0x4000, PERMS, HEAP);

    volatile u8* const ptr = mem.VirtualBasePointer() + 0x4000;
    ptr[0x3000] = 19;
    ptr[0x3fff] = 12;

    mem.Unmap(0x4000, 0x2000, HEAP);

    REQUIRE(ptr[0x3000] == 19);
    REQUIRE(ptr[0x3fff] == 12);
}

TEST_CASE("HostMemory: Partial middle unmap check bindings", "[common]") {
    HostMemory mem(BACKING_SIZE, VIRTUAL_SIZE);
    REQUIRE(mem.BackingBasePointer() != nullptr);
    mem.Map(0x4000, 0x10000, 0x4000, PERMS, HEAP);

    volatile u8* const ptr = mem.VirtualBasePointer() + 0x4000;
    ptr[0x0000] = 19;
    ptr[0x3fff] = 12;

    mem.Unmap(0x1000, 0x2000, HEAP);

    REQUIRE(ptr[0x0000] == 19);
    REQUIRE(ptr[0x3fff] == 12);
}

TEST_CASE("HostMemory: Partial sparse middle unmap and check bindings", "[common]") {
    if (!MapsSingleGuestPages()) {
        SKIP("Host pages larger than 4 KiB only map whole host pages");
    }
    HostMemory mem(BACKING_SIZE, VIRTUAL_SIZE);
    REQUIRE(mem.BackingBasePointer() != nullptr);
    mem.Map(0x4000, 0x10000, 0x2000, PERMS, HEAP);
    mem.Map(0x6000, 0x20000, 0x2000, PERMS, HEAP);

    volatile u8* const ptr = mem.VirtualBasePointer() + 0x4000;
    ptr[0x0000] = 19;
    ptr[0x3fff] = 12;

    mem.Unmap(0x5000, 0x2000, HEAP);

    REQUIRE(ptr[0x0000] == 19);
    REQUIRE(ptr[0x3fff] == 12);
}

#ifdef _WIN32
// A partial Unmap that splits a view maps the kept parts again: their protections (the write
// traps) must survive it (ported test; credits in the commit message).
TEST_CASE("HostMemory: Partial unmap preserves the protections of both kept pieces", "[common]") {
    constexpr size_t Page = 0x1000;
    constexpr size_t VirtualOffset = 0x80000;
    constexpr size_t BackingOffset = 0x20000;
    HostMemory mem(BACKING_SIZE, VIRTUAL_SIZE);
    REQUIRE(mem.VirtualBasePointer() != nullptr);
    mem.Map(VirtualOffset, BackingOffset, 6 * Page, PERMS, HEAP);
    u8* const view = mem.VirtualBasePointer() + VirtualOffset;
    const auto protection = [view](size_t page) {
        MEMORY_BASIC_INFORMATION info{};
        REQUIRE(VirtualQuery(view + page * Page, &info, sizeof(info)) == sizeof(info));
        return info.Protect;
    };

    view[5 * Page] = 0x15;
    mem.Protect(VirtualOffset, Page, Common::MemoryPermission::Read);
    mem.Protect(VirtualOffset + 4 * Page, Page, Common::MemoryPermission{});
    mem.Protect(VirtualOffset + 5 * Page, Page, Common::MemoryPermission::Read);
    REQUIRE(protection(0) == PAGE_READONLY);
    REQUIRE(protection(4) == PAGE_NOACCESS);

    mem.Unmap(VirtualOffset + 2 * Page, 2 * Page, HEAP);

    REQUIRE(protection(0) == PAGE_READONLY);
    REQUIRE(protection(1) == PAGE_READWRITE);
    REQUIRE(protection(4) == PAGE_NOACCESS);
    REQUIRE(protection(5) == PAGE_READONLY);
    REQUIRE(view[5 * Page] == 0x15);

    mem.Protect(VirtualOffset + 4 * Page, 2 * Page, PERMS);
    REQUIRE(protection(4) == PAGE_READWRITE);
    REQUIRE(protection(5) == PAGE_READWRITE);
    view[4 * Page] = 0x24;
    REQUIRE(mem.BackingBasePointer()[BackingOffset + 4 * Page] == 0x24);
}

TEST_CASE("HostMemory: Trim zero pages keeps contents", "[common]") {
    constexpr size_t Page = 0x1000;
    HostMemory mem(BACKING_SIZE, VIRTUAL_SIZE);
    REQUIRE(mem.BackingBasePointer() != nullptr);
    mem.Map(0x10000, 0x100000, 2 * Page, PERMS, HEAP);
    // Two views next to each other: one run that VirtualUnlock can't take as a whole.
    mem.Map(0x12000, 0x200000, Page, PERMS, HEAP);
    mem.Map(0x13000, 0x300000, Page, PERMS, HEAP);
    u8* const view = mem.VirtualBasePointer() + 0x10000;
    u8* const backing = mem.BackingBasePointer();
    std::memset(view, 0, Page);
    std::memset(view + Page, 0x5a, Page);
    std::memset(view + 2 * Page, 0, 2 * Page);
    std::memset(backing + 0x400000, 0, Page);

    const auto resident = [](const void* address) {
        PSAPI_WORKING_SET_EX_INFORMATION info{};
        info.VirtualAddress = const_cast<void*>(address);
        REQUIRE(QueryWorkingSetEx(GetCurrentProcess(), &info, sizeof(info)));
        return info.VirtualAttributes.Valid != 0;
    };
    REQUIRE(resident(view));
    REQUIRE(!resident(backing + 0x100000 + Page));

    const auto [looked_at, trimmed] = mem.TrimZeroPages();
    REQUIRE(looked_at >= 5 * Page);
    REQUIRE(trimmed >= 4 * Page);
    REQUIRE(!resident(view));
    REQUIRE(!resident(view + 2 * Page));
    REQUIRE(!resident(view + 3 * Page));
    REQUIRE(!resident(backing + 0x400000));
    REQUIRE(resident(view + Page));
    REQUIRE(!resident(backing + 0x100000 + Page));

    const auto all = [](const u8* page, u8 value) {
        return std::all_of(page, page + Page, [value](u8 byte) { return byte == value; });
    };
    REQUIRE(all(view, 0));
    REQUIRE(all(view + Page, 0x5a));
    REQUIRE(all(view + 2 * Page, 0));
    REQUIRE(all(view + 3 * Page, 0));
    REQUIRE(all(backing + 0x400000, 0));
}
#endif

#ifdef _WIN32
// FRITCHII_HOSTMEM_SHARD_MIB: the guest memory is one section per 256 MiB by default (CI also runs
// these with 2 and 0). A map, a partial unmap, a protect and a cold hint across the 256 MiB
// boundary must behave as with one section.
TEST_CASE("HostMemory: Map across a guest memory section boundary", "[common]") {
    constexpr size_t Boundary = 256_MiB;
    constexpr size_t Granule = 64_KiB;
    constexpr size_t VirtualOffset = 1_GiB;
    HostMemory mem(BACKING_SIZE, VIRTUAL_SIZE);
    REQUIRE(mem.BackingBasePointer() != nullptr);
    REQUIRE(mem.VirtualBasePointer() != nullptr);
    mem.Map(VirtualOffset, Boundary - 2 * Granule, 4 * Granule, PERMS, HEAP);
    volatile u8* const view = mem.VirtualBasePointer() + VirtualOffset;
    u8* const backing = mem.BackingBasePointer() + Boundary - 2 * Granule;
    for (size_t i = 0; i < 4; ++i) {
        view[i * Granule] = static_cast<u8>(0x10 + i);
        view[i * Granule + Granule - 1] = static_cast<u8>(0x20 + i);
    }
    for (size_t i = 0; i < 4; ++i) {
        REQUIRE(backing[i * Granule] == 0x10 + i);
        REQUIRE(backing[i * Granule + Granule - 1] == 0x20 + i);
    }

    mem.Protect(VirtualOffset, 4 * Granule, Common::MemoryPermission::Read);
    const auto protection = [&](size_t granule) {
        MEMORY_BASIC_INFORMATION info{};
        REQUIRE(VirtualQuery(mem.VirtualBasePointer() + VirtualOffset + granule * Granule, &info,
                             sizeof(info)) == sizeof(info));
        return info.Protect;
    };
    for (size_t i = 0; i < 4; ++i) {
        REQUIRE(protection(i) == PAGE_READONLY);
    }
    mem.Protect(VirtualOffset, 4 * Granule, PERMS);
    for (size_t i = 0; i < 4; ++i) {
        REQUIRE(protection(i) == PAGE_READWRITE);
    }

    mem.HintCold(Boundary - 2 * Granule, 4 * Granule, VirtualOffset);
    REQUIRE(view[0] == 0x10);
    REQUIRE(view[3 * Granule] == 0x13);

    // A partial unmap across the boundary keeps both outer parts mapped and their contents.
    mem.Unmap(VirtualOffset + Granule, 2 * Granule, HEAP);
    REQUIRE(view[0] == 0x10);
    REQUIRE(view[Granule - 1] == 0x20);
    REQUIRE(view[3 * Granule] == 0x13);
    REQUIRE(view[4 * Granule - 1] == 0x23);
    MEMORY_BASIC_INFORMATION gap{};
    REQUIRE(VirtualQuery(mem.VirtualBasePointer() + VirtualOffset + Granule, &gap, sizeof(gap)) ==
            sizeof(gap));
    REQUIRE(gap.State == MEM_RESERVE);

    // Map the middle again, to other pages on both sides of the boundary.
    mem.Map(VirtualOffset + Granule, Boundary - Granule, 2 * Granule, PERMS, HEAP);
    view[Granule] = 0x31;
    view[2 * Granule] = 0x32;
    REQUIRE(mem.BackingBasePointer()[Boundary - Granule] == 0x31);
    REQUIRE(mem.BackingBasePointer()[Boundary] == 0x32);
    mem.Unmap(VirtualOffset, 4 * Granule, HEAP);
}

TEST_CASE("HostMemory: Many maps across section boundaries", "[common]") {
    constexpr size_t Granule = 64_KiB;
    HostMemory mem(BACKING_SIZE, VIRTUAL_SIZE);
    REQUIRE(mem.VirtualBasePointer() != nullptr);
    // 64 maps of 1 MiB each that straddle every 2 MiB boundary of the first 128 MiB (every
    // section boundary with FRITCHII_HOSTMEM_SHARD_MIB=2), written and read back, then unmapped
    // in a different order than they were mapped.
    constexpr size_t Count = 64;
    constexpr size_t Length = 16 * Granule;
    for (size_t i = 0; i < Count; ++i) {
        const size_t host = (i + 1) * 2_MiB - Length / 2;
        const size_t virt = 4_GiB + i * 4_MiB;
        mem.Map(virt, host, Length, PERMS, HEAP);
        volatile u8* const view = mem.VirtualBasePointer() + virt;
        view[0] = static_cast<u8>(i);
        view[Length - 1] = static_cast<u8>(i + 1);
    }
    for (size_t i = 0; i < Count; ++i) {
        const size_t host = (i + 1) * 2_MiB - Length / 2;
        REQUIRE(mem.BackingBasePointer()[host] == static_cast<u8>(i));
        REQUIRE(mem.BackingBasePointer()[host + Length - 1] == static_cast<u8>(i + 1));
    }
    for (size_t i = 0; i < Count; i += 2) {
        mem.Unmap(4_GiB + i * 4_MiB, Length, HEAP);
    }
    for (size_t i = 1; i < Count; i += 2) {
        mem.Unmap(4_GiB + i * 4_MiB, Length, HEAP);
    }
}
#endif
