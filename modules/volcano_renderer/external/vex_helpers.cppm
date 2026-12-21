export module feather.volcano_renderer:vex_helpers;

import Vex;

namespace feather {

struct RenderContext;

namespace vex_helpers
{

vex::BindlessHandle get_bindless_handle_checked(RenderContext& rc, const vex::TextureBinding& textureBinding);
vex::BindlessHandle get_bindless_handle_checked(RenderContext& rc, const vex::BufferBinding& bufferBinding);

}
}