#include "Storage/AppCacheFormat.h"

#include "Core/Crc32.h"

#include <algorithm>
#include <cstring>

namespace Storage
{
    namespace
    {
        constexpr char MAGIC[8] = {'P', 'S', '2', 'L', 'C', 'A', 'C', 'H'};
        constexpr usize CRC_OFFSET = 24;
        constexpr usize VOLUME_HEADER_BYTES = 40;
        constexpr usize ENTRY_BYTES = 24;

        u16 ReadU16(const u8* const data)
        {
            return static_cast<u16>(data[0] | (data[1] << 8));
        }

        u32 ReadU32(const u8* const data)
        {
            return static_cast<u32>(data[0]) | (static_cast<u32>(data[1]) << 8) | (static_cast<u32>(data[2]) << 16) |
                   (static_cast<u32>(data[3]) << 24);
        }

        void WriteU16(u8* const data, const u16 value)
        {
            data[0] = static_cast<u8>(value);
            data[1] = static_cast<u8>(value >> 8);
        }

        void WriteU32(u8* const data, const u32 value)
        {
            for (u32 i = 0; i < 4; i++) data[i] = static_cast<u8>(value >> (i * 8));
        }

        usize TextBytesOf(const AppList& apps)
        {
            usize bytes = 0;
            for (usize i = 0; i < apps.Count(); i++)
            {
                const AppEntry entry = apps.At(i);
                bytes += entry.Path.size() + entry.Name.size();
            }

            return bytes;
        }

        usize BlockBytesOf(const CacheVolume& volume)
        {
            return VOLUME_HEADER_BYTES + ENTRY_BYTES * volume.Apps.Count() + TextBytesOf(volume.Apps);
        }

        u32 ChecksumOf(const std::span<const u8> bytes)
        {
            u32 crc = Core::CRC32_START;
            crc = Core::UpdateCrc32(crc, bytes.first(CRC_OFFSET));

            const u8 zeros[4] = {};
            crc = Core::UpdateCrc32(crc, zeros);
            crc = Core::UpdateCrc32(crc, bytes.subspan(CRC_OFFSET + 4));
            return Core::FinishCrc32(crc);
        }

        void EncodeEntries(const AppList& apps, u8* const entries, u8* const text)
        {
            u32 textOffset = 0;
            for (usize i = 0; i < apps.Count(); i++)
            {
                const AppEntry entry = apps.At(i);
                u8* const out = entries + i * ENTRY_BYTES;

                std::memcpy(text + textOffset, entry.Path.data(), entry.Path.size());
                WriteU32(out + 0, textOffset);
                textOffset += static_cast<u32>(entry.Path.size());

                std::memcpy(text + textOffset, entry.Name.data(), entry.Name.size());
                WriteU32(out + 4, textOffset);
                textOffset += static_cast<u32>(entry.Name.size());

                WriteU32(out + 8, entry.Size);
                WriteU32(out + 12, entry.Modified);
                WriteU16(out + 16, static_cast<u16>(entry.Path.size()));
                WriteU16(out + 18, static_cast<u16>(entry.Name.size()));
                WriteU16(out + 20, static_cast<u16>(entry.Flags & APP_PERSISTENT_FLAGS));
                WriteU16(out + 22, 0);
            }
        }

        void EncodeVolume(const CacheVolume& volume, u8* const out)
        {
            const usize count = volume.Apps.Count();
            const usize textBytes = TextBytesOf(volume.Apps);

            out[0] = static_cast<u8>(volume.Identity.Kind);
            out[1] = volume.Identity.Port;
            WriteU16(out + 2, 0);
            WriteU32(out + 4, volume.Identity.Serial);
            WriteU32(out + 8, volume.Identity.Sectors);
            WriteU32(out + 12, volume.Identity.Fingerprint);
            WriteU32(out + 16, volume.Generation);
            WriteU32(out + 20, volume.LastSeen);
            WriteU32(out + 24, static_cast<u32>(count));
            WriteU32(out + 28, static_cast<u32>(textBytes));
            WriteU32(out + 32, static_cast<u32>(BlockBytesOf(volume)));
            WriteU32(out + 36, 0);

            u8* const entries = out + VOLUME_HEADER_BYTES;
            EncodeEntries(volume.Apps, entries, entries + ENTRY_BYTES * count);
        }

        bool IsKnownKind(const u8 kind)
        {
            return kind == static_cast<u8>(VolumeKind::MEMORY_CARD) || kind == static_cast<u8>(VolumeKind::FAT);
        }

        bool HasNoZero(const std::string_view text)
        {
            return text.find('\0') == std::string_view::npos;
        }

