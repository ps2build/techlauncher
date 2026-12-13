#pragma once

#include "Core/Types.h"
#include "Storage/IcnModel.h"
#include "Storage/IconSys.h"

#include <memory>
#include <span>

namespace Storage
{
    struct IconVec
    {
        i16 X, Y, Z;
    };

    // One animation track: the weight of one shape over time. The keys are `Keys[FirstKey]` to
    // `Keys[FirstKey + KeyCount - 1]`.
    struct IconTrack
    {
        u16 Shape;
        u16 FirstKey;
        u16 KeyCount;
        u16 Reserved;
    };

    // The decoded form of an icon that the frame thread draws. The packed bytes start with this header. The `...At`
    // values are byte offsets from the start of the packed bytes.
    //
    // A model position is `PositionScale` times the sum of the weighted file positions, plus `PositionOffset`. The
    // result has the centre of the model at the origin and the farthest vertex at distance 1. The y axis is flipped:
    // the file has y up, the view of the launcher has y down. The light directions are flipped in the same way.
    struct IconAssetHeader
    {
        u32 VertexCount;
        u32 ShapeCount;
        u32 TrackCount;
        u32 KeyCount;
        u32 HasTexture;

        float FrameLength;
        float AnimationSpeed;
        float PlayOffset;

        float PositionScale[3];
        float PositionOffset[3];
        float NormalScale[3];

        // The directions point to the lights. The colours are red, green, blue, 0 to 1.
        float LightDirection[3][3];
        float LightColour[3][3];
        float Ambient[3];

        // 0 if the triangles do not enclose a volume: the viewer can see both sides of a triangle. Else the model is a
        // solid, closed except for a few open edges, and the triangles that face the viewer are the ones for which
        // `Orientation` times twice the signed area of the triangle on the screen (y down) is positive.
        i32 Orientation;

        // The distance of the lowest vertex of all shapes below the centre, from 0 to 1. The y axis points down.
        float Bottom;

        u32 PositionsAt;
        u32 NormalsAt;
        u32 UvsAt;
        u32 ColoursAt;
        u32 TracksAt;
        u32 KeysAt;
        u32 TextureAt;
        u32 Size;
    };

    // Pointers into packed bytes. The pointers are valid while the bytes are valid.
    struct IconView
    {
        const IconAssetHeader* Header = nullptr;

        // `Positions[shape * VertexCount + vertex]`
        const IconVec* Positions = nullptr;
        const IconVec* Normals = nullptr;
        const IcnUv* Uvs = nullptr;
        const IcnColour* Colours = nullptr;
        const IconTrack* Tracks = nullptr;
        const IcnKey* Keys = nullptr;

        // 128 x 128 pixels in the PSMCT16 format. Null if the icon has no texture.
        const u16* Texture = nullptr;

        [[nodiscard]] explicit operator bool() const { return Header != nullptr; }
    };

    // The alignment of the packed bytes, and of the texture in them.
    inline constexpr usize ICON_ASSET_ALIGNMENT = 16;

    // The owner of the memory of one packed icon. The memory has `ICON_ASSET_ALIGNMENT` alignment.
    class IconBytes
    {
    public:
        // Returns an object that is not valid if there is no memory.
        [[nodiscard]] static IconBytes Allocate(usize size);

        [[nodiscard]] explicit operator bool() const { return _data != nullptr; }
        [[nodiscard]] u8* Data() const { return _data; }
        [[nodiscard]] usize Size() const { return _size; }
        [[nodiscard]] std::span<u8> Span() const { return {_data, _size}; }

    private:
        std::unique_ptr<u8[]> _owner;
        u8* _data = nullptr;
        usize _size = 0;
    };

    // The size that `PackIconAsset` needs for `model`.
    [[nodiscard]] usize IconAssetSize(const IcnModel& model);

    // Converts a parsed icon to packed bytes. `texture` has 128 x 128 pixels, and is only read if the model has a
    // texture. `out` must have `ICON_ASSET_ALIGNMENT` alignment. Returns false if `out` is too small or if the model
    // needs a texture and `texture` is empty.
    [[nodiscard]] bool PackIconAsset(const IcnModel& model, const IconSys& system, std::span<const u16> texture,
                                     std::span<u8> out, usize& size);

    // Returns a view that is not valid if the bytes are not an icon that `PackIconAsset` made, or if they do not have
    // `ICON_ASSET_ALIGNMENT` alignment. Every offset is checked against the size of `bytes`.
    [[nodiscard]] IconView ViewIconAsset(std::span<const u8> bytes);
}
