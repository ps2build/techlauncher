#include "Ui/CubePanels.h"

#include "Core/Round.h"
#include "Ui/GlassLook.h"

#include <algorithm>
#include <cmath>

namespace Ui
{
    namespace
    {
        constexpr usize FACE_COUNT = 6;
        constexpr float CHANNEL_MAXIMUM = 255.0f;
        constexpr float INVERSE_INDEX = 1.0f / GlassLook::GLASS_REFRACTIVE_INDEX;
        constexpr float INVERSE_INDEX_SQUARED = INVERSE_INDEX * INVERSE_INDEX;

        // The normal and the two edge directions of each face of the model, in the order front, right, back, left,
        // top, bottom.
        struct FaceFrame
        {
            Vec3 Normal;
            Vec3 Row;
            Vec3 Column;
        };

        constexpr FaceFrame FRAMES[FACE_COUNT] = {
            {{0, 0, 1}, {1, 0, 0}, {0, 1, 0}},   {{1, 0, 0}, {0, 0, -1}, {0, 1, 0}},
            {{0, 0, -1}, {-1, 0, 0}, {0, 1, 0}}, {{-1, 0, 0}, {0, 0, 1}, {0, 1, 0}},
            {{0, -1, 0}, {1, 0, 0}, {0, 0, 1}},  {{0, 1, 0}, {1, 0, 0}, {0, 0, -1}},
        };

        // The corners of a face in order around the face, as signs on the two edge directions.
        constexpr float CORNER_SIGNS[4][2] = {{-1, -1}, {1, -1}, {1, 1}, {-1, 1}};

        Vec3 Add(const Vec3 a, const Vec3 b) { return {a.X + b.X, a.Y + b.Y, a.Z + b.Z}; }
        Vec3 Subtract(const Vec3 a, const Vec3 b) { return {a.X - b.X, a.Y - b.Y, a.Z - b.Z}; }
        Vec3 Scaled(const Vec3 a, const float factor) { return {a.X * factor, a.Y * factor, a.Z * factor}; }
        float Dot(const Vec3 a, const Vec3 b) { return a.X * b.X + a.Y * b.Y + a.Z * b.Z; }

        Vec3 Normalized(const Vec3 a) { return Scaled(a, 1.0f / std::sqrt(Dot(a, a))); }

        Vec3 ToView(const CubeBasis& basis, const Vec3 model)
        {
            return Add(Add(Scaled(basis.AxisX, model.X), Scaled(basis.AxisY, model.Y)), Scaled(basis.AxisZ, model.Z));
        }

        struct Face
        {
            Vec3 Normal;
            Vec3 Centre;
            Vec3 Corner[4];

            // The cosine between the normal that the face has without the mirror and the light, with the exponent.
            float Lit = 0.0f;
        };

        float LitOf(const Vec3 normal)
        {
            const Vec3 light = Normalized({GlassLook::LIGHT_X, GlassLook::LIGHT_Y, GlassLook::LIGHT_Z});

            static_assert(GlassLook::LIGHT_EXPONENT == 3.0f, "LitOf multiplies for an exponent of 3");
            const float lit = std::max(Dot(normal, light), 0.0f);
            return lit * lit * lit;
        }

        void MakeFaces(const CubeShape& shape, const CubePose& pose, Face (&faces)[FACE_COUNT])
        {
            CubePose upright = pose;
            upright.IsMirrored = false;

            const CubeBasis basis = MakeBasis(shape, pose);
            const CubeBasis uprightBasis = MakeBasis(shape, upright);

            for (usize i = 0; i < FACE_COUNT; i++)
            {
                const Vec3 normal = ToView(basis, FRAMES[i].Normal);
                const Vec3 row = Scaled(ToView(basis, FRAMES[i].Row), shape.HalfEdge);
                const Vec3 column = Scaled(ToView(basis, FRAMES[i].Column), shape.HalfEdge);

                faces[i].Normal = normal;
                faces[i].Centre = Add(basis.Shift, Scaled(normal, shape.HalfEdge));
                faces[i].Lit = LitOf(ToView(uprightBasis, FRAMES[i].Normal));

                for (usize k = 0; k < 4; k++)
                {
                    const Vec3 offset = Add(Scaled(row, CORNER_SIGNS[k][0]), Scaled(column, CORNER_SIGNS[k][1]));

                    faces[i].Corner[k] = Add(faces[i].Centre, offset);
                }
            }
        }