        // `text` is the text of the block. The offsets and lengths are checked in 64 bits, thus they cannot overflow.
        bool DecodeEntry(const u8* const in, const std::span<const u8> text, const DeviceId device, AppList& apps)
        {
            const u64 pathOffset = ReadU32(in + 0);
            const u64 nameOffset = ReadU32(in + 4);
            const u16 pathLength = ReadU16(in + 16);
            const u16 nameLength = ReadU16(in + 18);
            const u16 flags = ReadU16(in + 20);

            if (pathLength == 0 || pathLength > MAX_APP_PATH || nameLength > MAX_APP_NAME) return false;
            if (pathOffset + pathLength > text.size() || nameOffset + nameLength > text.size()) return false;
            if ((flags & ~APP_PERSISTENT_FLAGS) != 0 || ReadU16(in + 22) != 0) return false;

            AppEntry entry;
            entry.Path = {reinterpret_cast<const char*>(text.data()) + pathOffset, pathLength};
            entry.Name = {reinterpret_cast<const char*>(text.data()) + nameOffset, nameLength};
            entry.Size = ReadU32(in + 8);
            entry.Modified = ReadU32(in + 12);
            entry.Flags = flags;
            entry.Device = device;

            return HasNoZero(entry.Path) && HasNoZero(entry.Name) && apps.Add(entry);
        }

        CacheDecode DecodeVolume(const std::span<const u8> block, CacheVolume& volume)
        {
            const u8* const in = block.data();
            const u64 count = ReadU32(in + 24);
            const u64 textBytes = ReadU32(in + 28);

            if (!IsKnownKind(in[0]) || ReadU16(in + 2) != 0 || ReadU32(in + 36) != 0) return CacheDecode::BAD_VOLUME;
            if (count > MAX_APPS_PER_VOLUME) return CacheDecode::BAD_VOLUME;
            if (VOLUME_HEADER_BYTES + ENTRY_BYTES * count + textBytes != block.size()) return CacheDecode::BAD_VOLUME;

            volume.Identity.Kind = static_cast<VolumeKind>(in[0]);
            volume.Identity.Port = in[1];
            volume.Identity.Serial = ReadU32(in + 4);
            volume.Identity.Sectors = ReadU32(in + 8);
            volume.Identity.Fingerprint = ReadU32(in + 12);
            volume.Generation = ReadU32(in + 16);
            volume.LastSeen = ReadU32(in + 20);

            const u8* const entries = in + VOLUME_HEADER_BYTES;
            const std::span<const u8> text = block.subspan(VOLUME_HEADER_BYTES + ENTRY_BYTES * count);

            for (u64 i = 0; i < count; i++)
            {
                if (!DecodeEntry(entries + i * ENTRY_BYTES, text, DeviceId::MEMORY_CARD_1, volume.Apps))
                {
                    return CacheDecode::BAD_ENTRY;
                }
            }

            return CacheDecode::OK;
        }

        CacheDecode DecodeHeader(const std::span<const u8> bytes, u32& volumeCount, u32& sequence)
        {
            if (bytes.size() < CACHE_HEADER_BYTES) return CacheDecode::TOO_SHORT;
            if (bytes.size() > MAX_CACHE_BYTES) return CacheDecode::TOO_LARGE;
            if (std::memcmp(bytes.data(), MAGIC, sizeof(MAGIC)) != 0) return CacheDecode::BAD_MAGIC;

            const u8* const in = bytes.data();
            if (ReadU16(in + 8) != CACHE_VERSION) return CacheDecode::BAD_VERSION;
            if (ReadU16(in + 10) != CACHE_HEADER_BYTES || ReadU32(in + 16) != bytes.size()) return CacheDecode::BAD_SIZE;
            if (ReadU32(in + 28) != 0) return CacheDecode::BAD_SIZE;
            if (ReadU32(in + CRC_OFFSET) != ChecksumOf(bytes)) return CacheDecode::BAD_CHECKSUM;

            volumeCount = ReadU32(in + 12);
            sequence = ReadU32(in + 20);
            return volumeCount <= MAX_CACHE_VOLUMES ? CacheDecode::OK : CacheDecode::BAD_VOLUME;
        }

        CacheDecode DecodeVolumes(const std::span<const u8> bytes, const u32 volumeCount, CacheImage& image)
        {
            usize position = CACHE_HEADER_BYTES;

            for (u32 i = 0; i < volumeCount; i++)
            {
                if (bytes.size() - position < VOLUME_HEADER_BYTES) return CacheDecode::BAD_VOLUME;

                const usize blockBytes = ReadU32(bytes.data() + position + 32);
                if (blockBytes < VOLUME_HEADER_BYTES || blockBytes > bytes.size() - position) return CacheDecode::BAD_VOLUME;

                const CacheDecode result = DecodeVolume(bytes.subspan(position, blockBytes), image.Volumes[i]);
                if (result != CacheDecode::OK) return result;

                image.Count++;
                position += blockBytes;
            }

            return position == bytes.size() ? CacheDecode::OK : CacheDecode::BAD_SIZE;
        }

