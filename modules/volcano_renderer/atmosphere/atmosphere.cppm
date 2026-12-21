export module feather.volcano_renderer:atmosphere;

import Vex;
import feather.math;

export namespace feather
{

struct RenderContext;
struct RenderAtmosphere;
struct VolcanoRenderer;

namespace atmosphere
{

vex::Texture build_transmittance_lut(RenderContext& rc, const RenderAtmosphere& atmosphere);
vex::Texture build_sky_view_lut(RenderContext& rc);
vex::Texture build_aerial_perspective_lut(RenderContext& rc);

}

}