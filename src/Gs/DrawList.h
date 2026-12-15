#pragma once

#include "Core/Types.h"
#include "Gs/Display.h"
#include "Gs/PolygonClip.h"
#include "Gs/Texture.h"

#include <span>
#include <string_view>

namespace Gs
{
    struct Color
    {
        u8 R = 0;
        u8 G = 0;
        u8 B = 0;

        // The value 0x80 is opaque.
        u8 A = 0x80;
    };

    struct Point
    {
        i32 X = 0;
        i32 Y = 0;
    };

    struct Rect
    {
        i32 X = 0;
        i32 Y = 0;
        i32 Width = 0;
        i32 Height = 0;
    };

    // The GS positions have 4 fraction bits. A position in the frame is in 1/16 pixel. The GS samples a texture at the
    // top-left corner of the pixel (x, y), at the integer position (x, y).
    inline constexpr i32 SUBPIXELS = 16;

    struct FinePoint
    {
        i32 X = 0;
        i32 Y = 0;
    };

    struct FineVertex
    {
        FinePoint Position;
        Color Tint;
    };

    // A corner of a triangle for `DrawTriangles`. `U` and `V` are in 1/16 texel.
    struct MeshVertex
    {
        FinePoint Position;
        u16 U = 0;
        u16 V = 0;
        Color Tint;
    };

    // How the GS draws the ends and the sides of a line.
    enum class LineEdge : u8
    {
        SHARP,

        // The GS calculates the coverage of each pixel (PRIM AA1). The shape is blended in any case.
        SMOOTH,
    };

    // Collects the work for one frame in one chain for the VIF1. The chain has the GS register writes (sent on PATH2).
    class DrawList
    {
      public:
        // Blocks until the VIF1 has read the previous chain, because the new chain uses the same memory. The chain draws
        // in the active mode.
        void Begin(u32 bufferIndex);

        // Shapes after this call only change the pixels inside `rect`. `rect` must be inside the frame.
        void SetClip(Rect rect);

        // Makes the whole frame drawable again.
        void ClearClip();

        // Fills all of the GS memory with zero. Call `Begin` again before the next drawing.
        void ClearMemory();

        void FillRect(Rect rect, Color color);
        void FillQuad(Rect rect, Color topLeft, Color topRight, Color bottomLeft, Color bottomRight);

        // A polygon with a colour at each corner. The corners are in order around the shape. The shape must be convex.
        void FillConvexPolygon(std::span<const FineVertex> corners);

        // A polygon in one colour with an alpha value at each corner. The part outside `area` and outside the frame is
        // cut off. `color` gives the red, green and blue values. Its alpha value is not used.
        void FillAlphaPolygon(Color color, std::span<const AlphaVertex> corners, const ClipBox& area);

        // Gouraud triangles, 3 vertices for each triangle. If `texture` is valid, the GS multiplies the colour of each
        // texel with the colour of the pixel. Else the triangles have the colour of the vertices. The GS blends the
        // triangles if one vertex has an alpha value other than 128. Nothing is drawn if the list has no room for all
        // triangles, see `WritesLeft`.
        void DrawTriangles(const Image& texture, std::span<const MeshVertex> vertices);

        // The number of register writes that the list can still take. `DrawTriangles` needs 9 writes for each triangle,
        // plus 4 writes for each call.
        [[nodiscard]] usize WritesLeft() const;

        // A line that is 1 pixel thick.
        void DrawLine(FinePoint from, FinePoint to, Color color, LineEdge edge = LineEdge::SHARP);

        // A line that is 1 pixel thick from each point to the next, and from the last point to the first.
        void DrawOutline(std::span<const FinePoint> points, Color color, LineEdge edge = LineEdge::SHARP);

        // Copies the part of `image` that starts at `source` to `target`, with one texel for each pixel. The shapes
        // after this call replace the pixels. Use `SetDither` to make the GS keep the 15 bit values of the texels. If
        // `target` is wider than the image and the width of the image is a power of 2, the image repeats.
        void DrawImage(const Image& image, Point source, Rect target);

        // Draws the part of `map` that starts at `source` (in texels) over `target`. The GS stretches the part to the
        // size of `target` and reads it with a bilinear filter in each video mode. The edges of `source` are the edges
        // of `target`. The GS multiplies the colour of the map with `color`, and blends the result with the pixels. The
        // alpha value of the pixel is the alpha value of the map times `color.A`, over 128. A pixel with the alpha value 0
        // is not written.
        void DrawAlphaMap(const AlphaMap& map, Rect source, Rect target, Color color);

        // The GS adds a noise to the colour before it rounds the colour to 5 bits for each channel. This call turns
        // the noise on or off for the shapes after it. The noise is on after `Begin`.
        void SetDither(bool isEnabled);

        // `y` is the top of the text line.
        void DrawText(const LoadedFont& font, i32 x, i32 y, std::string_view text, Color color);

        // Starts the chain. Does not wait for it. `Begin` and `Gs::WaitFrameIdle` wait for it.
        void Submit();

      private:
        // The chain has 24576 register writes, and the room for the segment headers.
        static constexpr usize REGISTER_CAPACITY = 24576;
        static constexpr usize CAPACITY = REGISTER_CAPACITY + 8192;

        // The room that `Write` keeps free for the end of the chain.
        static constexpr usize RESERVED = 64;
        static constexpr usize NO_SEGMENT = static_cast<usize>(-1);

        void Write(u64 address, u64 value);
        void WriteColor(Color color);
        void WriteVertex(i32 x, i32 y, Color color);
        void WritePosition(i32 x, i32 y);

        // The sprites put their edges on whole pixels of the buffer, with at least 1 pixel for a sprite that has a size.
        void WriteSprite(Rect rect);
        void WriteTexturedSprite(Point source, Rect target);
        void WriteSnappedCorner(i32 x, i32 y);
        // The only place where the UI space becomes buffer positions.
        void WriteFinePosition(FinePoint point);
        [[nodiscard]] u64 Filter() const;
        void WriteFineTexel(u32 u, u32 v);
        void WriteStretchedSprite(Rect source, Rect target);
        void WritePrimitive(u64 primitive);

        void OpenSegment();
        void CloseSegment();
        void PutQuad(usize index, u64 low, u64 high);

        // The chain is a list of quadwords. Each GS segment is: a DMA tag, a quadword with the VIF code DIRECT, the GIF
        // tag, and one quadword for each register write.
        alignas(64) u64 _words[CAPACITY * 2] = {};
        usize _count = 0;
        usize _segment = NO_SEGMENT;
        usize _segmentWrites = 0;
        Rect _clip = {0, 0, FRAME_WIDTH, FRAME_HEIGHT};
        u32 _bufferIndex = 0;
        const VideoMode* _mode = &ModeOf(DEFAULT_VIDEO_MODE);
        bool _isScaled = false;

        // The last values of PRIM and RGBAQ in this chain. A write of the same value is not needed. The PRIM value is
        // only kept for shapes that are complete after one write of their vertices (sprites and lines).
        u64 _primitive = 0;
        u64 _color = 0;
        bool _hasPrimitive = false;
        bool _hasColor = false;
        bool _isFull = false;
        bool _isDithering = true;
    };
}
