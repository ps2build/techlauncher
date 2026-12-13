#include "Storage/IcnModel.h"

#include <cmath>
#include <cstring>
#include <new>

namespace Storage
{
    namespace
    {
        constexpr u32 ICN_MAGIC = 0x00010000;
        constexpr u32 ANIMATION_MAGIC = 0x01;
        constexpr u32 TEXTURE_PRESENT_FLAG = 0x04;
        constexpr u32 TEXTURE_COMPRESSED_FLAG = 0x08;

        // The values 0xFF00 to 0xFFFF start a copy of 0x10000 minus the value pixels. Other values repeat one pixel.
        constexpr u16 RLE_COPY_FIRST = 0xFF00;

        constexpr usize POSITION_SIZE = 8;
        constexpr usize NORMAL_SIZE = 8;
        constexpr usize UV_SIZE = 4;
        constexpr usize COLOUR_SIZE = 4;
        constexpr usize KEY_SIZE = 8;

        // Reads little-endian values. A read that does not fit sets `IsFailed` and returns 0, and the position stays.
        class Reader
        {
        public:
            explicit Reader(const std::span<const u8> bytes) : _bytes(bytes) {}

            u32 ReadU32() { return static_cast<u32>(Take(4)); }
            u16 ReadU16() { return static_cast<u16>(Take(2)); }
            i16 ReadI16() { return static_cast<i16>(Take(2)); }
            u8 ReadU8() { return static_cast<u8>(Take(1)); }

            float ReadFloat()
            {
                const u32 bits = ReadU32();
                float value = 0.0f;
                std::memcpy(&value, &bits, sizeof(value));
                return value;
            }

            [[nodiscard]] bool IsFailed() const { return _isFailed; }
            [[nodiscard]] usize Remaining() const { return _bytes.size() - _position; }

        private:
            u64 Take(const usize count)
            {
                if (count > Remaining())
                {
                    _isFailed = true;
                    return 0;
                }

                u64 value = 0;
                for (usize i = 0; i < count; i++) value |= static_cast<u64>(_bytes[_position + i]) << (8 * i);

                _position += count;
                return value;
            }

            std::span<const u8> _bytes;
            usize _position = 0;
            bool _isFailed = false;
        };

        IcnResult ReadHeader(Reader& reader, IcnModel& model)
        {
            if (reader.Remaining() < 20) return IcnResult::TOO_SHORT;
            if (reader.ReadU32() != ICN_MAGIC) return IcnResult::BAD_MAGIC;

            const u32 shapes = reader.ReadU32();
            const u32 textureType = reader.ReadU32();
            reader.ReadU32();
            const u32 vertices = reader.ReadU32();

            if (shapes == 0 || vertices == 0 || vertices % 3 != 0) return IcnResult::BAD_COUNT;
            if (shapes > ICN_MAX_SHAPES) return IcnResult::TOO_MANY_SHAPES;
            if (vertices > ICN_MAX_VERTICES) return IcnResult::TOO_MANY_VERTICES;

            model.ShapeCount = shapes;
            model.VertexCount = vertices;
            model.HasTexture = (textureType & TEXTURE_PRESENT_FLAG) != 0;
            model.IsTextureCompressed = (textureType & TEXTURE_COMPRESSED_FLAG) != 0;

            return IcnResult::OK;
        }

        IcnResult ReadVertices(Reader& reader, IcnModel& model)
        {
            const u64 perVertex = static_cast<u64>(model.ShapeCount) * POSITION_SIZE + NORMAL_SIZE + UV_SIZE + COLOUR_SIZE;
            if (perVertex * model.VertexCount > reader.Remaining()) return IcnResult::TOO_SHORT;
            if (!model.Reserve(model.ShapeCount, model.VertexCount)) return IcnResult::NO_MEMORY;

            for (u32 v = 0; v < model.VertexCount; v++)
            {
                for (u32 s = 0; s < model.ShapeCount; s++)
                {
                    IcnPosition& position = model.Positions[static_cast<usize>(s) * model.VertexCount + v];
                    position.X = reader.ReadI16();
                    position.Y = reader.ReadI16();
                    position.Z = reader.ReadI16();
                    position.W = reader.ReadI16();
                }

                IcnNormal& normal = model.Normals[v];
                normal.X = reader.ReadI16();
                normal.Y = reader.ReadI16();
                normal.Z = reader.ReadI16();
                normal.W = reader.ReadI16();

                model.Uvs[v].U = reader.ReadI16();
                model.Uvs[v].V = reader.ReadI16();

                IcnColour& colour = model.Colours[v];
                colour.R = reader.ReadU8();
                colour.G = reader.ReadU8();
                colour.B = reader.ReadU8();
                colour.A = reader.ReadU8();
            }

            return reader.IsFailed() ? IcnResult::TOO_SHORT : IcnResult::OK;
        }

        IcnResult ReadFrame(Reader& reader, IcnModel& model, const u32 index)
        {
            IcnFrame& frame = model.Frames[index];
            frame.ShapeIndex = reader.ReadU32();
            frame.KeyCount = reader.ReadU32();
            frame.FirstKey = model.KeyCount;

            if (reader.IsFailed() || frame.ShapeIndex >= model.ShapeCount) return IcnResult::BAD_ANIMATION;
            if (frame.KeyCount > ICN_MAX_KEYS - model.KeyCount) return IcnResult::BAD_ANIMATION;
            if (static_cast<u64>(frame.KeyCount) * KEY_SIZE > reader.Remaining()) return IcnResult::BAD_ANIMATION;

            for (u32 k = 0; k < frame.KeyCount; k++)
            {
                IcnKey& key = model.Keys[model.KeyCount++];
                key.Time = reader.ReadFloat();
                key.Value = reader.ReadFloat();

                if (!std::isfinite(key.Time) || !std::isfinite(key.Value)) return IcnResult::BAD_ANIMATION;
            }

            return IcnResult::OK;
        }

