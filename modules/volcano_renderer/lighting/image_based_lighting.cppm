module;

export module feather.volcano_renderer:image_based_lighting;

import Vex;
import :scene_definitions;
import :base_types;
import :buffer_view;

export namespace feather {

struct RenderContext;

namespace image_based_lighting
{
    vex::Texture build_environment_map_from_sky(RenderContext& rc, const RenderEnvironment& environment, u32 size);
    vex::Texture build_prefiltered_env_map(RenderContext& rc, const vex::Texture& environmentMap);
    vex::Texture build_brdf_lut(RenderContext& rc);
    vex::Texture build_irradiance_map(RenderContext& rc, const vex::Texture& environmentMap);
    void compute_radiance_sh(RenderContext& rc, const vex::Texture& environment_map, const BufferView<SHColor>& shBuffer, u32 shIndex);
}

}