        ScreenPoint Project(const CubeShape& shape, const CubePose& pose, const Vec3 point)
        {
            const float scale = pose.Scale * shape.Perspective / (shape.Perspective - point.Z) *
                                static_cast<float>(Gs::SUBPIXELS);

            return {static_cast<float>(pose.Centre.X) + point.X * scale,
                    static_cast<float>(pose.Centre.Y) + point.Y * scale};
        }

        // The part of the polygon that is inside the convex quad. The result has at most `MAX_PANEL_CORNERS` corners.
        class QuadClip
        {
          public:
            explicit QuadClip(const ScreenPoint (&quad)[4]) : _quad(quad)
            {
                float area = 0.0f;
                for (usize i = 0; i < 4; i++)
                {
                    const ScreenPoint& a = quad[i];
                    const ScreenPoint& b = quad[(i + 1) % 4];

                    area += a.X * b.Y - b.X * a.Y;
                }

                _side = area < 0.0f ? -1.0f : 1.0f;
            }

            usize Clip(const ScreenPoint (&polygon)[4], ScreenPoint (&result)[MAX_PANEL_CORNERS]) const
            {
                ScreenPoint buffer[MAX_PANEL_CORNERS];
                usize count = 4;
                std::copy(std::begin(polygon), std::end(polygon), result);

                for (usize edge = 0; edge < 4 && count > 0; edge++)
                {
                    const ScreenPoint& from = _quad[edge];
                    const ScreenPoint& to = _quad[(edge + 1) % 4];
                    usize next = 0;

                    for (usize i = 0; i < count; i++)
                    {
                        const ScreenPoint& current = result[i];
                        const ScreenPoint& following = result[(i + 1) % count];
                        const float currentSide = Side(from, to, current);
                        const float followingSide = Side(from, to, following);

                        if (currentSide >= 0.0f) buffer[next++] = current;

                        if ((currentSide >= 0.0f) != (followingSide >= 0.0f))
                        {
                            const float part = currentSide / (currentSide - followingSide);

                            buffer[next++] = {current.X + (following.X - current.X) * part,
                                              current.Y + (following.Y - current.Y) * part};
                        }
                    }

                    std::copy(buffer, buffer + next, result);
                    count = next;
                }

                return count;
            }

          private:
            [[nodiscard]] float Side(const ScreenPoint& from, const ScreenPoint& to, const ScreenPoint& point) const
            {
                return _side * ((to.X - from.X) * (point.Y - from.Y) - (to.Y - from.Y) * (point.X - from.X));
            }

            const ScreenPoint (&_quad)[4];
            float _side = 1.0f;
        };

        float Reflectance(const float refractiveIndex)
        {
            const float root = (refractiveIndex - 1.0f) / (refractiveIndex + 1.0f);

            return root * root;
        }

        float Fresnel(const float cosine)
        {
            const float base = Reflectance(GlassLook::GLASS_REFRACTIVE_INDEX);
            const float rest = 1.0f - std::clamp(cosine, 0.0f, 1.0f);

            return base + (1.0f - base) * rest * rest * rest * rest * rest;
        }

        float Lerp(const float from, const float to, const float part) { return from + (to - from) * part; }

        // 0 below `low`, 1 above `high`, and a smooth rise between them.
        float Smoothstep(const float low, const float high, const float value)
        {
            const float part = std::clamp((value - low) / (high - low), 0.0f, 1.0f);

            return part * part * (3.0f - 2.0f * part);
        }

