#include "Gs/DrawList.h"

#include "Core/Log.h"
#include "Core/Round.h"
#include "Gs/Display.h"
#include "Gs/GifChannel.h"
#include "Gs/Vif1Channel.h"
#include "Gs/VifCode.h"

#include <gif_tags.h>
#include <gs_gp.h>
#include <gs_psm.h>
#include <kernel.h>

#include <algorithm>
#include <cmath>
#include <cstring>

namespace Gs
{
    namespace
    {
        constexpr u64 ALPHA_OPAQUE = 0x80;

        u64 Primitive(const u64 type, const bool isShaded, const bool isBlended, const bool isSmooth = false)
        {
            return GS_SET_PRIM(type, isShaded ? 1 : 0, 0, 0, isBlended || isSmooth ? 1 : 0, isSmooth ? 1 : 0, 0, 0, 0);
        }

        // The GS has one write of the vertices for each sprite, line or triangle list. The other shapes are strips and
        // fans.
        bool IsListShape(const u64 primitive)
        {
            const u64 type = primitive & 7;

            return type == GS_PRIM_SPRITE || type == GS_PRIM_LINE || type == GS_PRIM_TRIANGLE;
        }

        // A sprite that reads the texture with UV texel coordinates. Text is always blended.
        constexpr u64 TEXT_PRIMITIVE = GS_SET_PRIM(GS_PRIM_SPRITE, 0, 1, 0, 1, 0, 1, 0, 0);
        constexpr u64 TEXTURE_FUNCTION_MODULATE = 0;
        constexpr u64 TEXTURE_FUNCTION_DECAL = 1;
        constexpr u64 REPEAT = 0;
        constexpr u64 CLAMP_TO_EDGE = 1;

        // A sprite that reads the texture with UV texel coordinates, and replaces the pixels.
        constexpr u64 IMAGE_PRIMITIVE = GS_SET_PRIM(GS_PRIM_SPRITE, 0, 1, 0, 0, 0, 1, 0, 0);

        // The GS reads the texels of a scaled picture with a bilinear filter.
        constexpr u64 TEXTURE_FILTER_NEAREST = 0;
        constexpr u64 TEXTURE_FILTER_LINEAR = 1;

        constexpr float ALPHA_MAXIMUM = 128.0f;

        // The depth test always passes. The alpha test is off.
        constexpr u64 TEST_DEFAULT = GS_SET_TEST(0, 0, 0, 0, 0, 0, 1, 1);

        // Alpha test: a pixel passes if its alpha value is more than 0. A pixel that fails is not written, also not
        // with the dither noise.
        constexpr u64 TEST_ALPHA_ABOVE_ZERO = GS_SET_TEST(1, 6, 0, 0, 0, 0, 1, 1);

        constexpr u64 REGISTERS_PER_TRIANGLE = 9;
        constexpr u64 REGISTERS_PER_MESH_CALL = 4;

        i32 ToFine(const float pixels)
        {
            return Core::RoundToInt(pixels * static_cast<float>(SUBPIXELS));
        }

        u8 ToAlpha(const float alpha)
        {
            return static_cast<u8>(Core::RoundToInt(std::clamp(alpha, 0.0f, ALPHA_MAXIMUM)));
        }

        // The filter reads one texel beyond the edge of a sprite, and a repeated image would wrap that read to the other
        // side. A sprite that stays inside the image clamps instead. A wider sprite repeats the image.
        bool IsImageInside(const Image& image, const Point source, const Rect target)
        {
            return source.X >= 0 && source.Y >= 0 && source.X + target.Width <= (1 << image.WidthLog2) &&
                   source.Y + target.Height <= (1 << image.HeightLog2);
        }

        ClipBox InsideFrame(const ClipBox& area)
        {
            return {std::max(area.Left, 0.0f), std::max(area.Top, 0.0f),
                    std::min(area.Right, static_cast<float>(FRAME_WIDTH)),
                    std::min(area.Bottom, static_cast<float>(FRAME_HEIGHT))};
        }
    }

