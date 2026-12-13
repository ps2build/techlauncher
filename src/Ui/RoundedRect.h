#pragma once

#include "Gs/DrawList.h"

// Shapes with the corner radius of the design boards: 2 pixels. A browser covers the pixels of a corner in this
// pattern. The first pixel is the outer corner of the shape. The values are the part of the pixel inside the shape.
//
//   0.32  0.91  1  ...
//   0.91  1     1  ...
//   1     1     1  ...
//
// The 1 pixel frame has an inner corner of radius 1. The pixel that is diagonal to the outer corner pixel has the
// coverage 0.22 in the frame. A pixel with part coverage is drawn with its alpha value times the coverage.
namespace Ui
{
    // The shape in one colour. `rect` must be at least 4 pixels wide and 4 pixels high.
    void FillRounded(Gs::DrawList& list, Gs::Rect rect, Gs::Color color);

    // One row of the shape. `row` is the number of rows from the top of `rect`. Use this for a gradient: one call
    // for each row.
    void FillRoundedRow(Gs::DrawList& list, Gs::Rect rect, i32 row, Gs::Color color);

    // One row of the area inside a 1 pixel frame, with the inner corners of radius 1. `row` is the number of rows from
    // the top of `rect`. It must be at least 1 and at most the height minus 2.
    void FillRoundedInnerRow(Gs::DrawList& list, Gs::Rect rect, i32 row, Gs::Color color);

    // A frame that is 1 pixel thick, on the edge of `rect`.
    void DrawRoundedFrame(Gs::DrawList& list, Gs::Rect rect, Gs::Color color);

    // Like the frame above. The top side has `topColor`. The two top corner pixels that are on the top side have
    // `topColor`. The other corner pixels have `color`.
    void DrawRoundedFrame(Gs::DrawList& list, Gs::Rect rect, Gs::Color topColor, Gs::Color color);
}
