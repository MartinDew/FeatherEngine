export module feather.volcano_renderer:render_context;

import std;
import Vex;

export namespace feather
{

class VolcanoRenderer;

struct RenderContext
{
	VolcanoRenderer& r;
	vex::Graphics& gfx;
	vex::ShaderCompiler& sc;

	vex::CommandContext ctx;

	std::vector<std::variant<vex::Buffer, vex::Texture>> deleteAfterSubmit{};
};

}