    void DrawList::Begin(const u32 bufferIndex)
    {
        // The DMA of the last `Submit` can still read the chain.
        WaitVif1DmaIdle();

        _count = 0;
        _segment = NO_SEGMENT;
        _bufferIndex = bufferIndex;
        _isFull = false;
        _hasPrimitive = false;
        _hasColor = false;
        _isDithering = true;

        _mode = &ActiveMode();
        _isScaled = IsScaled(*_mode);

        Write(GS_REG_FRAME_1, GS_SET_FRAME(BufferPage(bufferIndex), _mode->BufferPagesAcross(), GS_PSM_16S, 0));
        Write(GS_REG_ZBUF_1, GS_SET_ZBUF(0, 0, 1));
        Write(GS_REG_TEST_1, TEST_DEFAULT);
        ClearClip();
        Write(GS_REG_XYOFFSET_1, GS_SET_XYOFFSET(0, 0));
        Write(GS_REG_PRMODECONT, GS_SET_PRMODECONT(1));
        Write(GS_REG_COLCLAMP, GS_SET_COLCLAMP(1));

        // Source colour over destination colour, weighted by source alpha.
        Write(GS_REG_ALPHA_1, GS_SET_ALPHA(0, 1, 0, 1, 0));

        Write(GS_REG_DIMX, GS_SET_DIMX(-4, 2, -3, 3, 0, -2, 1, -1, -3, 3, -4, 2, 1, -1, 0, -2));
        Write(GS_REG_DTHE, GS_SET_DTHE(1));

        // The GS keeps a copy of the last texture page. This write makes it read the VRAM again.
        Write(GS_REG_TEXFLUSH, GS_SET_TEXFLUSH(0));
    }

    void DrawList::SetClip(const Rect rect)
    {
        const Scissor scissor = ScaleScissor(*_mode, rect.X, rect.Y, rect.Width, rect.Height);

        _clip = rect;
        Write(GS_REG_SCISSOR_1, GS_SET_SCISSOR(scissor.Left, scissor.Right, scissor.Top, scissor.Bottom));
    }

    void DrawList::ClearClip()
    {
        SetClip({0, 0, FRAME_WIDTH, FRAME_HEIGHT});
    }

    void DrawList::ClearMemory()
    {
        // 1024 x 1024 pixels of 32 bits fill the 4 MiB of GS memory.
        constexpr i32 MEMORY_SIDE = 1024;
        constexpr i32 PIXELS_PER_PAGE_ACROSS = 64;

        Write(GS_REG_FRAME_1, GS_SET_FRAME(0, MEMORY_SIDE / PIXELS_PER_PAGE_ACROSS, GS_PSM_32, 0));
        Write(GS_REG_SCISSOR_1, GS_SET_SCISSOR(0, MEMORY_SIDE - 1, 0, MEMORY_SIDE - 1));
        WritePrimitive(Primitive(GS_PRIM_SPRITE, false, false));
        WriteColor({0, 0, 0});
        WriteSnappedCorner(0, 0);
        WriteSnappedCorner(MEMORY_SIDE * SUBPIXELS, MEMORY_SIDE * SUBPIXELS);
    }

    void DrawList::FillRect(const Rect rect, const Color color)
    {
        WritePrimitive(Primitive(GS_PRIM_SPRITE, false, color.A != ALPHA_OPAQUE));
        WriteColor(color);
        WriteSprite(rect);
    }

    void DrawList::FillQuad(const Rect rect, const Color topLeft, const Color topRight, const Color bottomLeft,
                            const Color bottomRight)
    {
        const bool isBlended = topLeft.A != ALPHA_OPAQUE || topRight.A != ALPHA_OPAQUE ||
                               bottomLeft.A != ALPHA_OPAQUE || bottomRight.A != ALPHA_OPAQUE;

        WritePrimitive(Primitive(GS_PRIM_TRIANGLE_STRIP, true, isBlended));
        WriteVertex(rect.X, rect.Y, topLeft);
        WriteVertex(rect.X + rect.Width, rect.Y, topRight);
        WriteVertex(rect.X, rect.Y + rect.Height, bottomLeft);
        WriteVertex(rect.X + rect.Width, rect.Y + rect.Height, bottomRight);
    }

    void DrawList::FillConvexPolygon(const std::span<const FineVertex> corners)
    {
        bool isBlended = false;
        for (const FineVertex& corner : corners)
        {
            isBlended = isBlended || corner.Tint.A != ALPHA_OPAQUE;
        }

        WritePrimitive(Primitive(GS_PRIM_TRIANGLE_FAN, true, isBlended));
        for (const FineVertex& corner : corners)
        {
            WriteColor(corner.Tint);
            WriteFinePosition(corner.Position);
        }
    }