        void ClearImage(CacheImage& image)
        {
            for (CacheVolume& volume : image.Volumes) volume = CacheVolume();

            image.Sequence = 0;
            image.Count = 0;
        }
    }

    usize EncodedCacheSize(const CacheImage& image)
    {
        usize bytes = CACHE_HEADER_BYTES;
        for (usize i = 0; i < image.Count; i++) bytes += BlockBytesOf(image.Volumes[i]);

        return bytes;
    }

    bool EncodeCache(const CacheImage& image, const std::span<u8> bytes)
    {
        const usize total = EncodedCacheSize(image);
        if (bytes.size() < total || image.Count > MAX_CACHE_VOLUMES) return false;

        u8* const out = bytes.data();
        std::memset(out, 0, CACHE_HEADER_BYTES);
        std::memcpy(out, MAGIC, sizeof(MAGIC));
        WriteU16(out + 8, CACHE_VERSION);
        WriteU16(out + 10, CACHE_HEADER_BYTES);
        WriteU32(out + 12, static_cast<u32>(image.Count));
        WriteU32(out + 16, static_cast<u32>(total));
        WriteU32(out + 20, image.Sequence);

        usize position = CACHE_HEADER_BYTES;
        for (usize i = 0; i < image.Count; i++)
        {
            EncodeVolume(image.Volumes[i], out + position);
            position += BlockBytesOf(image.Volumes[i]);
        }

        WriteU32(out + CRC_OFFSET, ChecksumOf(bytes.first(total)));
        return true;
    }

    CacheDecode DecodeCache(const std::span<const u8> bytes, CacheImage& image)
    {
        ClearImage(image);

        u32 volumeCount = 0;
        u32 sequence = 0;
        CacheDecode result = DecodeHeader(bytes, volumeCount, sequence);

        if (result == CacheDecode::OK)
        {
            image.Sequence = sequence;
            result = DecodeVolumes(bytes, volumeCount, image);
        }

        if (result != CacheDecode::OK) ClearImage(image);

        return result;
    }

    const char* DescribeCacheDecode(const CacheDecode result)
    {
        switch (result)
        {
            case CacheDecode::OK: return "The cache is valid";
            case CacheDecode::TOO_SHORT: return "The file is shorter than the header";
            case CacheDecode::TOO_LARGE: return "The file is larger than the limit";
            case CacheDecode::BAD_MAGIC: return "The file is not a cache file";
            case CacheDecode::BAD_VERSION: return "The version is not known";
            case CacheDecode::BAD_SIZE: return "The sizes in the file do not match";
            case CacheDecode::BAD_CHECKSUM: return "The checksum does not match";
            case CacheDecode::BAD_VOLUME: return "A volume block is not valid";
            case CacheDecode::BAD_ENTRY: return "An entry is not valid";
        }

        return "Unknown cache result";
    }

    u32 ContentCrcOf(const AppList& apps)
    {
        u32 sum = 0;

        for (usize i = 0; i < apps.Count(); i++)
        {
            const AppEntry entry = apps.At(i);
            u8 numbers[10];
            WriteU32(numbers, entry.Size);
            WriteU32(numbers + 4, entry.Modified);
            WriteU16(numbers + 8, static_cast<u16>(entry.Flags & APP_PERSISTENT_FLAGS));

            u32 crc = Core::CRC32_START;
            crc = Core::UpdateCrc32(crc, {reinterpret_cast<const u8*>(entry.Path.data()), entry.Path.size()});
            crc = Core::UpdateCrc32(crc, {reinterpret_cast<const u8*>(entry.Name.data()), entry.Name.size()});
            crc = Core::UpdateCrc32(crc, numbers);
            sum += Core::FinishCrc32(crc);
        }

        return sum + static_cast<u32>(apps.Count());
    }
}

namespace Storage
{
    bool PruneCache(CacheImage& image, const usize maxBytes)
    {
        while (EncodedCacheSize(image) > maxBytes)
        {
            if (image.Count == 0) return false;

            usize oldest = 0;
            for (usize i = 1; i < image.Count; i++)
            {
                if (image.Volumes[i].LastSeen < image.Volumes[oldest].LastSeen) oldest = i;
            }

            for (usize i = oldest; i + 1 < image.Count; i++) image.Volumes[i] = std::move(image.Volumes[i + 1]);

            image.Count--;
            image.Volumes[image.Count] = CacheVolume();
        }

        return true;
    }
}
