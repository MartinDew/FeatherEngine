module feather.volcano_renderer;

import Vex;
import :render_context;

namespace feather {
namespace vex_helpers
{

vex::BindlessHandle GetBindlessHandleChecked(RenderContext& rc, const vex::TextureBinding& textureBinding)
{
	if (!textureBinding.texture.handle.IsValid())
	{
		return vex::GInvalidBindlessHandle;
	}
	return rc.gfx.GetBindlessHandle(textureBinding);
}

vex::BindlessHandle GetBindlessHandleChecked(RenderContext &rc, const vex::BufferBinding &bufferBinding)
{
	if (!bufferBinding.buffer.handle.IsValid())
	{
		return vex::GInvalidBindlessHandle;
	}
	return rc.gfx.GetBindlessHandle(bufferBinding);
}

}
}