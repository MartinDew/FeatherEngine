module;
#include "render_resource.gen.h"
export module feather.resources:render_resource;

import :resource;

export namespace feather
{

class RenderResource : public Resource
{
    FCLASS();

    friend class RenderingServer;
    friend class Renderer;

    SID _render_handle;

public:

    SID get_sid() const override
    {
        return _render_handle;
    };

};

} // namespace feather