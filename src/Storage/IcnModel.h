#pragma once

#include "Core/Types.h"

#include <memory>
#include <span>

namespace Storage
{
    inline constexpr u32 ICN_MAX_SHAPES = 8;
    // A file with more vertices is not valid. The icons of one frame have a budget of 6144 vertices, see
    // `Ui/AppIcon.cpp`: a larger icon cannot be drawn.
    inline constexpr u32 ICN_MAX_VERTICES = 6144;
    inline constexpr u32 ICN_MAX_FRAMES = 32;
    inline constexpr u32 ICN_MAX_KEYS = 256;
    inline constexpr u32 ICN_TEXTURE_SIDE = 128;
    inline constexpr usize ICN_TEXTURE_PIXELS = ICN_TEXTURE_SIDE * ICN_TEXTURE_SIDE;

    enum class IcnResult : u8
    {
        OK,
        TOO_SHORT,
        BAD_MAGIC,
        BAD_COUNT,
        TOO_MANY_VERTICES,
        TOO_MANY_SHAPES,
        BAD_ANIMATION,
        BAD_TEXTURE,
        TEXTURE_BUFFER_TOO_SMALL,
        NO_MEMORY,
    };

    // The fields hold the values of the file without conversion.
    struct IcnPosition
    {
        i16 X, Y, Z, W;
    };

    struct IcnNormal
    {
        i16 X, Y, Z, W;
    };

    struct IcnUv
    {
        i16 U, V;
    };

    struct IcnColour
    {
        u8 R, G, B, A;
    };

    struct IcnKey
    {
        float Time;
        float Value;
    };

    // The keys of one frame are `Keys[FirstKey]` to `Keys[FirstKey + KeyCount - 1]`.
    struct IcnFrame
    {
        u32 ShapeIndex = 0;
        u32 FirstKey = 0;
        u32 KeyCount = 0;
    };

    // The caller provides the object. `ParseIcn` allocates the vertex arrays for the vertex count of the file.
    struct IcnModel
    {
        u32 ShapeCount = 0;
        u32 VertexCount = 0;
        bool HasTexture = false;
        bool IsTextureCompressed = false;

        // Each vertex has one position for each shape: `Positions[shape * VertexCount + vertex]`. The arrays can have
        // more elements than the model uses.
        std::unique_ptr<IcnPosition[]> Positions;
        std::unique_ptr<IcnNormal[]> Normals;
        std::unique_ptr<IcnUv[]> Uvs;
        std::unique_ptr<IcnColour[]> Colours;
        usize PositionCapacity = 0;
        usize VertexCapacity = 0;

        u32 FrameLength = 0;
        float AnimationSpeed = 0.0f;
        u32 PlayOffset = 0;
        u32 FrameCount = 0;
        u32 KeyCount = 0;
        IcnFrame Frames[ICN_MAX_FRAMES] = {};
        IcnKey Keys[ICN_MAX_KEYS] = {};

        [[nodiscard]] const IcnPosition& PositionAt(const u32 shape, const u32 vertex) const
        {
            return Positions[static_cast<usize>(shape) * VertexCount + vertex];
        }

        // Makes the arrays big enough for `shapes` and `vertices`. Returns false if there is no memory. The old values
        // are lost.
        [[nodiscard]] bool Reserve(u32 shapes, u32 vertices);
    };

    // Reads an .icn file. `texture` receives 128 x 128 pixels in the 16-bit format of the file (bits 0 to 4 red, 5 to 9
    // green, 10 to 14 blue, 15 alpha). If `texture` is empty, the texture is checked but not stored. Every read is
    // checked against the size of `bytes`. `model` is not valid if the result is not OK. A file with more than
    // `ICN_MAX_VERTICES` vertices gives `TOO_MANY_VERTICES`.
    [[nodiscard]] IcnResult ParseIcn(std::span<const u8> bytes, IcnModel& model, std::span<u16> texture);

    [[nodiscard]] const char* DescribeIcnResult(IcnResult result);
}
