#pragma once

namespace Ui::GlassLook
{
    // Each outer face that the viewer sees is a flat panel. The inner faces show through it as flat panels that
    // refraction moves. Each panel has one tone. All alpha values are weights from 0 to 1. All colour amounts are from
    // 0 to 1.

    inline constexpr float GLASS_REFRACTIVE_INDEX = 1.5f;
    inline constexpr float FLOOR_REFRACTIVE_INDEX = 2.4f;

    // A ray that leaves the glass at an angle with a sine above 1 / index is reflected inside. The panel that it
    // shows is dark. The alpha value grows from the first to the second value as the angle goes from the critical
    // angle to the face plane.
    inline constexpr float TOTAL_REFLECTION_ALPHA_MIN = 0.30f;
    inline constexpr float TOTAL_REFLECTION_ALPHA_MAX = 0.55f;
    inline constexpr float TOTAL_REFLECTION_BRIGHTNESS = 0.40f;

    // The tone changes from clear to dark over this range of the squared sine of the angle, about 2 degrees to each
    // side of the critical angle.
    inline constexpr float TOTAL_REFLECTION_BLEND = 0.05f;

    // The cosine range over which a face fades in. A face at a cosine of 0 is edge-on. Its panels and its outline have
    // no weight there, so a face that turns away leaves the picture without a jump.
    inline constexpr float FACING_RAMP = 0.15f;

    // The other inner panels are the tint of the glass. Their alpha value grows with the sine of the angle.
    inline constexpr float CLEAR_ALPHA_MIN = 0.03f;
    inline constexpr float CLEAR_ALPHA_MAX = 0.12f;
    inline constexpr float BODY_BRIGHTNESS = 1.5f;

    // The outer face: the alpha value at head-on view and the part that the Fresnel weight adds.
    inline constexpr float NEAR_ALPHA = 0.02f;
    inline constexpr float NEAR_FRESNEL_GAIN = 0.30f;

    // The light comes from this direction in the view space (to the light, y down). A face is lit by the cosine
    // between its normal and the light, raised to the exponent. A lit panel gets more alpha and goes toward white.
    inline constexpr float LIGHT_X = -0.55f;
    inline constexpr float LIGHT_Y = -0.35f;
    inline constexpr float LIGHT_Z = 0.75f;
    inline constexpr float LIGHT_EXPONENT = 3.0f;
    inline constexpr float LIT_ALPHA_GAIN = 0.30f;
    inline constexpr float LIT_WHITE = 0.20f;

    // The saturation of the tint is multiplied by this value. A lit panel is this many times brighter than the body.
    inline constexpr float SATURATION = 2.2f;
    inline constexpr float LIT_BRIGHTNESS = 1.9f;

    // The thin line along the edges of the outer faces.
    inline constexpr float EDGE_ALPHA = 0.40f;
    inline constexpr float EDGE_WHITE = 0.75f;

    // The weight of the mirror image: the floor reflectance at the viewing angle times this gain.
    inline constexpr float FLOOR_REFLECTION_GAIN = 1.1f;

    // The alpha of the reflection of an opaque icon, before the reflectance of the floor. It matches a glass face.
    inline constexpr float OPAQUE_REFLECTION_ALPHA = 0.30f;
}
