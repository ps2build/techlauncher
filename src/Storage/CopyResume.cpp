#include "Storage/CopyResume.h"

namespace Storage
{
    u32 PartialCopy::Entries() const
    {
        return Files + Folders;
    }

    bool PartialCopy::IsRemovable(const bool isBounded) const
    {
        return !isBounded || Entries() <= CLEANUP_ENTRY_LIMIT;
    }

    void FileResume::Advance(const u64 bytes)
    {
        Offset += bytes;
    }

    bool FileResume::IsOutputSizeValid(const u64 size) const
    {
        return size == Offset;
    }
}
