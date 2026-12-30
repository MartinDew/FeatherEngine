export module feather.volcano_renderer:render_context;

import std;
import Vex;
import feather.rendering;

export namespace feather
{

class VolcanoRenderer;


struct RenderContext
{
	VolcanoRenderer& r;
	vex::Graphics& gfx;
	vex::ShaderCompiler& sc;

	RenderScene* render_scene{};

	vex::CommandContext ctx;

	std::vector<std::variant<vex::Buffer, vex::Texture>> deleteAfterSubmit{};
};

}
