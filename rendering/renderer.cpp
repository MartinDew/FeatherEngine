module;
#include <framework/reflection_macros.h>
module feather.rendering;

namespace feather {

Renderer::Renderer() : _window(&DisplayServer::get().get_main_window()) {}

} //namespace feather