        IcnResult ReadAnimation(Reader& reader, IcnModel& model)
        {
            if (reader.Remaining() < 20) return IcnResult::BAD_ANIMATION;
            if (reader.ReadU32() != ANIMATION_MAGIC) return IcnResult::BAD_ANIMATION;

            model.FrameLength = reader.ReadU32();
            model.AnimationSpeed = reader.ReadFloat();
            model.PlayOffset = reader.ReadU32();
            model.FrameCount = reader.ReadU32();

            if (!std::isfinite(model.AnimationSpeed) || model.FrameCount > ICN_MAX_FRAMES) return IcnResult::BAD_ANIMATION;

            for (u32 f = 0; f < model.FrameCount; f++)
            {
                const IcnResult result = ReadFrame(reader, model, f);
                if (result != IcnResult::OK) return result;
            }

            return IcnResult::OK;
        }

        IcnResult ReadRawTexture(Reader& reader, const std::span<u16> texture)
        {
            if (reader.Remaining() < ICN_TEXTURE_PIXELS * 2) return IcnResult::BAD_TEXTURE;

            for (usize i = 0; i < ICN_TEXTURE_PIXELS; i++)
            {
                const u16 pixel = reader.ReadU16();
                if (!texture.empty()) texture[i] = pixel;
            }

            return IcnResult::OK;
        }

        // The run codes are checked against the end of the compressed data and the end of the texture.
        IcnResult ReadRunLengthTexture(Reader& reader, const std::span<u16> texture)
        {
            const u32 packedSize = reader.ReadU32();
            if (reader.IsFailed() || packedSize > reader.Remaining()) return IcnResult::BAD_TEXTURE;

            const usize end = reader.Remaining() - packedSize;
            usize written = 0;

            while (reader.Remaining() > end && written < ICN_TEXTURE_PIXELS)
            {
                const u16 code = reader.ReadU16();
                const usize count = code >= RLE_COPY_FIRST ? 0x10000u - code : code;
                const bool isCopy = code >= RLE_COPY_FIRST;

                if (count == 0 || count > ICN_TEXTURE_PIXELS - written) return IcnResult::BAD_TEXTURE;
                if (reader.Remaining() < end + (isCopy ? count * 2 : 2)) return IcnResult::BAD_TEXTURE;

                const u16 repeated = isCopy ? 0 : reader.ReadU16();
                for (usize i = 0; i < count; i++)
                {
                    const u16 pixel = isCopy ? reader.ReadU16() : repeated;
                    if (!texture.empty()) texture[written] = pixel;
                    written++;
                }
            }

            return written == ICN_TEXTURE_PIXELS ? IcnResult::OK : IcnResult::BAD_TEXTURE;
        }

        IcnResult ReadTexture(Reader& reader, const IcnModel& model, const std::span<u16> texture)
        {
            if (!model.HasTexture) return IcnResult::OK;
            if (!texture.empty() && texture.size() < ICN_TEXTURE_PIXELS) return IcnResult::TEXTURE_BUFFER_TOO_SMALL;

            return model.IsTextureCompressed ? ReadRunLengthTexture(reader, texture) : ReadRawTexture(reader, texture);
        }
    }

    bool IcnModel::Reserve(const u32 shapes, const u32 vertices)
    {
        const usize positions = static_cast<usize>(shapes) * vertices;

        if (positions > PositionCapacity)
        {
            Positions.reset(new (std::nothrow) IcnPosition[positions]);
            PositionCapacity = Positions ? positions : 0;
        }

        if (vertices > VertexCapacity)
        {
            Normals.reset(new (std::nothrow) IcnNormal[vertices]);
            Uvs.reset(new (std::nothrow) IcnUv[vertices]);
            Colours.reset(new (std::nothrow) IcnColour[vertices]);
            VertexCapacity = Normals && Uvs && Colours ? vertices : 0;
        }

        return positions <= PositionCapacity && vertices <= VertexCapacity;
    }

    IcnResult ParseIcn(const std::span<const u8> bytes, IcnModel& model, const std::span<u16> texture)
    {
        Reader reader(bytes);

        model.ShapeCount = 0;
        model.VertexCount = 0;
        model.FrameCount = 0;
        model.KeyCount = 0;
        model.HasTexture = false;

        IcnResult result = ReadHeader(reader, model);
        if (result == IcnResult::OK) result = ReadVertices(reader, model);
        if (result == IcnResult::OK) result = ReadAnimation(reader, model);
        if (result == IcnResult::OK) result = ReadTexture(reader, model, texture);

        return result;
    }

    const char* DescribeIcnResult(const IcnResult result)
    {
        switch (result)
        {
        case IcnResult::OK: return "ok";
        case IcnResult::TOO_SHORT: return "the file is too short";
        case IcnResult::BAD_MAGIC: return "the magic number is not valid";
        case IcnResult::BAD_COUNT: return "a count is not valid";
        case IcnResult::TOO_MANY_VERTICES: return "too many vertices";
        case IcnResult::TOO_MANY_SHAPES: return "too many shapes";
        case IcnResult::BAD_ANIMATION: return "the animation data is not valid";
        case IcnResult::BAD_TEXTURE: return "the texture data is not valid";
        case IcnResult::TEXTURE_BUFFER_TOO_SMALL: return "the texture buffer is too small";
        case IcnResult::NO_MEMORY: return "not enough memory";
        }

        return "unknown";
    }
}
