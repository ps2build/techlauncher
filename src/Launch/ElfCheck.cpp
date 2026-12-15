#include "Launch/ElfCheck.h"

#include "Storage/BlockRead.h"

#include <cstdio>
#include <memory>

namespace Launch
{
    namespace
    {
        constexpr usize IDENT_SIZE = 16;
        constexpr u8 MAGIC[4] = {0x7F, 'E', 'L', 'F'};
        constexpr u8 CLASS_32 = 1;
        constexpr u8 DATA_LITTLE_ENDIAN = 1;
        constexpr u16 TYPE_EXEC = 2;
        constexpr u16 MACHINE_MIPS = 8;
        constexpr u32 SEGMENT_TYPE_LOAD = 1;
        constexpr u32 MAX_SEGMENTS = 32;

        // The loader puts a program in the main memory of the EE: from 1 MB up to 32 MB.
        constexpr u64 MEMORY_START = 0x00100000;
        constexpr u64 MEMORY_END = 0x02000000;

        // The ELF32 file header. The ident bytes are: magic (4), class, data order, version, padding.
        struct ElfHeader
        {
            u8 Ident[IDENT_SIZE];
            u16 Type;
            u16 Machine;
            u32 Version;
            u32 Entry;
            u32 SegmentOffset;
            u32 SectionOffset;
            u32 Flags;
            u16 HeaderSize;
            u16 SegmentHeaderSize;
            u16 SegmentCount;
            u16 SectionHeaderSize;
            u16 SectionCount;
            u16 SectionNameIndex;
        };

        struct SegmentHeader
        {
            u32 Type;
            u32 Offset;
            u32 VirtualAddress;
            u32 PhysicalAddress;
            u32 FileSize;
            u32 MemorySize;
            u32 Flags;
            u32 Align;
        };

        static_assert(sizeof(ElfHeader) == 52);
        static_assert(sizeof(SegmentHeader) == 32);

        struct FileCloser
        {
            void operator()(std::FILE* const file) const { std::fclose(file); }
        };

        using FilePtr = std::unique_ptr<std::FILE, FileCloser>;

        // Returns -1 if the size is not known.
        i64 SizeOfFile(std::FILE* const file)
        {
            if (std::fseek(file, 0, SEEK_END) != 0) return -1;

            return std::ftell(file);
        }

        bool ReadAt(std::FILE* const file, const u32 offset, void* const buffer, const usize size)
        {
            if (std::fseek(file, static_cast<long>(offset), SEEK_SET) != 0) return false;

            return Storage::ReadStream(file, buffer, size) == size;
        }

        ElfCheckResult CheckHeader(const ElfHeader& header)
        {
            for (usize i = 0; i < sizeof(MAGIC); i++)
            {
                if (header.Ident[i] != MAGIC[i]) return ElfCheckResult::NOT_ELF;
            }

            // Ident bytes 4 and 5 are the class and the byte order.
            if (header.Ident[4] != CLASS_32) return ElfCheckResult::NOT_32_BIT;
            if (header.Ident[5] != DATA_LITTLE_ENDIAN) return ElfCheckResult::NOT_LITTLE_ENDIAN;
            if (header.Type != TYPE_EXEC) return ElfCheckResult::NOT_EXECUTABLE;
            if (header.Machine != MACHINE_MIPS) return ElfCheckResult::NOT_MIPS;
            if (header.SegmentHeaderSize != sizeof(SegmentHeader)) return ElfCheckResult::BAD_SEGMENT_HEADER_SIZE;
            if (header.SegmentCount < 1 || header.SegmentCount > MAX_SEGMENTS) return ElfCheckResult::BAD_SEGMENT_COUNT;

            return ElfCheckResult::OK;
        }

        bool IsLoadSegment(const SegmentHeader& segment)
        {
            return segment.Type == SEGMENT_TYPE_LOAD;
        }

        // The sums use 64 bits, thus two 32-bit values cannot overflow.
        ElfCheckResult CheckSegment(const SegmentHeader& segment, const u64 fileSize)
        {
            const u64 fileEnd = static_cast<u64>(segment.Offset) + segment.FileSize;
            if (fileEnd > fileSize) return ElfCheckResult::SEGMENT_OUTSIDE_FILE;

            const u64 memoryEnd = static_cast<u64>(segment.VirtualAddress) + segment.MemorySize;
            if (segment.VirtualAddress < MEMORY_START || memoryEnd > MEMORY_END)
            {
                return ElfCheckResult::SEGMENT_OUTSIDE_MEMORY;
            }

            return ElfCheckResult::OK;
        }