    void DrawList::FillAlphaPolygon(const Color color, const std::span<const AlphaVertex> corners, const ClipBox& area)
    {
        const ClippedPolygon polygon = ClipPolygon(corners, InsideFrame(area));
        if (polygon.Count < 3) return;

        FineVertex fine[MAX_CLIPPED_CORNERS];
        bool isVisible = false;
        for (usize i = 0; i < polygon.Count; i++)
        {
            const AlphaVertex& corner = polygon.Corners[i];
            const u8 alpha = ToAlpha(corner.Alpha);

            isVisible = isVisible || alpha != 0;
            fine[i] = {{ToFine(corner.X), ToFine(corner.Y)}, {color.R, color.G, color.B, alpha}};
        }

        if (!isVisible) return;

        FillConvexPolygon({fine, polygon.Count});
    }

    void DrawList::DrawTriangles(const Image& texture, const std::span<const MeshVertex> vertices)
    {
        const bool isTextured = static_cast<bool>(texture);
        const usize triangles = vertices.size() / 3;

        if (triangles == 0) return;

        if (WritesLeft() < triangles * REGISTERS_PER_TRIANGLE + REGISTERS_PER_MESH_CALL)
        {
            _isFull = true;
            return;
        }

        bool isBlended = false;
        for (usize i = 0; i < triangles * 3; i++)
        {
            isBlended = isBlended || vertices[i].Tint.A != ALPHA_OPAQUE;
        }

        if (isTextured)
        {
            Write(GS_REG_TEX0_1, GS_SET_TEX0(texture.Address, texture.BufferWidth, GS_PSM_16, texture.WidthLog2,
                                             texture.HeightLog2, 0, TEXTURE_FUNCTION_MODULATE, 0, 0, 0, 0, 0));
            Write(GS_REG_TEX1_1, GS_SET_TEX1(1, 0, 1, 1, 0, 0, 0));
            Write(GS_REG_CLAMP_1, GS_SET_CLAMP(CLAMP_TO_EDGE, CLAMP_TO_EDGE, 0, 0, 0, 0));
        }

        WritePrimitive(GS_SET_PRIM(GS_PRIM_TRIANGLE, 1, isTextured ? 1 : 0, 0, isBlended ? 1 : 0, 0, isTextured ? 1 : 0, 0, 0));

        for (usize i = 0; i < triangles * 3; i++)
        {
            const MeshVertex& vertex = vertices[i];

            WriteColor(vertex.Tint);
            if (isTextured) WriteFineTexel(vertex.U, vertex.V);
            WriteFinePosition(vertex.Position);
        }
    }

    usize DrawList::WritesLeft() const
    {
        const usize header = _segment == NO_SEGMENT ? 3 : 0;
        const usize used = _count + header + RESERVED;

        return used >= CAPACITY ? 0 : CAPACITY - used;
    }

    void DrawList::DrawLine(const FinePoint from, const FinePoint to, const Color color, const LineEdge edge)
    {
        WritePrimitive(Primitive(GS_PRIM_LINE, false, color.A != ALPHA_OPAQUE, edge == LineEdge::SMOOTH));
        WriteColor(color);
        WriteFinePosition(from);
        WriteFinePosition(to);
    }

    void DrawList::DrawOutline(const std::span<const FinePoint> points, const Color color, const LineEdge edge)
    {
        if (points.empty()) return;

        WritePrimitive(Primitive(GS_PRIM_LINE_STRIP, false, color.A != ALPHA_OPAQUE, edge == LineEdge::SMOOTH));
        WriteColor(color);

        for (const FinePoint& point : points)
        {
            WriteFinePosition(point);
        }

        WriteFinePosition(points.front());
    }

    void DrawList::DrawImage(const Image& image, const Point source, const Rect target)
    {
        Write(GS_REG_TEX0_1, GS_SET_TEX0(image.Address, image.BufferWidth, GS_PSM_16, image.WidthLog2, image.HeightLog2,
                                         0, TEXTURE_FUNCTION_DECAL, 0, 0, 0, 0, 0));
        Write(GS_REG_TEX1_1, GS_SET_TEX1(1, 0, Filter(), Filter(), 0, 0, 0));

        const u64 wrap = IsImageInside(image, source, target) && _isScaled ? CLAMP_TO_EDGE : REPEAT;

        Write(GS_REG_CLAMP_1, GS_SET_CLAMP(wrap, wrap, 0, 0, 0, 0));
        WritePrimitive(IMAGE_PRIMITIVE);

        WriteTexturedSprite(source, target);
    }