        // The tint with its saturation raised, times the brightness, and then mixed toward white by `white`.
        Gs::Color Tone(const Gs::Color tint, const float brightness, const float white)
        {
            const float red = static_cast<float>(tint.R);
            const float green = static_cast<float>(tint.G);
            const float blue = static_cast<float>(tint.B);
            const float grey = 0.299f * red + 0.587f * green + 0.114f * blue;

            const auto channel = [&](const float value)
            {
                const float saturated = grey + (value - grey) * GlassLook::SATURATION;
                const float lit = std::clamp(saturated * brightness, 0.0f, CHANNEL_MAXIMUM);

                return static_cast<u8>(Core::RoundToInt(Lerp(lit, CHANNEL_MAXIMUM, white)));
            };

            return {channel(red), channel(green), channel(blue)};
        }

        struct PanelTone
        {
            Gs::Color Tint;
            float Alpha;
        };

        // The panel of an inner face that the ray `cosine` away from the normal of the face leaves through. The tone
        // goes from the clear tone to the dark tone over a few degrees around the critical angle.
        PanelTone InnerTone(const Gs::Color tint, const float cosine, const float lit)
        {
            const float sine = 1.0f - cosine * cosine;
            const float white = GlassLook::LIT_WHITE * lit;
            const float extra = GlassLook::LIT_ALPHA_GAIN * lit;
            const float boost = 1.0f + (GlassLook::LIT_BRIGHTNESS - 1.0f) * lit;

            const float clearAlpha = Lerp(GlassLook::CLEAR_ALPHA_MIN, GlassLook::CLEAR_ALPHA_MAX,
                                          std::min(sine / INVERSE_INDEX_SQUARED, 1.0f));
            const float darkPart = std::max(sine - INVERSE_INDEX_SQUARED, 0.0f) / (1.0f - INVERSE_INDEX_SQUARED);
            const float darkAlpha = Lerp(GlassLook::TOTAL_REFLECTION_ALPHA_MIN, GlassLook::TOTAL_REFLECTION_ALPHA_MAX, darkPart);

            const float blend = Smoothstep(INVERSE_INDEX_SQUARED - GlassLook::TOTAL_REFLECTION_BLEND,
                                           INVERSE_INDEX_SQUARED + GlassLook::TOTAL_REFLECTION_BLEND, sine);
            const Gs::Color clearTone = Tone(tint, GlassLook::BODY_BRIGHTNESS * boost, white);
            const Gs::Color darkTone = Tone(tint, GlassLook::TOTAL_REFLECTION_BRIGHTNESS * boost, white);
            const auto mixed = [&](const u8 clear, const u8 dark)
            { return static_cast<u8>(Core::RoundToInt(Lerp(static_cast<float>(clear), static_cast<float>(dark), blend))); };

            return {{mixed(clearTone.R, darkTone.R), mixed(clearTone.G, darkTone.G), mixed(clearTone.B, darkTone.B)},
                    Lerp(clearAlpha, darkAlpha, blend) + extra};
        }

        PanelTone OuterTone(const Gs::Color tint, const float cosine, const float lit)
        {
            const float alpha = GlassLook::NEAR_ALPHA + GlassLook::NEAR_FRESNEL_GAIN * Fresnel(cosine);

            return {Tone(tint, GlassLook::BODY_BRIGHTNESS * (1.0f + (GlassLook::LIT_BRIGHTNESS - 1.0f) * lit),
                         GlassLook::LIT_WHITE * lit),
                    alpha + GlassLook::LIT_ALPHA_GAIN * lit};
        }

        // The direction of a ray inside the glass, for the ray `direction` that enters at the face `normal`.
        Vec3 Refracted(const Vec3 direction, const Vec3 normal, const float cosine)
        {
            const float inside = std::sqrt(1.0f - INVERSE_INDEX_SQUARED * (1.0f - cosine * cosine));

            return Add(Scaled(direction, INVERSE_INDEX), Scaled(normal, INVERSE_INDEX * cosine - inside));
        }

        // The point as the viewer sees it through the face: the apparent depth below the face is the real depth over
        // the refractive index.
        Vec3 Apparent(const Vec3 point, const Face& entry)
        {
            const float depth = std::max(Dot(Subtract(entry.Centre, point), entry.Normal), 0.0f);

            return Add(point, Scaled(entry.Normal, depth * (1.0f - INVERSE_INDEX)));
        }