        bool Contains(const SegmentHeader& segment, const u32 address)
        {
            return address >= segment.VirtualAddress &&
                   static_cast<u64>(address) < static_cast<u64>(segment.VirtualAddress) + segment.MemorySize;
        }

        ElfCheckResult CheckSegments(const SegmentHeader* const segments, const u32 count, const u32 entry,
                                     const u64 fileSize)
        {
            bool hasFileData = false;
            bool isEntryInside = false;

            for (u32 i = 0; i < count; i++)
            {
                const SegmentHeader& segment = segments[i];
                if (!IsLoadSegment(segment)) continue;

                const ElfCheckResult result = CheckSegment(segment, fileSize);
                if (result != ElfCheckResult::OK) return result;

                hasFileData = hasFileData || segment.FileSize > 0;
                isEntryInside = isEntryInside || Contains(segment, entry);
            }

            if (!hasFileData) return ElfCheckResult::NO_LOAD_SEGMENT;
            if (!isEntryInside) return ElfCheckResult::ENTRY_OUTSIDE_SEGMENTS;

            return ElfCheckResult::OK;
        }
    }

    ElfCheckResult CheckElf(const char* const path)
    {
        const FilePtr file(Storage::OpenStream(path));
        if (!file) return ElfCheckResult::FILE_MISSING;

        const i64 fileSize = SizeOfFile(file.get());
        if (fileSize < 0) return ElfCheckResult::FILE_UNREADABLE;
        if (fileSize == 0) return ElfCheckResult::FILE_EMPTY;

        ElfHeader header = {};
        if (!ReadAt(file.get(), 0, &header, sizeof(header))) return ElfCheckResult::HEADERS_TRUNCATED;

        const ElfCheckResult headerResult = CheckHeader(header);
        if (headerResult != ElfCheckResult::OK) return headerResult;

        SegmentHeader segments[MAX_SEGMENTS] = {};
        if (!ReadAt(file.get(), header.SegmentOffset, segments, header.SegmentCount * sizeof(SegmentHeader)))
        {
            return ElfCheckResult::HEADERS_TRUNCATED;
        }

        return CheckSegments(segments, header.SegmentCount, header.Entry, static_cast<u64>(fileSize));
    }

    const char* DescribeElfCheck(const ElfCheckResult result)
    {
        switch (result)
        {
        case ElfCheckResult::OK: return "The file is a valid program";
        case ElfCheckResult::FILE_MISSING: return "The file does not exist";
        case ElfCheckResult::FILE_EMPTY: return "The file is empty";
        case ElfCheckResult::FILE_UNREADABLE: return "The file size is not known";
        case ElfCheckResult::HEADERS_TRUNCATED: return "The file ends inside the headers";
        case ElfCheckResult::NOT_ELF: return "The file is not an ELF file";
        case ElfCheckResult::NOT_32_BIT: return "The ELF file is not 32-bit";
        case ElfCheckResult::NOT_LITTLE_ENDIAN: return "The ELF file is not little-endian";
        case ElfCheckResult::NOT_EXECUTABLE: return "The ELF file is not an executable";
        case ElfCheckResult::NOT_MIPS: return "The ELF file is not for MIPS";
        case ElfCheckResult::BAD_SEGMENT_HEADER_SIZE: return "The segment header size is not valid";
        case ElfCheckResult::BAD_SEGMENT_COUNT: return "The segment count is not valid";
        case ElfCheckResult::NO_LOAD_SEGMENT: return "The file has no segment with data to load";
        case ElfCheckResult::SEGMENT_OUTSIDE_FILE: return "A segment is not fully inside the file";
        case ElfCheckResult::SEGMENT_OUTSIDE_MEMORY: return "A segment is not inside the program memory";
        case ElfCheckResult::ENTRY_OUTSIDE_SEGMENTS: return "The entry point is not inside a segment";
        case ElfCheckResult::NO_DISC_PROGRAM: return "The disc has no SYSTEM.CNF with a program";
        }

        return "Unknown check result";
    }
}