    void DrawList::DrawAlphaMap(const AlphaMap& map, const Rect source, const Rect target, const Color color)
    {
        Write(GS_REG_TEX0_1, GS_SET_TEX0(map.Address, map.BufferWidth, GS_PSM_8, map.WidthLog2, map.HeightLog2, 1,
                                         TEXTURE_FUNCTION_MODULATE, map.ClutAddress, GS_PSM_32, 0, 0, 1));
        Write(GS_REG_TEX1_1, GS_SET_TEX1(1, 0, TEXTURE_FILTER_LINEAR, TEXTURE_FILTER_LINEAR, 0, 0, 0));
        Write(GS_REG_CLAMP_1, GS_SET_CLAMP(CLAMP_TO_EDGE, CLAMP_TO_EDGE, 0, 0, 0, 0));
        Write(GS_REG_TEST_1, TEST_ALPHA_ABOVE_ZERO);
        WritePrimitive(TEXT_PRIMITIVE);
        WriteColor(color);

        WriteStretchedSprite(source, target);

        Write(GS_REG_TEST_1, TEST_DEFAULT);
    }

    void DrawList::SetDither(const bool isEnabled)
    {
        _isDithering = isEnabled;
        Write(GS_REG_DTHE, GS_SET_DTHE(isEnabled ? 1 : 0));
    }

    void DrawList::DrawText(const LoadedFont& font, const i32 x, const i32 y, const std::string_view text,
                            const Color color)
    {
        const Texture& atlas = font.Atlas;

        Write(GS_REG_TEX0_1, GS_SET_TEX0(atlas.Address, atlas.BufferWidth, GS_PSM_4, atlas.WidthLog2, atlas.HeightLog2,
                                         1, TEXTURE_FUNCTION_MODULATE, atlas.ClutAddress, GS_PSM_32, 0, 0, 1));
        Write(GS_REG_TEX1_1, GS_SET_TEX1(1, 0, Filter(), Filter(), 0, 0, 0));
        Write(GS_REG_CLAMP_1, GS_SET_CLAMP(CLAMP_TO_EDGE, CLAMP_TO_EDGE, 0, 0, 0, 0));
        WritePrimitive(TEXT_PRIMITIVE);
        WriteColor(color);

        i32 penX = x;
        for (const char character : text)
        {
            const Glyph& glyph = font.Data->GlyphFor(character);
            const i32 left = penX + glyph.OffsetX;
            const i32 top = y + glyph.OffsetY;
            penX += glyph.Advance;

            if (left + glyph.Width <= _clip.X || left >= _clip.X + _clip.Width) continue;

            // The GS cannot take a negative position with XYOFFSET 0. Cut the part of the glyph left of the frame.
            const i32 cut = left < 0 ? -left : 0;

            WriteTexturedSprite({glyph.X + cut, glyph.Y}, {left + cut, top, glyph.Width - cut, glyph.Height});
        }
    }

    void DrawList::Submit()
    {
        if (_isFull) Core::Log("Gs: The draw list is full. Some shapes were not drawn.");

        CloseSegment();

        // The last quadword waits until PATH2 is done.
        PutQuad(_count, DmaTag::End(1), 0);
        PutQuad(_count + 1, static_cast<u64>(Vif::FLUSH), 0);
        _count += 2;

        SyncDCache(_words, _words + _count * 2);
        SendVif1Chain(_words);
    }

    void DrawList::PutQuad(const usize index, const u64 low, const u64 high)
    {
        _words[index * 2] = low;
        _words[index * 2 + 1] = high;
    }

    // The segment header is 3 quadwords: the DMA tag, the VIF codes and the GIF tag. `CloseSegment` fills them.
    void DrawList::OpenSegment()
    {
        _segment = _count;
        _segmentWrites = 0;
        _count += 3;
    }

    void DrawList::CloseSegment()
    {
        if (_segment == NO_SEGMENT) return;

        if (_segmentWrites == 0)
        {
            _count = _segment;
            _segment = NO_SEGMENT;
            return;
        }

        const u32 writes = static_cast<u32>(_segmentWrites);

        PutQuad(_segment, DmaTag::Cnt(2 + writes), 0);
        PutQuad(_segment + 1, 0, static_cast<u64>(Vif::NOP) | static_cast<u64>(Vif::Direct(1 + writes)) << 32);
        PutQuad(_segment + 2, GIF_SET_TAG(writes, 1, 0, 0, GIF_FLG_PACKED, 1), GIF_REG_AD);
        _segment = NO_SEGMENT;
    }

