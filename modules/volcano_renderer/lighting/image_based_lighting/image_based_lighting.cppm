module;

export module feather.volcano_renderer:image_based_lighting;

import Vex;
import :scene_definitions;
import :base_types;
import :buffer_view;

export namespace feather {

struct RenderContext;

namespace IBL {
    vex::Texture BuildEnvironmentMapFromSky(RenderContext& rc, const RenderEnvironment& environment, u32 size);
    vex::Texture BuildPrefilteredEnvMap(RenderContext& rc, const vex::Texture& environmentMap);
    vex::Texture build_brdf_lut(RenderContext& rc);
    vex::Texture BuildIrradianceMap(RenderContext& rc, const vex::Texture& environmentMap);
    void ComputeRadianceSH(RenderContext& rc, const vex::Texture& environmentMap, const BufferView<SHColor>& shBuffer, u32 shIndex);
}

}
