export module feather.volcano_renderer:feather_compat;

import feather.resources;
import Vex;

export namespace feather
{

namespace feather_compat
{

vex::TextureFormat to_vex_format(TextureFormat feather_format);

}

}