        class Builder
        {
          public:
            Builder(const CubeShape& shape, const CubePose& pose, const Gs::Color tint, CubePanels& panels)
                : _shape(shape), _pose(pose), _tint(tint), _panels(panels)
            {
                MakeFaces(shape, pose, _faces);
            }

            void Build()
            {
                for (usize i = 0; i < FACE_COUNT; i++)
                {
                    const float facing = FacingOf(_faces[i]);

                    if (facing > 0.0f && _panels.OutlineCount < MAX_VISIBLE_FACES) AddEntryFace(i, facing);
                }
            }

          private:
            // The cosine between the normal of the face and the line from the face to the viewer. The viewer is at
            // (0, 0, perspective), thus the value is the same for a face that is seen edge-on from both sides.
            [[nodiscard]] float FacingOf(const Face& face) const
            {
                return -Dot(face.Normal, Normalized(Subtract(face.Centre, {0.0f, 0.0f, _shape.Perspective})));
            }

            void AddEntryFace(const usize entry, const float facing)
            {
                const Face& face = _faces[entry];
                const Vec3 direction = Normalized(Subtract(face.Centre, {0.0f, 0.0f, _shape.Perspective}));
                const float cosine = facing;
                const float weight = Smoothstep(0.0f, GlassLook::FACING_RAMP, facing);
                const Vec3 ray = Refracted(direction, face.Normal, cosine);

                ScreenPoint outline[4];
                for (usize k = 0; k < 4; k++)
                {
                    outline[k] = Project(_shape, _pose, face.Corner[k]);
                }

                std::copy(outline, outline + 4, _panels.Outlines[_panels.OutlineCount]);
                _panels.OutlineWeights[_panels.OutlineCount++] = weight;

                // The inner panels are drawn in the order of the faces. The order does not depend on the turn, thus
                // it cannot change the picture from one frame to the next.
                for (usize other = 0; other < FACE_COUNT; other++)
                {
                    const float inside = Dot(ray, _faces[other].Normal);

                    if (other != entry && inside > 0.0f)
                    {
                        AddInnerPanel(entry, other, ray, outline, weight * Smoothstep(0.0f, GlassLook::FACING_RAMP, inside));
                    }
                }

                Panel outer;
                std::copy(outline, outline + 4, outer.Corners);
                outer.Count = 4;
                const PanelTone tone = OuterTone(_tint, cosine, face.Lit);
                outer.Tint = tone.Tint;
                outer.Alpha = tone.Alpha * weight;
                AddPanel(outer);
            }

            void AddInnerPanel(const usize entry, const usize other, const Vec3 ray, const ScreenPoint (&outline)[4],
                               const float weight)
            {
                const Face& face = _faces[other];

                ScreenPoint moved[4];
                for (usize k = 0; k < 4; k++)
                {
                    moved[k] = Project(_shape, _pose, Apparent(face.Corner[k], _faces[entry]));
                }

                Panel inner;
                inner.Count = QuadClip(outline).Clip(moved, inner.Corners);
                if (inner.Count < 3) return;

                const PanelTone tone = InnerTone(_tint, Dot(ray, face.Normal), face.Lit);
                inner.Tint = tone.Tint;
                inner.Alpha = tone.Alpha * weight;
                AddPanel(inner);
            }

            void AddPanel(const Panel& panel)
            {
                if (_panels.Count < MAX_PANELS) _panels.Items[_panels.Count++] = panel;
            }

            const CubeShape& _shape;
            const CubePose& _pose;
            Gs::Color _tint;
            CubePanels& _panels;
            Face _faces[FACE_COUNT];
            };
    }

    CubePanels BuildCubePanels(const CubeShape& shape, const CubePose& pose, const Gs::Color tint)
    {
        CubePanels panels;
        Builder(shape, pose, tint, panels).Build();

        return panels;
    }
}
