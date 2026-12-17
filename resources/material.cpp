module feather.resources;

import std;

namespace feather {

static Ref<Shader> placeholder_mat_shader;

PlaceholderMaterial::PlaceholderMaterial() {
	if (!placeholder_mat_shader) {
		placeholder_mat_shader = make_ref<Shader>();
		// placeholder_mat_shader->set_shader_code(placeholder_mat);
	}

	_shader = placeholder_mat_shader;
}

} //namespace feather
