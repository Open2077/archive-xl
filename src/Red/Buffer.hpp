#pragma once

namespace Red
{
struct BufferReader
{
    virtual ~BufferReader() = 0;
    virtual uint32_t GetSize() = 0;
    virtual void sub_10(uint64_t a1) = 0;
    virtual void sub_18(uint64_t a1) = 0;
    virtual uint8_t GetType() = 0;

    // Cyberpunk 2.51 inlined the two reader constructors ArchiveXL called (2.5: BufferReader_MakeType0/1).
    // They are rebuilt here as 2.5 had them: same allocator, vtables, field copies and type 1 init.
    // As in 2.5, the new reader is written to aDst without releasing what aDst held.
    inline static void Clone(void*& aDst, void* aSrc)
    {
        constexpr auto Allocate = Core::RawFunc<
            /* addr = */ Red::AddressLib::BufferReader_Allocate,
            /* type = */ void* (*)(uint32_t aSize)>();

        constexpr auto InitType1 = Core::RawFunc<
            /* addr = */ Red::AddressLib::BufferReader_InitType1,
            /* type = */ void (*)(void* aReader, uintptr_t aSource)>();

        using VtableType0 = Core::RawPtr<Red::AddressLib::BufferReader_VtableType0, uint8_t>;
        using VtableType1 = Core::RawPtr<Red::AddressLib::BufferReader_VtableType1, uint8_t>;

        const auto source = reinterpret_cast<uintptr_t>(aSrc) + 8;

        switch (reinterpret_cast<BufferReader*>(aSrc)->GetType())
        {
        case 0:
        {
            // 0x28 bytes: vtable, shared buffer (+8 data, +0x10 ref count, incremented), three dwords.
            auto reader = reinterpret_cast<uint8_t*>(Allocate(0x28));
            *reinterpret_cast<void**>(reader) = VtableType0::Get();
            *reinterpret_cast<uint64_t*>(reader + 0x08) = *reinterpret_cast<uint64_t*>(source + 0x00);
            auto refCount = *reinterpret_cast<volatile long**>(source + 0x08);
            *reinterpret_cast<volatile long**>(reader + 0x10) = refCount;
            if (refCount)
            {
                _InterlockedIncrement(refCount);
            }
            *reinterpret_cast<uint32_t*>(reader + 0x18) = *reinterpret_cast<uint32_t*>(source + 0x10);
            *reinterpret_cast<uint32_t*>(reader + 0x1C) = *reinterpret_cast<uint32_t*>(source + 0x14);
            *reinterpret_cast<uint32_t*>(reader + 0x20) = *reinterpret_cast<uint32_t*>(source + 0x18);
            aDst = reader;
            break;
        }
        case 1:
        {
            // 0x40 bytes: vtable, 0x18 bytes copied from the source, zeroed tail, then the type 1 init
            // bracketed by the source object's virtuals +0x18 (returns a token) and +0x28 (takes it).
            using BeginFunc = uint64_t (*)(void*);
            using EndFunc = void (*)(void*, uint64_t);

            auto reader = reinterpret_cast<uint8_t*>(Allocate(0x40));
            *reinterpret_cast<void**>(reader) = VtableType1::Get();
            std::memcpy(reader + 0x08, reinterpret_cast<void*>(source), 0x18);
            std::memset(reader + 0x20, 0, 0x20);

            auto owner = *reinterpret_cast<void**>(reader + 0x08);
            auto token = (*reinterpret_cast<BeginFunc**>(owner))[0x18 / 8](owner);
            InitType1(reader, source);
            owner = *reinterpret_cast<void**>(reader + 0x08);
            (*reinterpret_cast<EndFunc**>(owner))[0x28 / 8](owner, token);
            aDst = reader;
            break;
        }
        }
    }
};
}

namespace Red
{
inline void CopyBuffer(DataBuffer& aDst, const DataBuffer& aSrc)
{
    if (aSrc.buffer.data)
    {
        aDst.buffer.Initialize(aSrc.buffer.GetAllocator(), aSrc.buffer.size, aSrc.buffer.alignment);
        std::memcpy(aDst.buffer.data, aSrc.buffer.data, aSrc.buffer.size);
    }
}

inline void CopyBuffer(DeferredDataBuffer& aDst, const DeferredDataBuffer& aSrc)
{
    if (aSrc.unk30)
    {
        Red::BufferReader::Clone(aDst.unk30, aSrc.unk30);
    }
}
}