    void DrawList::Write(const u64 address, const u64 value)
    {
        const usize needed = _segment == NO_SEGMENT ? 4 : 1;

        if (_count + needed + RESERVED > CAPACITY)
        {
            _isFull = true;
            return;
        }

        if (_segment == NO_SEGMENT) OpenSegment();

        PutQuad(_count, value, address);
        _count++;
        _segmentWrites++;
    }

    void DrawList::WritePrimitive(const u64 primitive)
    {
        if (_hasPrimitive && _primitive == primitive) return;

        _hasPrimitive = IsListShape(primitive);
        _primitive = primitive;
        Write(GS_REG_PRIM, primitive);
    }

    void DrawList::WriteColor(const Color color)
    {
        const u64 value = GS_SET_RGBAQ(color.R, color.G, color.B, color.A, 0);
        if (_hasColor && _color == value) return;

        _hasColor = true;
        _color = value;
        Write(GS_REG_RGBAQ, value);
    }

    void DrawList::WriteVertex(const i32 x, const i32 y, const Color color)
    {
        WriteColor(color);
        WritePosition(x, y);
    }

    void DrawList::WritePosition(const i32 x, const i32 y)
    {
        WriteFinePosition({x * SUBPIXELS, y * SUBPIXELS});
    }

    void DrawList::WriteSnappedCorner(const i32 x, const i32 y)
    {
        Write(GS_REG_XYZ2, GS_SET_XYZ(x, y, 0));
    }

    void DrawList::WriteSprite(const Rect rect)
    {
        const SpriteSpan across = SnapSpan(rect.X, rect.X + rect.Width, ScaleXOf(*_mode));
        const SpriteSpan down = SnapSpan(rect.Y, rect.Y + rect.Height, ScaleYOf(*_mode));

        WriteSnappedCorner(across.Start, down.Start);
        WriteSnappedCorner(across.End, down.End);
    }

    void DrawList::WriteTexturedSprite(const Point source, const Rect target)
    {
        const SpriteSpan across = SnapSpan(target.X, target.X + target.Width, ScaleXOf(*_mode));
        const SpriteSpan down = SnapSpan(target.Y, target.Y + target.Height, ScaleYOf(*_mode));

        const i32 nudgeU = HalfPixelInTexels(target.Width, across);
        const i32 nudgeV = HalfPixelInTexels(target.Height, down);
        const i32 endU = (source.X + target.Width) * SUBPIXELS + nudgeU;
        const i32 endV = (source.Y + target.Height) * SUBPIXELS + nudgeV;

        WriteFineTexel(source.X * SUBPIXELS + nudgeU, source.Y * SUBPIXELS + nudgeV);
        WriteSnappedCorner(across.Start, down.Start);
        WriteFineTexel(endU, endV);
        WriteSnappedCorner(across.End, down.End);
    }

    void DrawList::WriteStretchedSprite(const Rect source, const Rect target)
    {
        const SpriteSpan across = SnapSpan(target.X, target.X + target.Width, ScaleXOf(*_mode));
        const SpriteSpan down = SnapSpan(target.Y, target.Y + target.Height, ScaleYOf(*_mode));

        const i32 nudgeU = HalfPixelInTexels(source.Width, across);
        const i32 nudgeV = HalfPixelInTexels(source.Height, down);
        const i32 endU = (source.X + source.Width) * SUBPIXELS + nudgeU;
        const i32 endV = (source.Y + source.Height) * SUBPIXELS + nudgeV;

        WriteFineTexel(source.X * SUBPIXELS + nudgeU, source.Y * SUBPIXELS + nudgeV);
        WriteSnappedCorner(across.Start, down.Start);
        WriteFineTexel(endU, endV);
        WriteSnappedCorner(across.End, down.End);
    }

    void DrawList::WriteFinePosition(const FinePoint point)
    {
        Write(GS_REG_XYZ2, GS_SET_XYZ(ScaleFine(point.X, ScaleXOf(*_mode)), ScaleFine(point.Y, ScaleYOf(*_mode)), 0));
    }

    u64 DrawList::Filter() const
    {
        return _isScaled ? TEXTURE_FILTER_LINEAR : TEXTURE_FILTER_NEAREST;
    }

    void DrawList::WriteFineTexel(const u32 u, const u32 v)
    {
        Write(GS_REG_UV, GS_SET_UV(u, v));
    }
}
