export module feather.volcano_renderer:vex_helpers;

import Vex;

namespace feather {

struct RenderContext;

namespace vex_helpers
{

vex::BindlessHandle GetBindlessHandleChecked(RenderContext& rc, const vex::TextureBinding& textureBinding);
vex::BindlessHandle GetBindlessHandleChecked(RenderContext& rc, const vex::BufferBinding& bufferBinding);

}
}